#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Sparks out of the body: short upright strokes that fly away from a fighter's limbs for a moment, with a burst around
 * the whole body when something begins or ends (what it belongs to is open: no caller is decompiled yet).
 */

#define SPARK_NUM 50
#define SLOT_NUM 5
#define TEX_FILE 0x1D

#define SIZE_RATE 0.05f /* sizes are made for a fighter of height 20 */
#define FPS 30.0f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define PACKET_GIF_QUAD 0xE400000000008001
#define PACKET_QUAD_REGS 0x42142142142160

/* Spark.flags */
#define SPARK_IS_USED 0x2
#define SPARK_IS_OVER 0x4
#define SPARK_FADES_IN 0x8
#define SPARK_FADES_OUT 0x10
#define SPARK_GROWS 0x20
#define SPARK_SHRINKS 0x40

/* SparkSlot.flags */
#define SLOT_BEGINS 0x1
#define SLOT_ENDS 0x2
#define SLOT_IS_OFF 0x4
#define SLOT_BURST_BEGIN 0x8
#define SLOT_BURST_END 0x10
#define SLOT_LIMBS_BEGIN 0x20 /* sparks out of the limbs */
#define SLOT_LIMBS_END 0x40

typedef struct {
    s32 side;
    s32 beginTime;
    s32 endTime;
    s32 flags;
} SparkSlot; /* 0x10 */

typedef struct Spark {
    VuVec pos;
    VuVec dir; /* 0x10 */
    f32 dist;  /* 0x20: towards the camera */
    f32 length;
    f32 speed; /* the length's */
    f32 accel;
    f32 width; /* 0x30 */
    f32 alpha;
    f32 alphaStep;
    f32 alphaEnd;
    f32 time; /* 0x40 */
    u8 tex;
    u8 layer;
    s32 flags;
    struct Spark *prev; /* 0x4C */
    struct Spark *next;
} Spark; /* 0x60 */

typedef struct {
    SparkSlot *slot;
    Spark *spark;
    s32 num;
    VuMtx toWorld; /* 0x10: the directions of the camera */
    TexSet *tex;   /* 0x50 */
    Spark *head;
    Spark *tail;
} SparkWork; /* 0x60 */

typedef struct {
    s32 node;
    s32 next;
    f32 gap; /* between two places on the limb */
    f32 size;
    f32 speed; /* 0x10 */
    s32 num;
} SparkLimb; /* 0x18 */

typedef struct {
    f32 from; /* part of the fighter's height */
    f32 to;
    f32 gap;
    f32 size;
    f32 speed; /* 0x10 */
    s32 num;
} SparkRing; /* 0x18 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketQuad; /* 0x90 */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void func_0029D920(VuMtx mtx);

void BodySpark_Init(EftTask *task, void *param);
void BodySpark_Term(EftTask *task);
void BodySpark_Update(EftTask *task);
void BodySpark_PostUpdate(EftTask *task);
void BodySpark_Draw(EftTask *task);
Spark *BodySpark_Alloc(void);
void BodySpark_Add(f32 *pos, f32 *dir, f32 dist, f32 length, f32 speed, f32 accel, f32 width, f32 alpha, f32 time,
                   u8 tex, u8 layer, s32 flags);
void BodySpark_UpdateAll(void);
s32 BodySpark_Move(Spark *spark);
void BodySpark_DrawAll(void);
void BodySpark_UpdateSlots(void);
void BodySpark_SendTex(s32 arg0, s32 arg1);
void BodySpark_GetQuad(VuVec *quad, Spark *spark);
void BodySpark_DrawQuad(VuVec *quad, VuMtx mtx, u8 r, u8 g, u8 b, u8 a, TexEntry *tex, u8 layer);
void BodySpark_AddLimbs(s32 side, f32 time);
void BodySpark_AddBegin(s32 side, f32 time);
void BodySpark_AddEnd(s32 side, f32 time);
s32 BodySpark_IsOnScreen(s32 *pos, s32 border);
f32 BodySpark_GetLength(f32 *v);

extern SparkWork *gBodySpark;
extern VuMtx *D_00387A34; /* the camera: from the world to the view */

EftClass gBodySparkClass = {
    BodySpark_Update, BodySpark_Init, BodySpark_Term, BodySpark_PostUpdate, NULL, BodySpark_Draw,
};

static const SparkLimb sLimb[] = {
    { 11, 10, 5.0f, 3.0f, 1.0f, 2 }, { 10, 9, 4.0f, 3.0f, 1.0f, 2 },  { 9, 8, 5.0f, 3.0f, 1.0f, 2 },
    { 8, -1, 5.0f, 3.0f, 1.0f, 1 },  { 15, 14, 5.0f, 3.0f, 1.0f, 2 }, { 14, 13, 4.0f, 3.0f, 1.0f, 2 },
    { 13, 12, 5.0f, 3.0f, 1.0f, 2 }, { 12, -1, 5.0f, 3.0f, 1.0f, 1 }, { 18, 19, 5.0f, 3.0f, 1.0f, 1 },
    { 19, 20, 5.0f, 2.5f, 1.0f, 1 }, { 20, 21, 5.0f, 2.0f, 1.0f, 1 }, { 21, -1, 5.0f, 1.5f, 0.5f, 2 },
    { 32, 33, 5.0f, 3.0f, 1.0f, 1 }, { 33, 34, 5.0f, 2.5f, 1.0f, 1 }, { 34, 35, 5.0f, 2.0f, 1.0f, 1 },
    { 35, -1, 5.0f, 1.5f, 0.5f, 2 }, { 3, 16, 5.0f, 3.0f, 1.0f, 1 },  { 16, 17, 5.0f, 3.0f, 1.0f, 1 },
    { 17, 48, 5.0f, 3.0f, 1.0f, 1 }, { 48, -1, 5.0f, 3.0f, 1.0f, 2 }, { 4, 5, 5.0f, 2.5f, 1.0f, 2 },
    { 5, 6, 5.0f, 2.0f, 1.0f, 2 },   { 6, -1, 5.0f, 1.5f, 1.0f, 2 },
};

static const SparkRing sRing[] = {
    { 0.0f, 0.2f, 5.0f, 3.0f, 0.5f, 1 }, { 0.2f, 0.4f, 5.0f, 3.0f, 1.0f, 3 }, { 0.4f, 0.6f, 5.0f, 3.0f, 1.5f, 5 },
    { 0.6f, 0.8f, 5.0f, 3.0f, 1.5f, 5 }, { 0.8f, 1.0f, 5.0f, 3.0f, 1.0f, 3 }, { 1.0f, -1.0f, 5.0f, 3.0f, 0.5f, 1 },
};

void BodySpark_Stub(void) {
}

void BodySpark_Stub2(void) {
}

SparkSlot *BodySpark_FindSlot(void) {
    SparkSlot *slot = gBodySpark->slot;
    s32 i;

    for (i = 0; i < SLOT_NUM; i++, slot++) {
        if (slot->flags == 0) {
            return slot;
        }
    }
    return NULL;
}

/* `kind` 0: the beginning, 1: the end, 2: nothing more. */
s32 BodySpark_Start(s32 side, u8 kind) {
    SparkSlot *slot;

    if (BtlScene_IsWholeScreen()) {
        slot = BodySpark_FindSlot();
        if (slot == NULL) {
            return 0;
        }
    } else {
        slot = &gBodySpark->slot[side];
    }
    switch (kind) {
    case 0:
        slot->side = side;
        slot->beginTime = 0;
        slot->flags |= SLOT_BEGINS | SLOT_LIMBS_BEGIN;
        break;
    case 1:
        slot->side = side;
        slot->endTime = 0;
        slot->flags |= SLOT_ENDS | SLOT_BURST_END;
        break;
    case 2:
        slot->side = side;
        slot->flags = 0;
        break;
    }
    return 1;
}

void BodySpark_Init(EftTask *task, void *param) {
    if (gBodySpark == NULL) {
        gBodySpark = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SparkWork));
        memset(gBodySpark, 0, sizeof(SparkWork));
    }
    if (gBodySpark->slot == NULL) {
        gBodySpark->slot = EftHeap_Alloc(EftHeap_GetCur(), SLOT_NUM * sizeof(SparkSlot));
        memset(gBodySpark->slot, 0, SLOT_NUM * sizeof(SparkSlot));
    }
    if (gBodySpark->spark == NULL) {
        gBodySpark->spark = EftHeap_Alloc(EftHeap_GetCur(), SPARK_NUM * sizeof(Spark));
        memset(gBodySpark->spark, 0, SPARK_NUM * sizeof(Spark));
    }
    if (gBodySpark->tex == NULL) {
        gBodySpark->tex = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TexSet));
        memset(gBodySpark->tex, 0, sizeof(TexSet));
    }
    TexSet_Read(gBodySpark->tex, BtlScene_GetCommonEntry(TEX_FILE));
}

void BodySpark_Term(EftTask *task) {
    if (gBodySpark->tex != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gBodySpark->tex);
        gBodySpark->tex = NULL;
    }
    if (gBodySpark->slot != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gBodySpark->slot);
        gBodySpark->slot = NULL;
    }
    if (gBodySpark->spark != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gBodySpark->spark);
        gBodySpark->spark = NULL;
    }
    if (gBodySpark != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gBodySpark);
        gBodySpark = NULL;
    }
}

void BodySpark_Update(EftTask *task) {
    BodySpark_UpdateSlots();
    BodySpark_UpdateAll();
}

void BodySpark_PostUpdate(EftTask *task) {
    BodySpark_SendTex(1, 0);
}

void BodySpark_Draw(EftTask *task) {
    sceVu0InversMatrix(gBodySpark->toWorld, *D_00387A34);
    gBodySpark->toWorld[3][0] = gBodySpark->toWorld[3][1] = gBodySpark->toWorld[3][2] = 0.0f;
    BodySpark_DrawAll();
}

Spark *BodySpark_Alloc(void) {
    Spark *spark = gBodySpark->spark;
    s32 i;

    for (i = 0; i < SPARK_NUM; i++, spark++) {
        if (spark->flags == 0) {
            memset(spark, 0, sizeof(Spark));
            return spark;
        }
    }
    return NULL;
}

void BodySpark_Add(f32 *pos, f32 *dir, f32 dist, f32 length, f32 speed, f32 accel, f32 width, f32 alpha, f32 time,
                   u8 tex, u8 layer, s32 flags) {
    Spark *spark = BodySpark_Alloc();

    if (spark == NULL) {
        return;
    }
    if (gBodySpark->head == NULL) {
        gBodySpark->head = spark;
        spark->prev = NULL;
        spark->next = NULL;
    } else {
        spark->prev = gBodySpark->tail;
        spark->next = NULL;
    }
    if (gBodySpark->tail != NULL) {
        gBodySpark->tail->next = spark;
    }
    gBodySpark->tail = spark;
    sceVu0CopyVector(spark->pos, pos);
    sceVu0CopyVector(spark->dir, dir);
    spark->dist = dist;
    spark->length = length;
    spark->speed = speed;
    spark->accel = accel != 0.0f ? 1.0f / accel : 0.0f;
    spark->width = width;
    spark->tex = tex;
    spark->layer = layer;
    spark->flags = flags;
    spark->time = time * FPS;
    if (flags & SPARK_FADES_IN) {
        spark->alphaEnd = alpha;
        spark->alpha = 0.0f;
        spark->alphaStep = alpha / spark->time;
    } else if (flags & SPARK_FADES_OUT) {
        spark->alphaEnd = 0.0f;
        spark->alpha = alpha;
        spark->alphaStep = alpha / spark->time;
    }
    gBodySpark->num++;
}

void BodySpark_UpdateAll(void) {
    Spark *spark;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    spark = gBodySpark->head;
    while (spark != NULL) {
        Spark *cur = spark;
        s32 isOver = BodySpark_Move(spark);

        spark = spark->next;
        if (isOver) {
            cur->flags = 0;
            if (cur->prev == NULL) {
                gBodySpark->head = cur->next;
            } else {
                cur->prev->next = cur->next;
            }
            if (cur->next == NULL) {
                gBodySpark->tail = cur->prev;
            } else {
                cur->next->prev = cur->prev;
            }
            cur->prev = NULL;
            cur->next = NULL;
            gBodySpark->num--;
        }
    }
}

/* Returns whether it is over. */
s32 BodySpark_Move(Spark *spark) {
    if (spark->flags & SPARK_IS_USED) {
        spark->time -= 1.0f;
        if (spark->time <= 0.0f) {
            spark->flags |= SPARK_IS_OVER;
        }
        if (spark->flags & SPARK_GROWS) {
            spark->length += spark->speed;
            spark->speed += spark->speed * spark->accel;
        } else if (spark->flags & SPARK_SHRINKS) {
            spark->length -= spark->speed;
            spark->speed += spark->speed * spark->accel;
        }
        if (spark->flags & SPARK_FADES_IN) {
            spark->alpha += spark->alphaStep;
            if (spark->alpha >= spark->alphaEnd) {
                spark->alpha = spark->alphaEnd;
                spark->flags &= ~SPARK_FADES_IN;
            }
        } else if (spark->flags & SPARK_FADES_OUT) {
            spark->alpha -= spark->alphaStep;
            if (spark->alpha <= spark->alphaEnd) {
                spark->alpha = spark->alphaEnd;
                spark->flags &= ~SPARK_FADES_OUT;
            }
        }
    }
    if (spark->flags & SPARK_IS_OVER) {
        return 1;
    }
    return 0;
}

void BodySpark_DrawAll(void) {
    VuMtx mtx;
    VuVec quad[4];
    Spark *spark;

    func_0029D920(mtx);
    for (spark = gBodySpark->head; spark != NULL; spark = spark->next) {
        if (spark->flags & SPARK_IS_USED) {
            BodySpark_GetQuad(quad, spark);
            BodySpark_DrawQuad(quad, mtx, 0, 0, 0, spark->alpha, &gBodySpark->tex->entry[spark->tex], spark->layer);
        }
    }
}

void BodySpark_UpdateSlots(void) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    for (i = 0; i < SLOT_NUM; i++) {
        SparkSlot *slot = &gBodySpark->slot[i];

        if (slot->flags == 0) {
            continue;
        }
        if (slot->flags & SLOT_IS_OFF) {
            continue;
        }
        if (slot->flags & (SLOT_LIMBS_BEGIN | SLOT_LIMBS_END)) {
            BodySpark_AddLimbs(slot->side, 0.1f);
        }
        if (slot->flags & SLOT_BEGINS) {
            if (slot->beginTime == 1) {
                slot->flags |= SLOT_BURST_BEGIN;
            }
            if (slot->beginTime == 4) {
                slot->flags &= ~SLOT_BEGINS;
                if (!(slot->flags & SLOT_ENDS)) {
                    slot->flags = 0;
                }
            }
            if (slot->flags & SLOT_BURST_BEGIN) {
                BodySpark_AddBegin(slot->side, 0.12f);
                slot->flags &= ~SLOT_BURST_BEGIN;
                slot->flags &= ~SLOT_LIMBS_BEGIN;
            }
            slot->beginTime++;
        }
        if (slot->flags & SLOT_ENDS) {
            if (slot->endTime == 1) {
                slot->flags |= SLOT_LIMBS_END;
            }
            if (slot->endTime == 4) {
                slot->flags &= ~SLOT_ENDS;
                slot->flags &= ~SLOT_LIMBS_END;
                if (!(slot->flags & SLOT_BEGINS)) {
                    slot->flags = 0;
                }
            }
            if (slot->flags & SLOT_BURST_END) {
                BodySpark_AddEnd(slot->side, 0.1f);
                slot->flags &= ~SLOT_BURST_END;
                slot->flags &= ~SLOT_LIMBS_END;
            }
            slot->endTime++;
        }
    }
}

void BodySpark_SendTex(s32 arg0, s32 arg1) {
    if (gBodySpark->num != 0) {
        func_001F3B10(gBodySpark->tex, arg0, arg1);
    }
}

/* An upright stroke, turned to the camera. */
void BodySpark_GetQuad(VuVec *quad, Spark *spark) {
    VuVec eye;
    VuVec center;
    VuVec ofs;
    VuVec toEye;
    VuVec axis;
    VuVec top;
    VuVec bottom;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuMtx toWorld;

    sceVu0InversMatrix(toWorld, *D_00387A34);
    sceVu0SubVector(center, toWorld[3], spark->pos);
    sceVu0Normalize(center, center);
    sceVu0ScaleVector(center, center, spark->dist);
    sceVu0AddVector(center, center, spark->pos);
    sceVu0ApplyMatrix(ofs, gBodySpark->toWorld, spark->dir);
    sceVu0AddVector(center, center, ofs);
    sceVu0ScaleVectorXYZ(axis, up, spark->length * 0.5f);
    sceVu0AddVector(top, center, axis);
    sceVu0SubVector(bottom, center, axis);
    sceVu0CopyVector(eye, toWorld[3]);
    sceVu0SubVector(toEye, eye, top);
    sceVu0Normalize(toEye, toEye);
    sceVu0OuterProduct(axis, up, toEye);
    sceVu0Normalize(axis, axis);
    sceVu0ScaleVector(axis, axis, spark->width * 0.5f);
    sceVu0AddVector(quad[0], top, axis);
    sceVu0SubVector(quad[1], top, axis);
    quad[0][3] = quad[1][3] = 1.0f;
    sceVu0SubVector(toEye, eye, bottom);
    sceVu0Normalize(toEye, toEye);
    sceVu0OuterProduct(axis, up, toEye);
    sceVu0Normalize(axis, axis);
    sceVu0ScaleVector(axis, axis, spark->width * 0.5f);
    sceVu0AddVector(quad[2], bottom, axis);
    sceVu0SubVector(quad[3], bottom, axis);
    quad[2][3] = quad[3][3] = 1.0f;
}

void BodySpark_DrawQuad(VuVec *quad, VuMtx mtx, u8 r, u8 g, u8 b, u8 a, TexEntry *tex, u8 layer) {
    VuVec stq[4];
    VuVec st[4];
    IVec4 screen[4];
    PacketQuad *packet;
    s32 z;
    s32 i;

    st[0][0] = 0.0f;
    st[0][1] = 0.0f;
    st[0][2] = 1.0f;
    st[0][3] = 0.0f;
    st[1][0] = 1.0f;
    st[1][1] = 0.0f;
    st[1][2] = 1.0f;
    st[1][3] = 0.0f;
    st[2][0] = 0.0f;
    st[2][1] = 1.0f;
    st[2][2] = 1.0f;
    st[2][3] = 0.0f;
    st[3][0] = 1.0f;
    st[3][1] = 1.0f;
    st[3][2] = 1.0f;
    st[3][3] = 0.0f;
    PolyVtx_Project(screen, mtx, quad, 4, stq, st);
    for (i = 0; i < 4; i++) {
        if (!BodySpark_IsOnScreen(screen[i], 4)) {
            return;
        }
    }
    packet = (PacketQuad *)gPacketCur;
    gPacketCur += sizeof(PacketQuad);
    if (packet == NULL) {
        return;
    }
    packet->prim = 0x1C | POLY_ALPHA_BLEND;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = PACKET_GIF_QUAD;
    packet->gifRegs = PACKET_QUAD_REGS;
    packet->vtx[0].r = r;
    packet->vtx[0].g = g;
    packet->vtx[0].b = b;
    packet->vtx[0].a = a;
    packet->vtx[0].q = stq[0][2];
    packet->vtx[1].r = r;
    packet->vtx[1].g = g;
    packet->vtx[1].b = b;
    packet->vtx[1].a = a;
    packet->vtx[1].q = stq[1][2];
    packet->vtx[2].r = r;
    packet->vtx[2].g = g;
    packet->vtx[2].b = b;
    packet->vtx[2].a = a;
    packet->vtx[2].q = stq[2][2];
    packet->vtx[3].r = r;
    packet->vtx[3].g = g;
    packet->vtx[3].b = b;
    packet->vtx[3].a = a;
    packet->vtx[3].q = stq[3][2];
    packet->vtx[0].s = stq[0][0];
    packet->vtx[0].t = stq[0][1];
    packet->vtx[1].s = stq[1][0];
    packet->vtx[1].t = stq[1][1];
    packet->vtx[2].s = stq[2][0];
    packet->vtx[2].t = stq[2][1];
    packet->vtx[3].s = stq[3][0];
    packet->vtx[3].t = stq[3][1];
    packet->vtx[0].x = screen[0][0];
    packet->vtx[0].y = screen[0][1];
    packet->vtx[0].z = screen[0][2];
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = screen[1][0];
    packet->vtx[1].y = screen[1][1];
    packet->vtx[1].z = screen[1][2];
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = screen[2][0];
    packet->vtx[2].y = screen[2][1];
    packet->vtx[2].z = screen[2][2];
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = screen[3][0];
    packet->vtx[3].y = screen[3][1];
    packet->vtx[3].z = screen[3][2];
    packet->vtx[3].f = 0xFF;
    z = (screen[0][2] + screen[1][2] + screen[2][2] + screen[3][2]) >> 10;
    packet->tex0 = tex->tex0;
    Packet_Add(packet, z, layer);
}

/* Around every place of the limbs; the last ones of the table (node 4 on) are not reached. */
void BodySpark_AddLimbs(s32 side, f32 time) {
    VuVec pos;
    VuVec start;
    VuVec step;
    VuVec diff;
    VuVec dir;
    f32 dist = Side_GetHeight(side) * SIZE_RATE * 5.0f;
    s32 i;
    s32 num;
    s32 j;
    s32 k;

    for (i = 0; i < sizeof(sLimb) / sizeof(sLimb[0]) && sLimb[i].node != 4; i++) {
        Side_GetNodePos(side, pos, sLimb[i].node);
        sceVu0CopyVector(start, pos);
        if (sLimb[i].next >= 0) {
            f32 length;

            Side_GetNodePos(side, diff, sLimb[i].next);
            sceVu0SubVector(diff, diff, pos);
            length = BodySpark_GetLength(diff);
            if (length > sLimb[i].gap) {
                num = length / sLimb[i].gap + 1.0f;
                sceVu0ScaleVectorXYZ(step, diff, 1.0f / num);
            } else {
                num = 1;
                step[0] = 0.0f;
                step[1] = 0.0f;
                step[2] = 0.0f;
                step[3] = 1.0f;
            }
        } else {
            num = 1;
            step[0] = 0.0f;
            step[1] = 0.0f;
            step[2] = 0.0f;
            step[3] = 1.0f;
        }
        for (j = 0; j < num; j++) {
            f32 angleStep = TWO_PI / sLimb[i].num;
            f32 angleStart = RAND_FLOAT() * TWO_PI;

            pos[0] = start[0] + j * step[0];
            pos[1] = start[1] + j * step[1];
            pos[2] = start[2] + j * step[2];
            for (k = 0; k < sLimb[i].num; k++) {
                f32 size = (RAND_FLOAT() + sLimb[i].size) * (Side_GetHeight(side) * SIZE_RATE);
                f32 speed = (RAND_FLOAT() * 0.5f + sLimb[i].speed) * (Side_GetHeight(side) * SIZE_RATE);
                f32 angle = Mathf_WrapAngle(angleStart + angleStep * k);

                dir[0] = Mathf_SinFast(angle);
                dir[1] = Mathf_CosFast(angle);
                dir[2] = 0.0f;
                dir[3] = 1.0f;
                sceVu0ScaleVector(dir, dir, speed * 1.5f);
                BodySpark_Add(pos, dir, dist, size * 2.0f, 0.0f, 0.0f, 0.1f,
                              0x50 - rand() % 16, time, 0, 0, SPARK_IS_USED | SPARK_FADES_OUT);
            }
        }
    }
}

/* Rings around the upright axis of the fighter; the strokes grow. */
void BodySpark_AddBegin(s32 side, f32 time) {
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec top;
    VuVec bottom;
    VuVec center;
    VuVec axis;
    VuVec pos;
    VuVec start;
    VuVec step;
    VuVec diff;
    VuVec dir;
    f32 height;
    f32 dist;
    f32 grow;
    s32 i;
    s32 num;
    s32 j;
    s32 k;

    height = Side_GetHeight(side) * 0.5f;
    Side_GetNodePos(side, center, 3);
    sceVu0ScaleVector(top, up, height * 0.5f);
    sceVu0AddVector(top, top, center);
    sceVu0ScaleVector(bottom, up, -height * 0.5f);
    sceVu0AddVector(bottom, bottom, center);
    sceVu0SubVector(axis, bottom, top);
    sceVu0Normalize(axis, axis);
    dist = Side_GetHeight(side) * SIZE_RATE * 5.0f;
    grow = Side_GetHeight(side) * SIZE_RATE * 7.0f;
    for (i = 0; i < sizeof(sRing) / sizeof(sRing[0]); i++) {
        sceVu0ScaleVector(pos, axis, height * sRing[i].from);
        sceVu0AddVector(pos, top, pos);
        sceVu0CopyVector(start, pos);
        if (sRing[i].to >= 0.0f) {
            f32 length;

            sceVu0ScaleVector(diff, axis, height * sRing[i].to);
            sceVu0AddVector(diff, top, diff);
            sceVu0SubVector(diff, diff, pos);
            length = BodySpark_GetLength(diff);
            if (length > sRing[i].gap) {
                num = length / sRing[i].gap + 1.0f;
                sceVu0ScaleVectorXYZ(step, diff, 1.0f / num);
            } else {
                num = 1;
                step[0] = 0.0f;
                step[1] = 0.0f;
                step[2] = 0.0f;
                step[3] = 1.0f;
            }
        } else {
            num = 1;
            step[0] = 0.0f;
            step[1] = 0.0f;
            step[2] = 0.0f;
            step[3] = 1.0f;
        }
        for (j = 0; j < num; j++) {
            f32 angleStep = TWO_PI / sRing[i].num;
            f32 angleStart = RAND_FLOAT() * TWO_PI;

            pos[0] = start[0] + j * step[0];
            pos[1] = start[1] + j * step[1];
            pos[2] = start[2] + j * step[2];
            for (k = 0; k < sRing[i].num; k++) {
                f32 size = (RAND_FLOAT() + sRing[i].size) * (Side_GetHeight(side) * SIZE_RATE);
                f32 speed = (RAND_FLOAT() * 0.5f + sRing[i].speed) * (Side_GetHeight(side) * SIZE_RATE);
                f32 angle = Mathf_WrapAngle(angleStart + angleStep * k);

                dir[0] = Mathf_SinFast(angle);
                dir[1] = Mathf_CosFast(angle);
                dir[2] = 0.0f;
                dir[3] = 1.0f;
                sceVu0ScaleVector(dir, dir, speed * 1.2f);
                BodySpark_Add(pos, dir, dist, size * 2.0f, grow, -10.0f, 0.1f,
                              0x50 - rand() % 16, time, 0, 0, SPARK_IS_USED | SPARK_FADES_OUT | SPARK_GROWS);
            }
        }
    }
}

/* The same with long strokes that shrink and come into sight. */
void BodySpark_AddEnd(s32 side, f32 time) {
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec top;
    VuVec bottom;
    VuVec center;
    VuVec axis;
    VuVec pos;
    VuVec start;
    VuVec step;
    VuVec diff;
    VuVec dir;
    f32 height;
    f32 dist;
    f32 grow;
    s32 i;
    s32 num;
    s32 j;
    s32 k;

    height = Side_GetHeight(side) * 0.5f;
    Side_GetNodePos(side, center, 3);
    sceVu0ScaleVector(top, up, height * 0.5f);
    sceVu0AddVector(top, top, center);
    sceVu0ScaleVector(bottom, up, -height * 0.5f);
    sceVu0AddVector(bottom, bottom, center);
    sceVu0SubVector(axis, bottom, top);
    sceVu0Normalize(axis, axis);
    dist = Side_GetHeight(side) * SIZE_RATE * 5.0f;
    grow = Side_GetHeight(side) * SIZE_RATE * 7.0f;
    for (i = 0; i < sizeof(sRing) / sizeof(sRing[0]); i++) {
        sceVu0ScaleVector(pos, axis, height * sRing[i].from);
        sceVu0AddVector(pos, top, pos);
        sceVu0CopyVector(start, pos);
        if (sRing[i].to >= 0.0f) {
            f32 length;

            sceVu0ScaleVector(diff, axis, height * sRing[i].to);
            sceVu0AddVector(diff, top, diff);
            sceVu0SubVector(diff, diff, pos);
            length = BodySpark_GetLength(diff);
            if (length > sRing[i].gap) {
                num = length / sRing[i].gap + 1.0f;
                sceVu0ScaleVectorXYZ(step, diff, 1.0f / num);
            } else {
                num = 1;
                step[0] = 0.0f;
                step[1] = 0.0f;
                step[2] = 0.0f;
                step[3] = 1.0f;
            }
        } else {
            num = 1;
            step[0] = 0.0f;
            step[1] = 0.0f;
            step[2] = 0.0f;
            step[3] = 1.0f;
        }
        for (j = 0; j < num; j++) {
            f32 angleStep = TWO_PI / sRing[i].num;
            f32 angleStart = RAND_FLOAT() * TWO_PI;

            pos[0] = start[0] + j * step[0];
            pos[1] = start[1] + j * step[1];
            pos[2] = start[2] + j * step[2];
            for (k = 0; k < sRing[i].num; k++) {
                f32 size = (RAND_FLOAT() + sRing[i].size) * (Side_GetHeight(side) * SIZE_RATE);
                f32 speed = (RAND_FLOAT() * 0.5f + sRing[i].speed) * (Side_GetHeight(side) * SIZE_RATE);
                f32 angle = Mathf_WrapAngle(angleStart + angleStep * k);

                dir[0] = Mathf_SinFast(angle);
                dir[1] = Mathf_CosFast(angle);
                dir[2] = 0.0f;
                dir[3] = 1.0f;
                sceVu0ScaleVector(dir, dir, speed * 1.2f);
                BodySpark_Add(pos, dir, dist, size * 10.0f, grow, -8.0f, 0.1f,
                              0x50 - rand() % 16, time, 0, 0, SPARK_IS_USED | SPARK_FADES_IN | SPARK_SHRINKS);
            }
        }
    }
}

/* Whether a place is on the screen; the higher `border` is, the more of the surroundings counts. */
s32 BodySpark_IsOnScreen(s32 *pos, s32 border) {
    switch (border) {
    case 0:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] >= 0x9000) {
            return 0;
        }
        if (pos[0] <= 0x7000) {
            return 0;
        }
        if (pos[1] >= 0x8E00) {
            return 0;
        }
        if (pos[1] <= 0x7200) {
            return 0;
        }
        break;
    case 1:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] >= 0x9400) {
            return 0;
        }
        if (pos[0] <= 0x6C00) {
            return 0;
        }
        if (pos[1] >= 0x9180) {
            return 0;
        }
        if (pos[1] <= 0x6E80) {
            return 0;
        }
        break;
    case 2:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] >= 0x9800) {
            return 0;
        }
        if (pos[0] <= 0x6800) {
            return 0;
        }
        if (pos[1] >= 0x9500) {
            return 0;
        }
        if (pos[1] <= 0x6B00) {
            return 0;
        }
        break;
    case 3:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] >= 0xA000) {
            return 0;
        }
        if (pos[0] <= 0x6000) {
            return 0;
        }
        if (pos[1] >= 0x9C00) {
            return 0;
        }
        if (pos[1] <= 0x6400) {
            return 0;
        }
        break;
    default:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] >= 0xFFF0) {
            return 0;
        }
        if (pos[0] <= 0) {
            return 0;
        }
        if (pos[1] >= 0xFFF0) {
            return 0;
        }
        if (pos[1] <= 0) {
            return 0;
        }
        break;
    }
    return 1;
}

f32 BodySpark_GetLength(f32 *v) {
    f32 result;

    __asm__ volatile(
        "lqc2 $vf1,0(%1)\n"
        "vmul.xyz $vf1,$vf1,$vf1\n"
        "vaddy.x $vf1,$vf1,$vf1y\n"
        "vaddz.x $vf1,$vf1,$vf1z\n"
        "vsqrt $Q,$vf1x\n"
        "vwaitq\n"
        "vaddq.x $vf1,$vf0,$Q\n"
        "qmfc2 $2,$vf1\n"
        "mtc1 $2,%0\n"
        : "=f"(result)
        : "r"(v)
        : "$2", "memory");
    return result;
}
