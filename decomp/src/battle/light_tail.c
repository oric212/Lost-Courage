#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * A band of light that trails behind something: the places where its head was, joined by quads that face the camera.
 * The head is moved from outside, or flies to a target by itself. Where the band bends too much, glows hide the gap.
 */

#define TAIL_NUM 15
#define POINT_MAX 20
#define POINT_NUM_SPLIT 15
#define POINT_NUM_SHORT 8 /* of a tail that is moved from outside, with two pictures on the screen */
#define TEX_NUM 4

/* LightTail.tex */
#define TEX_END 0
#define TEX_MIDDLE 1
#define TEX_HEAD 2
#define TEX_GLOW 3

/* LightTail.flags */
#define TAIL_FADES 1

#define SPEED_MAX 100.0f
#define WIDTH_MIN 0.1f
#define BEND_MIN 0.82f
#define DIST_MIN 0.8f
#define GLOW_SIZE 9.45943f

typedef struct {
    EmitTexSet *texSet;
    s32 side;
    u8 kind; /* 0x8 */
    f32 speed;
    f32 speedStep; /* 0x10 */
    f32 turn;      /* how much the target pulls */
    f32 turnStep;
    f32 width;
    f32 widthMax; /* 0x20 */
    s32 time;     /* how many pictures are left, -1: no end */
    s32 flags;    /* 0x28 */
    s32 fadeTime;
    f32 *target;             /* 0x30 */
    VuVec pos;               /* 0x40 */
    VuVec dir;               /* 0x50 */
    VuVec color;             /* 0x60 */
    VuVec point[POINT_MAX];  /* 0x70 */
    s32 pointNum;            /* 0x1B0 */
    s32 texIdx;
    s32 texNum;              /* 0x1B8 */
    TexEntry entry[TEX_NUM]; /* 0x1C0 */
    u64 tex0[TEX_NUM];       /* 0x200 */
} LightTail;                 /* 0x220 */

typedef struct {
    EftGroup *group;
    EmitTexSet tex; /* 0x8 */
} LightTailSet;     /* 0x110 */

void LightTailSet_Update(EftTask *task);
void LightTailSet_Init(EftTask *task, void *param);
void LightTailSet_Term(EftTask *task);
void LightTail_Update(EftTask *task);
void LightTail_Init(EftTask *task, void *param);
void LightTail_Term(EftTask *task);
void LightTail_Reset(EftTask *task);
void LightTail_Draw(EftTask *task);
void LightTail_SendTex(LightTail *tail);
void LightTail_SetTex(LightTail *tail, TexEntry *entry);
void LightTail_DrawGlow(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, f32 width, f32 height, f32 u0, f32 v0, f32 u1,
                        f32 v1, f32 scale, f32 angle, s32 layer, u64 tex0);

EftClass gLightTailSetClass = { LightTailSet_Update, LightTailSet_Init, LightTailSet_Term };
EftClass gLightTailClass = {
    LightTail_Update, LightTail_Init, LightTail_Term, NULL, LightTail_Reset, LightTail_Draw,
};
VuVec gLightTailNoTarget = { 0.0f, 0.0f, 0.0f, 1.0f };

LightTailSet *gLightTail = NULL;

EftTask *LightTail_AddHoming(f32 *pos, f32 *dir, s32 time, f32 *target, f32 speed, f32 speedStep, f32 turn, f32 turnStep) {
    LightTail tail;
    s32 i;

    memset(&tail, 0, sizeof(LightTail));
    tail.pointNum = POINT_MAX;
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        tail.pointNum = POINT_NUM_SPLIT;
    }
    Vec4_Copy(tail.pos, pos);
    for (i = 0; i < tail.pointNum; i++) {
        Vec4_Copy(tail.point[i], pos);
    }
    Vec4_Copy(tail.dir, dir);
    Vec3_Normalize(tail.dir, tail.dir);
    tail.speed = speed;
    tail.speedStep = speedStep;
    tail.turn = turn;
    tail.turnStep = turnStep;
    tail.time = time;
    tail.target = target;
    tail.texIdx = 0;
    tail.texNum = TEX_NUM;
    tail.texSet = &gLightTail->tex;
    return func_001F3398(gLightTail->group, &gLightTailClass, &tail);
}

/* The tail of something that moves by itself, see LightTail_SetPos. */
EftTask *LightTail_Add(u8 kind, s32 side, f32 *pos, f32 *color, EmitTexSet *tex, f32 width) {
    LightTail tail;
    VuVec dir = { 0.0f, 0.0f, 0.0f, 1.0f };
    s32 i;

    memset(&tail, 0, sizeof(LightTail));
    tail.side = side;
    tail.kind = kind;
    tail.pointNum = POINT_MAX;
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        tail.pointNum = POINT_NUM_SHORT;
    }
    Vec4_Copy(tail.pos, pos);
    for (i = 0; i < tail.pointNum; i++) {
        Vec4_Copy(tail.point[i], pos);
    }
    Vec4_Copy(tail.dir, dir);
    Vec3_Normalize(tail.dir, tail.dir);
    Vec4_Copy(tail.color, color);
    tail.width = width;
    tail.widthMax = width;
    tail.speed = 1.0f;
    tail.speedStep = 1.0f;
    tail.turn = 0.2f;
    tail.turnStep = 0.01f;
    tail.time = -1;
    tail.texSet = tex;
    tail.texIdx = 0;
    tail.texNum = TEX_NUM;
    tail.target = gLightTailNoTarget;
    LightTail_SetTex(&tail, tex->entry);
    return func_001F3398(gLightTail->group, &gLightTailClass, &tail);
}

void LightTail_FadeOut(EftTask *task, s32 time) {
    if (task != NULL && task->cls->update == LightTail_Update) {
        LightTail *tail = task->work;

        tail->fadeTime = time;
        tail->flags |= TAIL_FADES;
    }
}

void LightTail_SetColor(EftTask *task, f32 *color) {
    if (task != NULL && task->cls->update == LightTail_Update) {
        LightTail *tail = task->work;

        Vec4_Copy(tail->color, color);
    }
}

void LightTail_GetPos(EftTask *task, f32 *pos) {
    if (task != NULL && task->cls->update == LightTail_Update) {
        LightTail *tail = task->work;

        Vec4_Copy(pos, tail->pos);
    }
}

void LightTail_SetPos(EftTask *task, f32 *pos) {
    if (task != NULL && task->cls->update == LightTail_Update) {
        LightTail *tail = task->work;

        Vec4_Copy(tail->pos, pos);
    }
}

void LightTail_SetWidth(EftTask *task, f32 width) {
    if (task != NULL && task->cls->update == LightTail_Update) {
        LightTail *tail = task->work;

        tail->width = width;
        tail->widthMax = width;
    }
}

void LightTailSet_Init(EftTask *task, void *param) {
    gLightTail = EftHeap_Alloc(EftHeap_GetCur(), sizeof(LightTailSet));
    memset(gLightTail, 0, sizeof(LightTailSet));
    gLightTail->group = func_001F3048(task, TAIL_NUM, sizeof(LightTail));
}

void LightTailSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gLightTail);
    gLightTail = NULL;
}

void LightTailSet_Update(EftTask *task) {
    gLightTail->tex.isSent = 0;
}

void LightTail_Init(EftTask *task, void *param) {
    LightTail *tail = task->work;

    *tail = *(LightTail *)param;
}

void LightTail_Term(EftTask *task) {
}

void LightTail_Reset(EftTask *task) {
    func_001F3638(task);
}

void LightTail_Update(EftTask *task) {
    LightTail *tail = task->work;
    s32 i;

    if (!BtlScene_IsEffectStopped(tail->side, tail->kind)) {
        if (!(tail->flags & TAIL_FADES)) {
            VuVec move;

            for (i = tail->pointNum - 1; i > 0; i--) {
                Vec4_Copy(tail->point[i], tail->point[i - 1]);
            }
            Vec3_Sub(move, tail->target, tail->pos);
            Vec3_Normalize(move, move);
            Vec3_Scale(move, move, tail->turn);
            Vec3_Add(tail->dir, tail->dir, move);
            Vec3_Normalize(tail->dir, tail->dir);
            Vec4_Scale(move, tail->dir, tail->speed);
            Vec4_Copy(tail->point[0], tail->pos);
        }
        tail->speed += tail->speedStep;
        if (tail->speed > SPEED_MAX) {
            tail->speed = SPEED_MAX;
        }
        tail->turn += tail->turnStep;
        if (tail->flags & TAIL_FADES) {
            tail->width -= tail->widthMax / tail->fadeTime;
            if (tail->width <= WIDTH_MIN) {
                func_001F3638(task);
            }
        }
        if (tail->time >= 0) {
            tail->time--;
            if (tail->time <= 0) {
                func_001F3638(task);
            }
        }
    }
    LightTail_SendTex(tail);
}

#define DRAW_GLOW(at) \
    { \
        f32 size = GLOW_SIZE; \
\
        LightTail_DrawGlow(tail->color[0] + level, tail->color[1] + level, tail->color[2] + level, \
                           tail->color[3] * 0.8f, (at)[0], (at)[1], (at)[2], size, size, 0.0f, 0.0f, 1.0f, 1.0f, \
                           tail->width, 0.0f, 1, tail->tex0[TEX_GLOW]); \
    }

void LightTail_Draw(EftTask *task) {
    LightTail *tail = task->work;
    ClipVtx clip[POLY_MAX];
    VuVec side;
    VuVec lastSide;
    VuVec mid;
    VuVec color;
    VuVec eye;
    VuVec toEye;
    VuVec pos[4];
    VuVec last[4];
    IVec4 screen[4];
    f32 width = tail->width;
    VuVec st[4] = {
        { 1.0f, 0.0f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f },
        { 0.0f, 0.0f, 1.0f, 1.0f },
        { 0.0f, 1.0f, 1.0f, 1.0f },
    };
    s32 i;
    s32 isFirst = 1;
    f32 bendMin = BEND_MIN;
    s32 level = -7; /* brightness of the glows against the band */
    VuVec *cur;
    s32 j;

    if (BtlScene_IsEffectHidden(tail->side, tail->kind)) {
        return;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(D_00387A34->toScreen);
    Vec4_Copy(eye, D_00387A34->pos);
    cur = tail->point;
    for (i = 0; i < tail->pointNum - 1; i++) {
        s32 tex = TEX_MIDDLE;
        s32 z;

        if (i == 0) {
            tex = TEX_HEAD;
        }
        if (i == tail->pointNum - 2) {
            tex = TEX_END;
        }
        Vec4_Copy(color, tail->color);
        Vec4_Sub(side, cur[1], cur[0]);
        Vec4_Sub(toEye, cur[0], eye);
        Vec3_Cross(side, side, toEye);
        Vec3_Normalize(side, side);
        if (isFirst) {
            Vec3_ScaleAdd(pos[0], side, width, cur[0]);
            Vec3_ScaleAdd(pos[1], side, -width, cur[0]);
            isFirst = 0;
        } else {
            if (Vec3_Dot(side, lastSide) < 0.0f) {
                Vec3_Scale(side, side, -1.0f);
            }
            if (fabsf(Vec3_Dot(side, lastSide)) < bendMin) {
                color[3] = 0.0f;
                if (tail->flags & TAIL_FADES) {
                    color[3] = tail->color[3];
                }
                if (Vec3_Dist(cur[0], cur[1]) > DIST_MIN) {
                    mid[0] = (cur[0][0] + cur[1][0]) * 0.5f;
                    mid[1] = (cur[0][1] + cur[1][1]) * 0.5f;
                    mid[2] = (cur[0][2] + cur[1][2]) * 0.5f;
                    DRAW_GLOW(cur[0])
                    DRAW_GLOW(mid)
                    DRAW_GLOW(cur[1])
                }
            }
            Vec4_Copy(pos[0], last[0]);
            Vec4_Copy(pos[1], last[1]);
        }
        Vec3_ScaleAdd(pos[2], side, width, cur[1]);
        Vec3_ScaleAdd(pos[3], side, -width, cur[1]);
        Vec4_Copy(lastSide, side);
        Vec4_Copy(last[0], pos[2]);
        Vec4_Copy(last[1], pos[3]);
        pos[0][3] = pos[1][3] = pos[2][3] = pos[3][3] = 1.0f;
        Vu0Cur_ProjectPoints(screen[0], pos, 4, 1);
        z = (screen[0][2] + screen[1][2] + screen[2][2] + screen[3][2]) >> 10;
        for (j = 0; j < 2; j++) {
            ClipVtx_Set(&clip[0], pos[j], st[j], color);
            ClipVtx_Set(&clip[1], pos[j + 1], st[j + 1], color);
            ClipVtx_Set(&clip[2], pos[j + 2], st[j + 2], color);
            ClipPoly_DrawCur(clip, 1, 0, 0, 0, tail->tex0[tex], z);
        }
        cur++;
    }
    Vu0Cur_Pop();
}

/* The first tail of a picture sends the set, the others take the places from it. */
void LightTail_SendTex(LightTail *tail) {
    s32 sent = tail->texSet->isSent;
    s32 mask = 1 << tail->texIdx;
    s32 i;

    if (!(sent & mask)) {
        for (i = 0; i < tail->texNum; i++) {
            tail->tex0[i] = func_001F3830(&tail->entry[i], 1, 0);
            tail->texSet->entry[tail->texIdx + i].tex0 = tail->tex0[i];
        }
        tail->texSet->isSent |= 1 << tail->texIdx;
    } else {
        for (i = 0; i < tail->texNum; i++) {
            tail->tex0[i] = tail->texSet->entry[tail->texIdx + i].tex0;
        }
    }
}

void LightTail_SetTex(LightTail *tail, TexEntry *entry) {
    s32 i;

    for (i = 0; i < TEX_NUM; i++) {
        tail->entry[i] = entry[i];
    }
}

/* A picture that faces the camera. */
void LightTail_DrawGlow(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, f32 width, f32 height, f32 u0, f32 v0, f32 u1,
                        f32 v1, f32 scale, f32 angle, s32 layer, u64 tex0) {
    IVec4 screen[4];
    EmitCorner pos[4];
    VuVec center;
    VuVec dir;
    VuMtx mtx;
    PacketSprite *packet;
    f32 w;
    f32 h;
    s32 i;

    if (angle > PI) {
        angle -= TWO_PI;
    } else if (angle < -PI) {
        angle += TWO_PI;
    }
    w = width * scale;
    h = height * scale;
    w *= 0.0625f;
    h *= 0.0625f;
    Vec4_Set(center, x, y, z, 1.0f);
    Vec4_Sub(dir, D_00387A34->pos, center);
    Vec3_Normalize(dir, dir);
    Mtx_MakeFromDirDown(mtx, dir, angle);
    Vec4_Set(&pos[0].x, -w, -h, 0.0f, 1.0f);
    Vec4_Set(&pos[1].x, w, -h, 0.0f, 1.0f);
    Vec4_Set(&pos[2].x, -w, h, 0.0f, 1.0f);
    Vec4_Set(&pos[3].x, w, h, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(&pos[i].x, mtx, &pos[i].x);
        Vec3_Add(&pos[i].x, &pos[i].x, center);
        pos[i].w = 1.0f;
    }
    Mtx_ProjectPoints(screen[0], D_00387A34->toScreen, (VuVec *)pos, 4, 1);
    if (ClipPoly_IsOffScreen(screen[0]) || ClipPoly_IsOffScreen(screen[1]) || ClipPoly_IsOffScreen(screen[2]) ||
        ClipPoly_IsOffScreen(screen[3])) {
        return;
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = 0xC400000000008001;
    packet->gifRegs = PACKET_SPRITE_REGS;
    packet->r = r;
    packet->g = g;
    packet->b = b;
    packet->a = a;
    packet->q = 1.0f;
    packet->tex0 = tex0;
    packet->vtx[0].s = u0;
    packet->vtx[0].t = v0;
    packet->vtx[1].s = u1;
    packet->vtx[1].t = v0;
    packet->vtx[2].s = u0;
    packet->vtx[2].t = v1;
    packet->vtx[3].s = u1;
    packet->vtx[3].t = v1;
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
    Packet_Add(packet, screen[0][2] >> 8, layer);
}
