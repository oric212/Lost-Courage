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
 * Lightning around a fighter: bolts that jump from one place of the body to another, each a chain of up to ten points,
 * with a spark where the bolt starts.
 */

#define BOLT_NUM 10
#define SPARK_NUM 20
#define POINT_NUM 100 /* for each fighter */
#define BOLT_POINT_MAX 10
#define TEX_NUM 2
#define BODY_KIND_NUM 4 /* kinds of bolts that take turns; two more for each side of the body */
#define TEX_FILE 6
#define PARAM_FILE 10

#define PI 3.1415927f
#define PI2 6.2831853f
#define FIGHTER_SIZE 19.35f
#define SCREEN_MAX 0xFFF0u

#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

/* Bits of a point. */
#define POINT_USED 1
#define POINT_SHOWN 2
#define POINT_FADES 4
#define POINT_MOVES 8
#define POINT_GONE 0x10
#define POINT_WIDE 0x20

/* Bits of a bolt. */
#define BOLT_USED 1
#define BOLT_FULL 2
#define BOLT_END 4

/* Bits of the lightning of one fighter. */
#define LIGHTNING_USED 1
#define LIGHTNING_STOPS 2
#define LIGHTNING_END 4
#define LIGHTNING_CHANGED 8

typedef struct BoltPoint {
    s32 flags;
    f32 widthA;
    f32 widthB;
    f32 alpha;
    VuVec pos; /* 0x10 */
    f32 color[4]; /* 0x20 */
    struct BoltPoint *next; /* 0x30 */
} __attribute__((aligned(16))) BoltPoint; /* 0x40 */

typedef struct {
    BoltPoint *first;
    s32 shown;
    s32 num;
    s32 flags;
    s32 kind; /* 0x10 */
    s32 nodeA;
    s32 nodeB;
    f32 time;
    f32 rate; /* 0x20: where between the two places it stands */
    VuVec pos __attribute__((aligned(16))); /* 0x30 */
    u8 unk40[0x10];
    VuVec startOfs; /* 0x50 */
    VuVec endOfs;
    VuVec dir;
    VuVec side; /* 0x80 */
} Bolt; /* 0x90 */

typedef struct {
    s32 flags;
    s32 nodeA;
    s32 nodeB;
    s32 frame;
    s32 tex; /* 0x10 */
    f32 time;
    f32 size;
    f32 sizeStep;
    f32 alphaStep; /* 0x20 */
    f32 rate;
    f32 angle;
    VuVec pos __attribute__((aligned(16))); /* 0x30 */
    VuVec ofs;
    f32 color[4]; /* 0x50 */
    f32 rect[4]; /* 0x60: part of the picture */
} LightningSpark; /* 0x70 */

typedef struct {
    s32 flags;
    s32 side;
    u8 unk8[8];
    Bolt bolt[BOLT_NUM]; /* 0x10 */
    LightningSpark spark[SPARK_NUM]; /* 0x5B0 */
    s32 state; /* 0xE70: what func_00207F88 says about the fighter */
    s32 isOther; /* the side of the body for the next bolt */
    s32 boltNum;
    s32 orderIdx;
    s32 order[BODY_KIND_NUM]; /* 0xE80 */
    f32 angleA; /* 0xE90 */
    f32 angleB;
    u64 tex0;
    f32 size; /* 0xEA0 */
} Lightning; /* 0xEB0 */

typedef struct {
    s32 isSent;
    s32 unk4;
    s32 hasClut;
    u64 tex0; /* 0x10 */
    s64 clut;
    void *file; /* 0x20 */
    TexSet set; /* 0x28 */
} LightningTex; /* 0x230 */

/* A kind of bolt, from the file. */
typedef struct {
    s32 nodeA;
    s32 nodeB;
    f32 size;
    f32 rate;
    f32 rateRange; /* 0x10 */
} BoltParam; /* 0x14 */

typedef struct {
    s32 charNum;
    s32 pointNum;
    BoltPoint *point;
    s32 pointIdx;
    LightningTex tex[TEX_NUM]; /* 0x10 */
    EftTask **task; /* 0x470: for each fighter */
    BoltParam *param;
} LightningWork; /* 0x478 */

typedef struct {
    s32 side;
} LightningTaskParam;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketStrip; /* 0x90 */

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} BoltPos;

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) BoltVec;

typedef struct {
    VuMtx toWorld;
    u8 unk40[0x1B0];
    VuVec eye; /* 0x1F0 */
} BoltCamera;

extern BoltCamera *D_00387A34; /* the camera */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void Prim_DrawTurnedOffset(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, f32 u, f32 v, f32 uEnd, f32 vEnd, f32 angle, s32 s, s32 t,
                   s32 width, s32 height, s32 arg8, u32 size, s32 arg10, s32 layer, TexEntry *tex);
u64 EftTex_AddImage(void *entry, s32 arg1, s32 arg2);
s32 EftTex_AddClut(void *entry);
s32 Aura_IsShown(s32 side);
s32 Aura_IsBurstGrowing(s32 side);
s32 DashAura_IsShown(s32 side);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
s32 func_00207F88(s32 side); /* bits about the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 func_00209888(s32 side);
s32 func_0020A490(s32 side);
s32 func_0020A508(s32 side);
s32 func_0020A5C0(s32 side);
void func_0029D920(VuMtx mtx);
f32 asinf(f32 x); /* arc sine (guess) */
void func_00312888(VuMtx out, VuMtx in, f32 angle); /* sceVu0RotMatrixX (guess) */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

s32 Bolt_AddPoints(Bolt *bolt, s32 num);
void Bolt_Free(Bolt *bolt);
void Bolt_SetPoints(Bolt *bolt, f32 *start, f32 *end, f32 size);
s32 Bolt_Move(Bolt *bolt, f32 size);
void Lightning_DrawBolt(Lightning *work, Bolt *bolt, f32 alpha);
s32 Lightning_InitBolt(Lightning *work, Bolt *bolt, s32 side, s32 kind, s32 nodeA, s32 nodeB, f32 *dirA, f32 *dirB,
                       f32 size, f32 rate);
void Lightning_UpdateBolts(Lightning *work, s32 side);
void Lightning_DrawBolts(Lightning *work, f32 alpha);
s32 Lightning_AddSpark(Lightning *work, s32 tex, s32 nodeA, s32 nodeB, f32 *ofs, f32 size, f32 rate);
void Lightning_UpdateSparks(Lightning *work, s32 side);
void Lightning_DrawSparks(Lightning *work, f32 alpha);
void Lightning_Add(Lightning *work, s32 side);
void Lightning_SendTex(Lightning *work);
void Lightning_ReadFighter(Lightning *work, s32 side);
void Lightning_TaskInit(EftTask *task, void *param);
void Lightning_TaskTerm(EftTask *task);
void Lightning_TaskUpdate(EftTask *task);
void Lightning_TaskPostUpdate(EftTask *task);
void Lightning_TaskReset(EftTask *task);
void Lightning_TaskDraw(EftTask *task);
void LightningSet_Init(EftTask *task, void *param);
void LightningSet_Term(EftTask *task);
void LightningSet_Update(EftTask *task);
void LightningSet_Reset(EftTask *task);

EftClass gLightningSetClass = { LightningSet_Update, LightningSet_Init, LightningSet_Term, NULL, LightningSet_Reset, NULL };
EftClass gLightningClass = {
    Lightning_TaskUpdate,     Lightning_TaskInit,  Lightning_TaskTerm,
    Lightning_TaskPostUpdate, Lightning_TaskReset, Lightning_TaskDraw,
};

LightningWork *gLightning = NULL;
EftGroup *gLightningGroup = NULL;

s32 Bolt_AddPoints(Bolt *bolt, s32 num) {
    s32 idx = gLightning->pointIdx;
    BoltPoint *last = NULL;
    BoltPoint *point;
    s32 isFirst = 1;
    s32 count = 0;
    s32 i;

    for (i = 0; i < gLightning->pointNum; i++) {
        point = (BoltPoint *)((idx * sizeof(BoltPoint)) + (u32)gLightning->point);
        if (point->flags == 0) {
            point->next = NULL;
            if (isFirst) {
                bolt->first = point;
                isFirst = 0;
            } else {
                last->next = point;
            }
            last = point;
            gLightning->pointIdx = idx + 1;
            if (gLightning->pointIdx >= gLightning->pointNum) {
                gLightning->pointIdx = 0;
            }
            count++;
            if (count >= num) {
                break;
            }
        }
        idx++;
        if (idx >= gLightning->pointNum) {
            idx = 0;
        }
    }
    bolt->num = count;
    bolt->shown = 0;
    return 1;
}

void Bolt_Free(Bolt *bolt) {
    BoltPoint **link = &bolt->first;
    BoltPoint *point;

    while (*link != NULL) {
        point = *link;
        point->flags = 0;
        link = &point->next;
    }
    bolt->first = NULL;
}

#ifdef NON_MATCHING
/* The original tests the sign without a branch and spreads the constants over other registers. */
/* A zigzag from `start` to `end`: each point stands to the other side than the one before. */
void Bolt_SetPoints(Bolt *bolt, f32 *start, f32 *end, f32 size) {
    VuVec from;
    VuVec to;
    VuVec pos;
    VuVec step;
    VuVec side;
    VuVec up;
    VuVec dir;
    BoltPoint *point;
    BoltPoint **link;
    f32 startUp;
    f32 endUp;
    f32 sign;
    f32 bright;
    f32 rest;
    s32 left;
    s32 wide = 1;
    s32 i = 0;

    endUp = (RAND_FLOAT() + 1.0f) * size;
    startUp = (RAND_FLOAT() + 1.0f) * size;
    left = bolt->num;
    sign = 1.0f;
    bright = 1.0f;
    sceVu0SubVector(dir, end, start);
    sceVu0Normalize(dir, dir);
    sceVu0OuterProduct(side, dir, bolt->side);
    sceVu0OuterProduct(up, side, dir);
    sceVu0CopyVector(from, start);
    sceVu0CopyVector(to, end);
    to[0] += up[0] * endUp;
    to[1] += up[1] * endUp;
    to[2] += up[2] * endUp;
    pos[0] = up[0] * startUp;
    pos[1] = up[1] * startUp;
    pos[2] = up[2] * startUp;
    pos[3] = 1.0f;
    for (link = &bolt->first; *link != NULL; link = &point->next) {
        f32 rate;
        f32 rateUp;
        f32 climb;

        point = *link;
        point->flags |= POINT_USED;
        if (i == 0) {
            f32 rate = (RAND_FLOAT() - RAND_FLOAT()) * 0.2f * size;
            pos[0] += side[0] * rate;
            pos[1] += side[1] * rate;
            pos[2] += side[2] * rate;
        } else {
            f32 rate;
            f32 move;

            left--;
            rate = (RAND_FLOAT() * 0.5f + 0.3f) * sign;
            sign = -sign;
            pos[0] += side[0] * rate;
            pos[1] += side[1] * rate;
            pos[2] += side[2] * rate;
            if (left <= 0) {
                left = 1;
            }
            sceVu0AddVector(step, from, pos);
            sceVu0SubVector(step, to, step);
            step[0] /= left;
            step[1] /= left;
            step[2] /= left;
            move = (1.0f - (left - 1) / bolt->num) * 0.6f + 0.4f;
            move *= RAND_FLOAT() * 0.2f + 0.85f;
            pos[0] += step[0] * move;
            pos[1] += step[1] * move;
            pos[2] += step[2] * move;
        }
        point->pos[0] = pos[0];
        point->pos[1] = pos[1];
        point->pos[2] = pos[2];
        point->pos[3] = 1.0f;
        rest = left / bolt->num;
        rate = (RAND_FLOAT() * 0.5f + 0.3f) * rest;
        if (sign < 0.0f) {
            rate *= sign;
        } else {
            rate *= sign;
        }
        pos[0] += side[0] * rate;
        pos[1] += side[1] * rate;
        pos[2] += side[2] * rate;
        rateUp = (RAND_FLOAT() * 0.4f + 0.1f) * rest * sign;
        pos[0] += up[0] * rateUp;
        pos[1] += up[1] * rateUp;
        pos[2] += up[2] * rateUp;
        climb = (RAND_FLOAT() * 0.4f + 0.6f) * size;
        pos[0] += up[0] * climb;
        pos[1] += up[1] * climb;
        pos[2] += up[2] * climb;
        point->color[0] = bright * 50.0f / 255.0f;
        point->color[1] = bright * 30.0f / 255.0f;
        point->color[2] = bright * 150.0f / 255.0f;
        point->alpha = 150.0f / 255.0f;
        point->color[3] = 0.0f;
        if (i == 0 || point->next == NULL) {
            point->widthB = point->widthA = 0.02f;
        } else {
            point->flags |= POINT_WIDE;
            wide++;
            if (wide == 1) {
                point->widthA = RAND_FLOAT() * 0.03f + 0.05f;
                point->widthB = RAND_FLOAT() * 0.03f + 0.05f;
            } else {
                point->widthA = RAND_FLOAT() * 0.05f + 0.11f;
                point->widthB = RAND_FLOAT() * 0.05f + 0.11f;
            }
            if (wide >= 3) {
                wide = 0;
            }
        }
        point->widthA *= size * 3.0f;
        point->widthB *= size * 3.0f;
        i++;
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/lightning", Bolt_SetPoints);
#endif

/* Returns 1 when its last point has faded. */
s32 Bolt_Move(Bolt *bolt, f32 size) {
    BoltVec move;
    BoltPoint *point;
    BoltPoint **link;
    BoltPoint *next;
    f32 rate;
    s32 i = 0;
    s32 isDone = 0;

    memset(&move, 0, sizeof(move));
    for (link = &bolt->first; *link != NULL; link = &point->next) {
        point = *link;
        next = point->next;
        if (bolt->flags & BOLT_FULL) {
            point->flags |= POINT_SHOWN;
            if (!(point->flags & POINT_GONE) && i <= bolt->num - bolt->shown) {
                point->flags |= POINT_GONE;
            }
        } else if (i <= bolt->shown) {
            point->flags |= POINT_SHOWN;
        }
        if (!(point->flags & POINT_MOVES)) {
            if (point->flags & POINT_SHOWN) {
                if (!(point->flags & POINT_FADES)) {
                    point->color[3] = point->alpha * 0.35f;
                    if (point->flags & POINT_WIDE) {
                        if (bolt->kind < 4) {
                            point->widthA *= 5.5f;
                            point->widthB *= 5.5f;
                        } else {
                            point->widthA *= 2.75f;
                            point->widthB *= 2.75f;
                        }
                    }
                    point->flags |= POINT_FADES;
                } else {
                    point->color[3] = point->alpha;
                    if (point->flags & POINT_WIDE) {
                        if (bolt->kind < 4) {
                            point->widthA *= 0.3f;
                            point->widthB *= 0.3f;
                        } else {
                            point->widthA *= 0.61f;
                            point->widthB *= 0.61f;
                        }
                    }
                    point->flags |= POINT_MOVES;
                }
            }
        } else if (point->flags & POINT_GONE) {
            point->widthA *= 0.8f;
            point->widthB *= 0.8f;
            if (next != NULL) {
                sceVu0SubVector(move.f, next->pos, point->pos);
            } else {
                rate = RAND_FLOAT() * 0.45f;
                move.f[0] = bolt->dir[0] * rate;
                move.f[1] = bolt->dir[1] * rate;
                move.f[2] = bolt->dir[2] * rate;
                rate = RAND_FLOAT() * 0.35f - RAND_FLOAT() * 0.35f - 0.3f;
                move.f[0] += bolt->side[0] * rate;
                move.f[1] += bolt->side[1] * rate;
                move.f[2] += bolt->side[2] * rate;
                sceVu0Normalize(move.f, move.f);
                sceVu0ScaleVector(move.f, move.f, size * 1.1f);
            }
            point->pos[0] += move.f[0];
            point->pos[1] += move.f[1];
            point->pos[2] += move.f[2];
            point->color[3] -= point->alpha * 0.25f;
            if (point->color[3] <= point->alpha * 0.1f) {
                point->color[3] = point->alpha * 0.1f;
                if (i >= bolt->num - 1) {
                    isDone = 1;
                }
            }
        }
        i++;
    }
    return isDone;
}

void Lightning_DrawBolt(Lightning *work, Bolt *bolt, f32 alpha) {
    VuMtx mtx;
    VuVec quad[4];
    VuVec last[2]; /* the end of the piece before */
    VuVec stq[4];
    VuVec st[4];
    VuVec base;
    VuVec pos;
    VuVec eye;
    VuVec side;
    VuVec toEye;
    VuVec ofs;
    IVec4 scr[4];
    s32 colorA[4];
    s32 colorB[4];
    BoltPoint *point;
    BoltPoint **link;
    BoltPoint *next;
    PacketStrip *packet;
    s32 isOff;
    s32 isFirst;
    s32 i;
    s32 j;

    func_0029D920(mtx);
    sceVu0CopyVector(eye, D_00387A34->eye);
    isFirst = 1;
    i = 0;
    sceVu0AddVector(base, bolt->pos, bolt->startOfs);
    for (link = &bolt->first; *link != NULL; link = &point->next) {
        point = *link;
        next = point->next;
        if (next == NULL || !(point->flags & POINT_SHOWN)) {
            continue;
        }
        isOff = 0;
        sceVu0SubVector(side, next->pos, point->pos);
        sceVu0AddVector(pos, base, point->pos);
        pos[3] = 1.0f;
        sceVu0SubVector(toEye, pos, eye);
        sceVu0OuterProduct(side, side, toEye);
        sceVu0Normalize(side, side);
        if (isFirst) {
            sceVu0ScaleVectorXYZ(ofs, side, point->widthB);
            sceVu0AddVector(quad[0], pos, ofs);
            quad[0][3] = 1.0f;
            sceVu0ScaleVectorXYZ(ofs, side, -point->widthA);
            sceVu0AddVector(quad[1], pos, ofs);
            quad[1][3] = 1.0f;
        } else {
            sceVu0CopyVector(quad[0], last[0]);
            sceVu0CopyVector(quad[1], last[1]);
        }
        sceVu0ScaleVectorXYZ(ofs, side, next->widthB);
        sceVu0AddVector(quad[2], pos, ofs);
        quad[2][3] = 1.0f;
        isFirst = 0;
        sceVu0ScaleVectorXYZ(ofs, side, -next->widthA);
        sceVu0AddVector(quad[3], pos, ofs);
        quad[3][3] = 1.0f;
        sceVu0CopyVector(last[0], quad[2]);
        sceVu0CopyVector(last[1], quad[3]);
        st[0][0] = i % 2;
        st[0][1] = (i + 1) % 2;
        st[0][2] = 1.0f;
        st[0][3] = 0.0f;
        st[1][0] = i % 2;
        st[1][1] = i % 2;
        st[1][2] = 1.0f;
        st[1][3] = 0.0f;
        st[2][0] = (i + 1) % 2;
        st[2][1] = (i + 1) % 2;
        st[2][2] = 1.0f;
        st[2][3] = 0.0f;
        st[3][0] = (i + 1) % 2;
        st[3][1] = i % 2;
        st[3][2] = 1.0f;
        st[3][3] = 0.0f;
        for (j = 0; j < 4; j++) {
            func_00312F18(scr[j], mtx, quad[j], 1);
            sceVu0ScaleVector(stq[j], st[j], 1.0f / scr[j][3]);
            if ((u32)scr[j][0] > SCREEN_MAX) {
                isOff = 1;
                break;
            }
            if ((u32)scr[j][1] > SCREEN_MAX) {
                isOff = 1;
                break;
            }
            if (scr[j][2] < 0) {
                isOff = 1;
                break;
            }
        }
        if (!isOff) {
            packet = (PacketStrip *)gPacketCur;
            gPacketCur += sizeof(PacketStrip);
            if (packet == NULL) {
                break;
            }
            packet->prim = 0x1C | POLY_ALPHA_BLEND;
            packet->tag = PACKET_TAG(8);
            packet->gifTag = 0xE400000000008001;
            packet->gifRegs = 0x42142142142160;
            colorA[0] = point->color[0] * 255.0f;
            colorA[1] = point->color[1] * 255.0f;
            colorA[2] = point->color[2] * 255.0f;
            colorA[3] = point->color[3] * 255.0f * alpha;
            colorB[0] = next->color[0] * 255.0f;
            colorB[1] = next->color[1] * 255.0f;
            colorB[2] = next->color[2] * 255.0f;
            colorB[3] = next->color[3] * 255.0f * alpha;
            packet->vtx[0].r = colorA[0];
            packet->vtx[0].g = colorA[1];
            packet->vtx[0].b = colorA[2];
            packet->vtx[0].a = colorA[3];
            packet->vtx[0].q = stq[0][2];
            packet->vtx[1].r = colorA[0];
            packet->vtx[1].g = colorA[1];
            packet->vtx[1].b = colorA[2];
            packet->vtx[1].a = colorA[3];
            packet->vtx[1].q = stq[1][2];
            packet->vtx[2].r = colorB[0];
            packet->vtx[2].g = colorB[1];
            packet->vtx[2].b = colorB[2];
            packet->vtx[2].a = colorB[3];
            packet->vtx[2].q = stq[2][2];
            packet->vtx[3].r = colorB[0];
            packet->vtx[3].g = colorB[1];
            packet->vtx[3].b = colorB[2];
            packet->vtx[3].a = colorB[3];
            packet->vtx[3].q = stq[3][2];
            packet->vtx[0].s = stq[0][0];
            packet->vtx[0].t = stq[0][1];
            packet->vtx[1].s = stq[1][0];
            packet->vtx[1].t = stq[1][1];
            packet->vtx[2].s = stq[2][0];
            packet->vtx[2].t = stq[2][1];
            packet->vtx[3].s = stq[3][0];
            packet->vtx[3].t = stq[3][1];
            packet->vtx[0].x = scr[0][0];
            packet->vtx[0].y = scr[0][1];
            packet->vtx[0].z = scr[0][2];
            packet->vtx[0].f = 0xFF;
            packet->vtx[1].x = scr[1][0];
            packet->vtx[1].y = scr[1][1];
            packet->vtx[1].z = scr[1][2];
            packet->vtx[1].f = 0xFF;
            packet->vtx[2].x = scr[2][0];
            packet->vtx[2].y = scr[2][1];
            packet->vtx[2].z = scr[2][2];
            packet->vtx[2].f = 0xFF;
            packet->vtx[3].x = scr[3][0];
            packet->vtx[3].y = scr[3][1];
            packet->vtx[3].z = scr[3][2];
            packet->vtx[3].f = 0xFF;
            packet->tex0 = work->tex0;
            /* `w` of the third corner where the depth of the fourth was meant */
            Packet_Add(packet, (scr[0][2] + scr[2][2] + (scr[2][3] + scr[1][2])) >> 10, 1);
        }
        i++;
    }
}

s32 Lightning_InitBolt(Lightning *work, Bolt *bolt, s32 side, s32 kind, s32 nodeA, s32 nodeB, f32 *dirA, f32 *dirB,
                       f32 size, f32 rate) {
    VuVec start;
    VuVec end;
    VuVec to;
    VuVec diff;
    f32 x;
    f32 y;
    f32 z;
    f32 back;
    s32 num;

    bolt->kind = kind;
    bolt->flags |= BOLT_USED;
    bolt->nodeA = nodeA;
    bolt->nodeB = nodeB;
    bolt->time = 30.0f;
    Side_GetNodePos(side, bolt->pos, nodeA);
    bolt->startOfs[0] = dirA[0] * size;
    bolt->startOfs[1] = dirA[1] * size;
    bolt->startOfs[2] = 1.0f;
    bolt->endOfs[0] = dirB[0] * size;
    bolt->endOfs[1] = dirB[1] * size;
    bolt->endOfs[2] = 1.0f;
    bolt->rate = rate;
    Side_GetNodePos(side, to, bolt->nodeB);
    sceVu0SubVector(to, to, bolt->pos);
    x = bolt->pos[0] + to[0] * bolt->rate;
    y = bolt->pos[1] + to[1] * bolt->rate;
    z = bolt->pos[2] + to[2] * bolt->rate;
    start[0] = x + bolt->startOfs[0];
    start[1] = y + bolt->startOfs[1];
    start[2] = z + bolt->startOfs[2];
    start[3] = 1.0f;
    end[0] = x + bolt->endOfs[0];
    end[1] = y + bolt->endOfs[1];
    end[2] = z + bolt->endOfs[2];
    end[3] = 1.0f;
    sceVu0SubVector(diff, end, start);
    sceVu0Normalize(bolt->dir, diff);
    bolt->side[0] = (dirA[0] + dirB[0]) * 0.5f;
    bolt->side[1] = (dirA[1] + dirB[1]) * 0.5f;
    bolt->side[2] = (dirA[2] + dirB[2]) * 0.5f;
    bolt->side[3] = 1.0f;
    sceVu0Normalize(bolt->side, bolt->side);
    back = work->size * 0.6f;
    bolt->startOfs[0] -= bolt->side[0] * back;
    bolt->startOfs[1] -= bolt->side[1] * back;
    bolt->startOfs[2] -= bolt->side[2] * back;
    bolt->endOfs[0] -= bolt->side[0] * back;
    bolt->endOfs[1] -= bolt->side[1] * back;
    bolt->endOfs[2] -= bolt->side[2] * back;
    num = sqrtf(sceVu0InnerProduct(diff, diff)) / work->size + 3.0f;
    if (num > BOLT_POINT_MAX) {
        num = BOLT_POINT_MAX;
    }
    Bolt_AddPoints(bolt, num);
    if (bolt->num >= 3) {
        Bolt_SetPoints(bolt, start, end, work->size);
    } else {
        Bolt_Free(bolt);
        return 0;
    }
    work->boltNum++;
    return 1;
}

void Lightning_UpdateBolts(Lightning *work, s32 side) {
    VuVec to;
    Bolt *bolt;
    s32 i;

    for (i = 0; i < BOLT_NUM; i++) {
        bolt = &work->bolt[i];
        if (!(bolt->flags & BOLT_USED)) {
            continue;
        }
        if (!(bolt->flags & BOLT_END)) {
            Side_GetNodePos(side, bolt->pos, bolt->nodeA);
            Side_GetNodePos(side, to, bolt->nodeB);
            sceVu0SubVector(to, to, bolt->pos);
            bolt->pos[0] += to[0] * bolt->rate;
            bolt->pos[1] += to[1] * bolt->rate;
            bolt->pos[2] += to[2] * bolt->rate;
            if (Bolt_Move(bolt, work->size)) {
                bolt->flags |= BOLT_END;
            }
            if (!(bolt->flags & BOLT_FULL) && bolt->shown < bolt->num) {
                bolt->shown += bolt->num;
                if (bolt->shown >= bolt->num) {
                    bolt->shown = bolt->num;
                    bolt->flags |= BOLT_FULL;
                }
            }
            if ((bolt->flags & BOLT_FULL) && bolt->shown > 0) {
                bolt->shown = bolt->shown - rand() % 2 - 2;
                if (bolt->shown < 0) {
                    bolt->shown = 0;
                }
            }
            bolt->time -= 1.0f;
            if (bolt->time <= 0.0f) {
                bolt->flags |= BOLT_END;
            }
        } else {
            Bolt_Free(bolt);
            bolt->flags = 0;
            work->boltNum--;
        }
    }
}

void Lightning_DrawBolts(Lightning *work, f32 alpha) {
    Bolt *bolt = work->bolt;
    s32 i;

    for (i = 0; i < BOLT_NUM; i++, bolt++) {
        if (bolt->flags & BOLT_USED) {
            Lightning_DrawBolt(work, bolt, alpha);
        }
    }
}

s32 Lightning_AddSpark(Lightning *work, s32 tex, s32 nodeA, s32 nodeB, f32 *ofs, f32 size, f32 rate) {
    LightningSpark *spark = NULL;
    s32 i;

    for (i = 0; i < SPARK_NUM; i++) {
        if (work->spark[i].flags == 0) {
            spark = &work->spark[i];
            break;
        }
    }
    if (spark == NULL) {
        return 0;
    }
    spark->flags |= 1;
    spark->tex = tex;
    if (tex == 0) {
        spark->time = 6.0f;
        spark->color[0] = 50.0f / 255.0f;
        spark->color[1] = 30.0f / 255.0f;
        spark->color[2] = 150.0f / 255.0f;
        spark->color[3] = 150.0f / 255.0f;
    } else {
        spark->time = 3.0f;
        spark->color[0] = 128.0f / 255.0f;
        spark->color[1] = 128.0f / 255.0f;
        spark->color[2] = 128.0f / 255.0f;
        spark->color[3] = 96.0f / 255.0f;
    }
    spark->nodeA = nodeA;
    spark->nodeB = nodeB;
    sceVu0CopyVector(spark->ofs, ofs);
    spark->rate = rate;
    spark->size = size;
    spark->sizeStep = -(size * 0.2f) / spark->time;
    spark->alphaStep = -(spark->color[3] / (spark->time + 1.0f));
    spark->frame = rand() % 4;
    spark->angle = RAND_FLOAT() * PI2;
    if (spark->angle >= PI) {
        spark->angle -= PI2;
    }
    return 1;
}

void Lightning_UpdateSparks(Lightning *work, s32 side) {
    VuVec to;
    LightningSpark *spark;
    s32 i;

    for (i = 0; i < SPARK_NUM; i++) {
        spark = &work->spark[i];
        if (!(spark->flags & 1)) {
            continue;
        }
        Side_GetNodePos(side, spark->pos, spark->nodeA);
        Side_GetNodePos(side, to, spark->nodeB);
        sceVu0SubVector(to, to, spark->pos);
        spark->pos[0] += to[0] * spark->rate;
        spark->pos[1] += to[1] * spark->rate;
        spark->pos[2] += to[2] * spark->rate;
        sceVu0AddVector(spark->pos, spark->pos, spark->ofs);
        spark->size += spark->sizeStep;
        spark->color[3] += spark->alphaStep;
        if (spark->color[3] < 0.0f) {
            spark->color[3] = 0.0f;
        }
        spark->rect[0] = (spark->frame % 2) * 0.5f;
        spark->rect[1] = (spark->frame / 2) * 0.5f;
        spark->rect[2] = spark->rect[0] + 0.5f;
        spark->rect[3] = spark->rect[1] + 0.5f;
        spark->frame++;
        if (spark->frame >= 4) {
            spark->frame = 0;
        }
        spark->time -= 1.0f;
        if (spark->time < 0.0f) {
            spark->flags = 0;
        }
    }
}

void Lightning_DrawSparks(Lightning *work, f32 alpha) {
    TexSet *set = &gLightning->tex[1].set;
    LightningSpark *spark;
    s32 i;

    for (i = 0, spark = work->spark; i < SPARK_NUM; i++, spark++) {
        if (spark->flags & 1) {
            Prim_DrawTurnedOffset(spark->color[0] * 255.0f, spark->color[1] * 255.0f, spark->color[2] * 255.0f,
                          spark->color[3] * 255.0f * alpha, spark->pos[0], spark->pos[1], spark->pos[2], spark->rect[0],
                          spark->rect[1], spark->rect[2], spark->rect[3], spark->angle, 0, 0, 0x40, 0x40, 0,
                          spark->size * 4096.0f, 0, 1, &set->entry[spark->tex]);
        }
    }
}

static __inline__ Bolt *Lightning_GetFreeBolt(Lightning *work) {
    Bolt *bolt = NULL;
    s32 i;

    for (i = 0; i < BOLT_NUM; i++) {
        if (work->bolt[i].flags == 0) {
            bolt = &work->bolt[i];
            break;
        }
    }
    return bolt;
}

static __inline__ BoltParam *Lightning_GetParam(s32 kind) {
    return &gLightning->param[kind];
}

#ifdef NON_MATCHING
/* The original calculates the address of the parameters anew where ours keeps it. */
void Lightning_Add(Lightning *work, s32 side) {
    s32 kinds[4];
    s32 pool[4];
    VuMtx mtx;
    VuVec dirStart;
    VuVec dirEnd;
    VuVec dirA;
    VuVec dirB;
    VuVec posA;
    VuVec posB;
    VuVec diff;
    VuVec angles;
    VuVec ofs;
    s32 idx = 0;
    s32 num = 0;
    s32 isOther = 0;
    s32 isNew = 0;
    s32 *order;
    Bolt *bolt;
    f32 angle;
    f32 turnA;
    f32 turnB;
    f32 rate;
    f32 size;
    f32 sparkSize;
    s32 kind;
    s32 nodeA;
    s32 nodeB;
    s32 i;
    s32 j;

    if (Aura_IsShown(side)) {
        if (Aura_IsBurstGrowing(side) || work->boltNum <= 0 || rand() % 12 == 0) {
            num = 3;
        }
    } else if (DashAura_IsShown(side)) {
        if (work->boltNum <= 0 || rand() % 6 == 0) {
            num = 3;
        }
    } else {
        if (work->boltNum <= 0 || rand() % 18 == 0) {
            num = 3;
        }
    }
    if (work->state & 8) {
        if (rand() % 20 == 0) {
            num = 3;
        }
    }
    if (num > 0) {
        isNew = 1;
        isOther = work->isOther;
        work->isOther ^= 1;
        if (work->orderIdx == 0) {
            for (j = 0; j < BODY_KIND_NUM; j++) {
                pool[j] = j;
            }
            for (i = BODY_KIND_NUM, order = work->order; i != 0; i--, order++) {
                idx = rand() % i;
                *order = pool[idx];
                for (j = idx; j < i - 1; j++) {
                    pool[j] = pool[j + 1];
                }
            }
        }
        kinds[0] = work->order[work->orderIdx];
        if (isOther) {
            kinds[1] = 5;
            kinds[2] = 6;
        } else {
            kinds[1] = 4;
            kinds[2] = 7;
        }
        idx = 0;
    }
    while (num != 0) {
        bolt = Lightning_GetFreeBolt(work);
        if (bolt == NULL) {
            break;
        }
        kind = kinds[idx % 3];
        idx++;
        if (!isOther) {
            angle = work->angleA;
            turnA = -(RAND_FLOAT() * 0.35f + 0.05f) * PI;
            turnB = -(RAND_FLOAT() * 0.62831855f + 1.5707964f);
        } else {
            angle = work->angleB;
            turnA = (RAND_FLOAT() * 0.35f + 0.05f) * PI;
            turnB = RAND_FLOAT() * 0.62831855f + 1.5707964f;
        }
        nodeA = Lightning_GetParam(kind)->nodeA;
        nodeB = Lightning_GetParam(kind)->nodeB;
        rate = gLightning->param[kind].rateRange * RAND_FLOAT() + Lightning_GetParam(kind)->rate;
        if (DashAura_IsShown(side)) {
            size = Lightning_GetParam(kind)->size * 1.4f * work->size;
        } else {
            size = Lightning_GetParam(kind)->size * work->size;
        }
        dirStart[0] = 0.0f;
        dirStart[1] = 1.0f;
        if (kind < 4) {
            dirStart[2] = RAND_FLOAT() * 0.3f + -0.9f;
        } else {
            dirStart[2] = RAND_FLOAT() * 0.1f + -0.6f;
        }
        dirStart[3] = 1.0f;
        sceVu0Normalize(dirStart, dirStart);
        angle += turnA;
        sceVu0UnitMatrix(mtx);
        if (angle >= PI) {
            angle -= PI2;
        } else if (angle <= -PI) {
            angle += PI2;
        }
        sceVu0RotMatrixZ(mtx, mtx, angle);
        sceVu0ApplyMatrix(dirA, mtx, dirStart);
        dirEnd[0] = 0.0f;
        dirEnd[1] = 1.0f;
        if (kind < 4) {
            dirEnd[2] = 0.4f - RAND_FLOAT() * 0.25f;
        } else {
            dirEnd[2] = 0.5f - RAND_FLOAT() * 0.2f;
        }
        dirEnd[3] = 1.0f;
        sceVu0Normalize(dirEnd, dirEnd);
        angle += turnB;
        sceVu0UnitMatrix(mtx);
        if (angle >= PI) {
            angle -= PI2;
        } else if (angle <= -PI) {
            angle += PI2;
        }
        sceVu0RotMatrixZ(mtx, mtx, angle);
        sceVu0ApplyMatrix(dirB, mtx, dirEnd);
        Side_GetNodePos(side, posA, nodeA);
        Side_GetNodePos(side, posB, nodeB);
        sceVu0SubVector(diff, posA, posB);
        sceVu0Normalize(diff, diff);
        sceVu0UnitMatrix(mtx);
        angles[0] = asinf(diff[1]);
        func_00312888(mtx, mtx, angles[0]);
        angles[1] = atan2f(diff[0], diff[2]) + PI;
        if (angles[1] >= PI) {
            angles[1] -= PI2;
        }
        sceVu0RotMatrixY(mtx, mtx, angles[1]);
        sceVu0ApplyMatrix(dirA, mtx, dirA);
        sceVu0Normalize(dirA, dirA);
        sceVu0ApplyMatrix(dirB, mtx, dirB);
        sceVu0Normalize(dirB, dirB);
        if (!Lightning_InitBolt(work, bolt, side, kind, nodeA, nodeB, dirA, dirB, size, rate)) {
            break;
        }
        sceVu0ScaleVector(ofs, dirA, size * 0.8f);
        if (DashAura_IsShown(side)) {
            sparkSize = (RAND_FLOAT() * 0.25f + 0.7f) * 0.42f * work->size * 1.4f;
        } else {
            sparkSize = (RAND_FLOAT() * 0.25f + 0.7f) * 0.42f * work->size;
        }
        Lightning_AddSpark(work, 0, nodeA, nodeB, ofs, sparkSize, rate);
        if (!isOther) {
            work->angleA = angle;
        } else {
            work->angleB = angle;
        }
        num--;
        isOther ^= 1;
    }
    if (isNew) {
        work->orderIdx++;
        if (work->orderIdx >= BODY_KIND_NUM) {
            work->orderIdx = 0;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/lightning", Lightning_Add);
/* Its constants, as the C above would leave them between those of its neighbours. */
__asm__(".section .lit4\n"
        ".globl D_00384AEC\nD_00384AEC: .word 0x4EFFFFFF\n"
        ".globl D_00384AF0\nD_00384AF0: .word 0x40490FDA\n"
        ".globl D_00384AF4\nD_00384AF4: .word 0x40C90FDA\n"
        ".globl D_00384AF8\nD_00384AF8: .word 0x3EB33333\n"
        ".globl D_00384AFC\nD_00384AFC: .word 0x3D4CCCCC\n"
        ".globl D_00384B00\nD_00384B00: .word 0x3F20D97A\n"
        ".globl D_00384B04\nD_00384B04: .word 0x3FC90FDA\n"
        ".globl D_00384B08\nD_00384B08: .word 0x3EB33333\n"
        ".globl D_00384B0C\nD_00384B0C: .word 0x3D4CCCCC\n"
        ".globl D_00384B10\nD_00384B10: .word 0x3F20D97A\n"
        ".globl D_00384B14\nD_00384B14: .word 0x3FC90FDA\n"
        ".globl D_00384B18\nD_00384B18: .word 0x3FB33333\n"
        ".globl D_00384B1C\nD_00384B1C: .word 0x3E999999\n"
        ".globl D_00384B20\nD_00384B20: .word 0xBF666666\n"
        ".globl D_00384B24\nD_00384B24: .word 0x3DCCCCCC\n"
        ".globl D_00384B28\nD_00384B28: .word 0xBF199999\n"
        ".globl D_00384B2C\nD_00384B2C: .word 0xC0490FDA\n"
        ".globl D_00384B30\nD_00384B30: .word 0x3ECCCCCC\n"
        ".globl D_00384B34\nD_00384B34: .word 0x3E4CCCCC\n"
        ".globl D_00384B38\nD_00384B38: .word 0xC0490FDA\n"
        ".globl D_00384B3C\nD_00384B3C: .word 0x3F4CCCCC\n"
        ".globl D_00384B40\nD_00384B40: .word 0x3F333333\n"
        ".globl D_00384B44\nD_00384B44: .word 0x3ED70A3D\n"
        ".globl D_00384B48\nD_00384B48: .word 0x3FB33333\n"
        ".globl D_00384B4C\nD_00384B4C: .word 0x3F333333\n"
        ".globl D_00384B50\nD_00384B50: .word 0x3ED70A3D\n"
        ".section .text\n");
#endif

#ifdef NON_MATCHING
/* The original reads `tex0` back one instruction later. */
void Lightning_SendTex(Lightning *work) {
    LightningTex *tex = &gLightning->tex[0];
    TexSet *set = &gLightning->tex[0].set;
    s64 clut;
    u64 tex0;
    s32 i;

    if (!tex->isSent) {
        tex->tex0 = EftTex_AddImage(&set->entry[0], 1, 0);
        clut = EftTex_AddClut(&set->entry[0]);
        work->tex0 = ((u64)clut << 37) | tex->tex0;
        tex->hasClut = 1;
        tex->isSent = 1;
        tex->clut = clut;
        set = &gLightning->tex[1].set;
        tex0 = EftTex_AddImage(&set->entry[0], 1, 0);
        for (i = 0; i < set->num; i++) {
            set->entry[i].tex0 = tex0 | ((u64)EftTex_AddClut(&set->entry[i]) << 37);
        }
    } else {
        if (!(tex->hasClut & 1)) {
            clut = EftTex_AddClut(&set->entry[0]);
        } else {
            clut = tex->clut;
        }
        work->tex0 = tex->tex0 | ((u64)clut << 37);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/lightning", Lightning_SendTex);
#endif

void Lightning_ReadFighter(Lightning *work, s32 side) {
    work->state = func_00207F88(side);
    work->size = Side_GetHeight(side) / FIGHTER_SIZE;
}

void Lightning_TaskInit(EftTask *task, void *arg) {
    Lightning *work = task->work;
    LightningTaskParam *param = arg;

    memset(work, 0, sizeof(Lightning));
    work->side = param->side;
    work->flags |= LIGHTNING_USED;
    Lightning_ReadFighter(work, param->side);
}

void Lightning_TaskTerm(EftTask *task) {
    Lightning *work = task->work;
    LightningTaskParam *param = (LightningTaskParam *)&work->side;
    Bolt *bolt = &work->bolt[0];

    Bolt_Free(bolt);
    bolt->flags = 0;
    gLightning->task[param->side] = NULL;
}

void Lightning_TaskUpdate(EftTask *task) {
    Lightning *work = task->work;
    LightningTaskParam *param = (LightningTaskParam *)&work->side;
    s32 isBusy = 0;
    s32 i;

    if (func_0020A5C0(param->side)) {
        work->flags |= LIGHTNING_CHANGED;
    }
    if (work->flags & LIGHTNING_CHANGED) {
        Lightning_ReadFighter(work, param->side);
        work->flags &= ~LIGHTNING_CHANGED;
    }
    if (!(gBattle->flags & 0x100)) {
        if (!(work->flags & LIGHTNING_STOPS)) {
            Lightning_Add(work, param->side);
        }
        Lightning_UpdateBolts(work, param->side);
        Lightning_UpdateSparks(work, param->side);
        if (work->flags & LIGHTNING_STOPS) {
            for (i = 0; i < BOLT_NUM; i++) {
                if (work->bolt[i].flags != 0) {
                    isBusy = 1;
                    break;
                }
            }
            for (i = 0; i < SPARK_NUM; i++) {
                if (work->spark[i].flags != 0) {
                    isBusy = 1;
                    break;
                }
            }
            if (!isBusy) {
                work->flags |= LIGHTNING_END;
            }
        }
    }
    if (work->flags & LIGHTNING_END) {
        EftTask_End(task);
    } else {
        Lightning_SendTex(work);
    }
}

void Lightning_TaskPostUpdate(EftTask *task) {
}

void Lightning_TaskReset(EftTask *task) {
    Lightning *work = task->work;

    gLightning->task[work->side] = NULL;
    EftTask_End(task);
}

void Lightning_TaskDraw(EftTask *task) {
    Lightning *work = task->work;
    LightningTaskParam *param = (LightningTaskParam *)&work->side;
    f32 alpha = 1.0f;

    if (func_0020A508(param->side)) {
        return;
    }
    if (func_00209888(param->side) && func_0020A490(param->side)) {
        alpha = 0.3f;
    }
    Lightning_DrawBolts(work, alpha);
    Lightning_DrawSparks(work, alpha);
}

void LightningSet_Init(EftTask *task, void *param) {
    LightningTex *tex;
    s32 i;

    gLightning = EftHeap_Alloc(EftHeap_GetCur(), sizeof(LightningWork));
    memset(gLightning, 0, sizeof(LightningWork));
    gLightning->charNum = BtlScene_GetCharCount();
    gLightning->pointNum = gLightning->charNum * POINT_NUM;
    gLightning->point = EftHeap_Alloc(EftHeap_GetCur(), gLightning->pointNum * sizeof(BoltPoint));
    memset(gLightning->point, 0, gLightning->pointNum * sizeof(BoltPoint));
    gLightning->task = EftHeap_Alloc(EftHeap_GetCur(), gLightning->charNum * sizeof(EftTask *));
    memset(gLightning->task, 0, gLightning->charNum * sizeof(EftTask *));
    tex = &gLightning->tex[0];
    tex->file = BtlScene_GetCommonEntry(TEX_FILE);
    tex = &gLightning->tex[1];
    tex->file = BtlScene_GetCommonEntry(TEX_FILE + 1);
    for (i = 0; i < TEX_NUM; i++) {
        TexSet_Read(&gLightning->tex[i].set, gLightning->tex[i].file);
    }
    gLightning->param = (BoltParam *)BtlScene_GetCommonEntry(PARAM_FILE);
    for (i = 0; i < gLightning->charNum; i++) {
        gLightning->task[i] = NULL;
    }
    gLightningGroup = EftTask_MakeGroup(task, gLightning->charNum, sizeof(Lightning));
}

void LightningSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gLightning->task);
    EftHeap_Free(EftHeap_GetCur(), gLightning->point);
    EftHeap_Free(EftHeap_GetCur(), gLightning);
    gLightning = NULL;
}

void LightningSet_Update(EftTask *task) {
    s32 i;

    for (i = 0; i < TEX_NUM; i++) {
        gLightning->tex[i].isSent = 0;
    }
}

void LightningSet_Reset(EftTask *task) {
}

#ifdef NON_MATCHING
/* The original sets the result before it loads the saved register. */
s32 Lightning_Start(s32 side) {
    LightningTaskParam param;
    EftTask *task;

    if (gLightning->task[side] == NULL) {
        param.side = side;
        task = EftTask_Add(gLightningGroup, &gLightningClass, &param);
        if (task != NULL) {
            gLightning->task[side] = task;
        }
    }
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/lightning", Lightning_Start);
#endif

/* Returns 0 if there is nothing to stop. */
s32 Lightning_Stop(s32 side) {
    EftTask *task = gLightning->task[side];
    Lightning *work;

    if (task != NULL) {
        work = task->work;
        if (!(work->flags & LIGHTNING_USED)) {
            return 0;
        }
        work->flags |= LIGHTNING_STOPS;
    }
    return 1;
}
