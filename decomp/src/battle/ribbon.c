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
 * Ribbons that fly after a target. A ribbon turns towards the target a little faster in
 * every picture and leaves up to ten places behind it, between which its strip is drawn. The set is created, but
 * nothing calls the two functions that create a ribbon.
 */

#define RIBBON_MAX 0x23
#define RIBBON_NODE_NUM 10
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} __attribute__((aligned(16))) RibbonVec;

typedef struct {
    f32 m[4][4];
} __attribute__((aligned(16))) RibbonMtx;

typedef struct {
    s32 unk0;
    VuVec target; /* 0x10 */
    VuVec start;
    VuVec dir; /* 0x30 */
    f32 speed; /* 0x40 */
    f32 turnMax;
    f32 width;
    s32 num;   /* of places */
    s32 color; /* 0x50: 0 to 6 */
} RibbonParam; /* 0x60 */

typedef struct {
    VuVec pos;
    VuVec dir;   /* 0x10 */
    VuVec side;  /* 0x20 */
    VuVec left;  /* 0x30 */
    VuVec right; /* 0x40 */
} RibbonNode; /* 0x50 */

typedef struct {
    RibbonNode node[RIBBON_NODE_NUM];
    f32 unk320;
    f32 unk324;
    f32 unk328;
    RibbonParam param; /* 0x330 */
    s32 drawNum;       /* 0x390 */
    s32 num;
    s32 numMax;
    VuVec dir; /* 0x3A0 */
    f32 turn;  /* 0x3B0 */
    f32 turnTime;
    f32 timeMax;
    f32 time;
    f32 alpha; /* 0x3C0 */
    s16 unk3C4;
} RibbonWork; /* 0x3D0 */

typedef struct {
    TexSet tex;
    EftGroup *group; /* 0x208 */
} RibbonSet; /* 0x210 */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void func_0029D920(VuMtx mtx);
s32 PolyVtx_DrawTex(PolyVtx *poly, VuMtx mtx, TexEntry *tex, s32 layer, s32 z, s32 clut);

void RibbonSet_Update(EftTask *task);
void RibbonSet_Init(EftTask *task, void *param);
void RibbonSet_Term(EftTask *task);
void RibbonSet_Draw(EftTask *task);
void RibbonFx_Update(EftTask *task);
void RibbonFx_Init(EftTask *task, void *param);
void RibbonFx_Term(EftTask *task);
void RibbonFx_Draw(EftTask *task);
void Ribbon_Start(RibbonWork *work, RibbonParam *param);
void Ribbon_Move(EftTask *task);
void Ribbon_Draw(RibbonWork *work);
void Ribbon_UpdateSides(EftTask *task);
void Ribbon_DrawPiece(RibbonNode *a, RibbonNode *b, RibbonMtx mtx, RibbonVec stA, RibbonVec stB, RibbonVec color,
                      s32 arg6, RibbonSet *set, s32 tex, s32 clut);
void Ribbon_SendTex(s32 num);
void Ribbon_GetColor(RibbonVec color, u32 kind);

EftClass gRibbonSetClass = { RibbonSet_Update, RibbonSet_Init, RibbonSet_Term, NULL, NULL, RibbonSet_Draw };
EftClass gRibbonFxClass = { RibbonFx_Update, RibbonFx_Init, RibbonFx_Term, NULL, NULL, RibbonFx_Draw };

s32 gRibbonTexFile = 0xC;
RibbonSet *gRibbonSet = NULL;

void RibbonSet_Update(EftTask *task) {
    EftTask *first = task->group->first;

    if (first != NULL) {
        Ribbon_SendTex((s32)first);
    }
}

void RibbonSet_Init(EftTask *task, void *param) {
    gRibbonSet = EftHeap_Alloc(EftHeap_GetCur(), sizeof(RibbonSet));
    func_001F3DC8(&gRibbonSet->tex, BtlScene_GetCommonEntry(gRibbonTexFile));
    gRibbonSet->group = func_001F3048(task, RIBBON_MAX, sizeof(RibbonWork));
}

void RibbonSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gRibbonSet);
}

void RibbonSet_Draw(EftTask *task) {
}

void RibbonFx_Update(EftTask *task) {
    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        Ribbon_Move(task);
    }
}

void RibbonFx_Init(EftTask *task, void *param) {
    Ribbon_Start(task->work, param);
}

void RibbonFx_Term(EftTask *task) {
}

void RibbonFx_Draw(EftTask *task) {
    RibbonWork *work = task->work;

    Ribbon_UpdateSides(task);
    Ribbon_Draw(work);
}

void Ribbon_Start(RibbonWork *work, RibbonParam *param) {
    s32 i;

    for (i = 0; i < RIBBON_NODE_NUM; i++) {
        Vec4_Copy(work->node[i].pos, param->start);
        Vec4_Copy(work->node[i].dir, param->dir);
    }
    work->turnTime = sqrtf(Vec3_Dot(param->dir, param->dir)) / param->speed;
    work->param = *param;
    Vec4_Scale(work->dir, param->dir, param->speed);
    work->unk3C4 = 2;
    work->alpha = 128.0f;
    work->turn = 0.1f;
    work->numMax = param->num;
    work->num = 2;
    work->drawNum = 2;
    work->timeMax = work->time = RAND_FLOAT() * 20.0f + 10.0f;
    work->unk328 = 0.8f;
    work->unk324 = 1.5f;
    work->unk320 = 1.0f;
}

void Ribbon_Move(EftTask *task) {
    VuVec diff;
    RibbonWork *work = task->work;
    RibbonParam *param = &work->param;
    s32 i;

    work->drawNum = work->num;
    for (i = work->num - 1; i > 0; i--) {
        RibbonNode *node = &work->node[i];
        RibbonNode *prev = &work->node[i - 1];

        Vec4_Copy(node->dir, prev->dir);
        Vec3_Scale(diff, prev->dir, 1.0f);
        Vec4_Add(node->pos, prev->pos, diff);
    }
    Vec4_Sub(diff, param->target, work->node[0].pos);
    Vec3_Normalize(diff, diff);
    work->turn += param->turnMax / work->turnTime;
    if (work->turn > param->turnMax) {
        work->turn = param->turnMax;
    }
    if (Vec3_Dot(work->dir, diff) > 0.0f) {
        Vec3_Scale(diff, diff, work->turn);
        Vec4_Add(work->dir, work->dir, diff);
    }
    Vec3_Normalize(work->dir, work->dir);
    Vec4_Copy(work->node[0].dir, work->dir);
    Vec3_Scale(work->dir, work->dir, param->speed);
    Vec4_Add(work->node[0].pos, work->node[0].pos, work->dir);
    work->time -= 1.0f;
    work->alpha = work->time / work->timeMax * 128.0f;
    work->num++;
    if (work->num > work->numMax) {
        work->num = work->numMax;
    }
    if (work->time < 0.0f) {
        func_001F3638(task);
    }
}

void Ribbon_Draw(RibbonWork *work) {
    RibbonMtx mtx;
    RibbonVec stA;
    RibbonVec stB;
    RibbonVec color;
    RibbonParam *param = &work->param;
    s32 tex;
    s32 i;

    Ribbon_GetColor(color, param->color);
    color.w = work->alpha;
    Vec4_Set(&color.x, 128.0f, 128.0f, 128.0f, work->alpha);
    func_0029D920(mtx.m);
    for (i = 0; i < work->drawNum - 1; i++) {
        RibbonNode *node = &work->node[i];
        RibbonNode *next = &work->node[i + 1];

        if (i != 0 && i != work->drawNum - 2) {
            tex = 7;
        } else {
            tex = 0;
        }
        if (i == work->drawNum - 2) {
            Vec4_Set(&stA.x, 0.015625f, 0.015625f, 0.015625f, 0.984375f);
            Vec4_Set(&stB.x, 0.984375f, 0.015625f, 0.984375f, 0.984375f);
        } else {
            Vec4_Set(&stA.x, 0.984375f, 0.015625f, 0.984375f, 0.984375f);
            Vec4_Set(&stB.x, 0.015625f, 0.015625f, 0.015625f, 0.984375f);
        }
        Ribbon_DrawPiece(node, next, mtx, stA, stB, color, 0, gRibbonSet, tex, param->color);
    }
}

void Ribbon_UpdateSides(EftTask *task) {
    VuMtx toWorld;
    VuVec along;
    VuVec toEye;
    VuVec half;
    RibbonWork *work = task->work;
    RibbonParam *param = &work->param;
    s32 i;

    Mtx_InverseRT(toWorld, *(VuMtx *)D_00387A34);
    for (i = 0; i < work->drawNum; i++) {
        Vec4_Sub(along, work->node[i].pos, work->node[i + 1].pos);
        Vec4_Sub(toEye, toWorld[3], work->node[i].pos);
        Vec3_Cross(work->node[i].side, along, toEye);
        Vec3_Normalize(work->node[i].side, work->node[i].side);
        Vec3_Scale(work->node[i].side, work->node[i].side, param->width);
        Vec3_Scale(half, work->node[i].side, 0.5f);
        Vec4_Add(work->node[i].left, work->node[i].pos, half);
        Vec4_Sub(work->node[i].right, work->node[i].pos, half);
    }
}

void Ribbon_DrawPiece(RibbonNode *a, RibbonNode *b, RibbonMtx mtx, RibbonVec stA, RibbonVec stB, RibbonVec color,
                      s32 arg6, RibbonSet *set, s32 tex, s32 clut) {
    VuVec pos[4];
    IVec4 screen[4];
    VuVec st[4];
    VuVec stq[4];
    PolyVtx poly;
    s32 z;

    st[0][0] = stA.x;
    st[0][1] = stA.y;
    st[0][2] = 1.0f;
    st[0][3] = 0.0f;
    st[1][0] = stA.z;
    st[1][1] = stA.w;
    st[1][2] = 1.0f;
    st[1][3] = 0.0f;
    st[2][0] = stB.x;
    st[2][1] = stB.y;
    st[2][2] = 1.0f;
    st[2][3] = 0.0f;
    st[3][0] = stB.z;
    st[3][1] = stB.w;
    st[3][2] = 1.0f;
    st[3][3] = 0.0f;
    pos[0][0] = a->left[0];
    pos[0][1] = a->left[1];
    pos[0][2] = a->left[2];
    pos[1][0] = a->right[0];
    pos[1][1] = a->right[1];
    pos[1][2] = a->right[2];
    pos[2][0] = b->left[0];
    pos[2][1] = b->left[1];
    pos[2][2] = b->left[2];
    pos[3][0] = b->right[0];
    pos[3][1] = b->right[1];
    pos[3][2] = b->right[2];
    pos[0][3] = pos[1][3] = pos[2][3] = pos[3][3] = 1.0f;
    PolyVtx_Project(screen, mtx.m, pos, 4, stq, st);
    z = (screen[0][2] + screen[1][2] + screen[2][2] + screen[3][2]) >> 10;
    poly.pos[0][0] = pos[0][0];
    poly.pos[0][1] = pos[0][1];
    poly.pos[0][2] = pos[0][2];
    poly.pos[0][3] = pos[0][3];
    poly.pos[1][0] = pos[1][0];
    poly.pos[1][1] = pos[1][1];
    poly.pos[1][2] = pos[1][2];
    poly.pos[1][3] = pos[1][3];
    poly.pos[2][0] = pos[2][0];
    poly.pos[2][1] = pos[2][1];
    poly.pos[2][2] = pos[2][2];
    poly.pos[2][3] = pos[2][3];
    poly.st[0][0] = st[0][0];
    poly.st[0][1] = st[0][1];
    poly.st[0][2] = st[0][2];
    poly.st[0][3] = st[0][3];
    poly.st[1][0] = st[1][0];
    poly.st[1][1] = st[1][1];
    poly.st[1][2] = st[1][2];
    poly.st[1][3] = st[1][3];
    poly.st[2][0] = st[2][0];
    poly.st[2][1] = st[2][1];
    poly.st[2][2] = st[2][2];
    poly.st[2][3] = st[2][3];
    poly.color[0][0] = color.x;
    poly.color[0][1] = color.y;
    poly.color[0][2] = color.z;
    poly.color[0][3] = color.w;
    poly.color[1][0] = color.x;
    poly.color[1][1] = color.y;
    poly.color[1][2] = color.z;
    poly.color[1][3] = color.w;
    poly.color[2][0] = color.x;
    poly.color[2][1] = color.y;
    poly.color[2][2] = color.z;
    poly.color[2][3] = color.w;
    PolyVtx_DrawTex(&poly, mtx.m, &set->tex.entry[tex], 0, z, clut);
    poly.pos[0][0] = pos[1][0];
    poly.pos[0][1] = pos[1][1];
    poly.pos[0][2] = pos[1][2];
    poly.pos[0][3] = pos[1][3];
    poly.pos[1][0] = pos[2][0];
    poly.pos[1][1] = pos[2][1];
    poly.pos[1][2] = pos[2][2];
    poly.pos[1][3] = pos[2][3];
    poly.pos[2][0] = pos[3][0];
    poly.pos[2][1] = pos[3][1];
    poly.pos[2][2] = pos[3][2];
    poly.pos[2][3] = pos[3][3];
    poly.st[0][0] = st[1][0];
    poly.st[0][1] = st[1][1];
    poly.st[0][2] = st[1][2];
    poly.st[0][3] = st[1][3];
    poly.st[1][0] = st[2][0];
    poly.st[1][1] = st[2][1];
    poly.st[1][2] = st[2][2];
    poly.st[1][3] = st[2][3];
    poly.st[2][0] = st[3][0];
    poly.st[2][1] = st[3][1];
    poly.st[2][2] = st[3][2];
    poly.st[2][3] = st[3][3];
    poly.color[0][0] = color.x;
    poly.color[0][1] = color.y;
    poly.color[0][2] = color.z;
    poly.color[0][3] = color.w;
    poly.color[1][0] = color.x;
    poly.color[1][1] = color.y;
    poly.color[1][2] = color.z;
    poly.color[1][3] = color.w;
    poly.color[2][0] = color.x;
    poly.color[2][1] = color.y;
    poly.color[2][2] = color.z;
    poly.color[2][3] = color.w;
    PolyVtx_DrawTex(&poly, mtx.m, &set->tex.entry[tex], 0, z, clut);
}

void Ribbon_Create(RibbonVec dir, RibbonVec start, RibbonVec target) {
    RibbonParam param;

    memset(&param, 0, sizeof(RibbonParam));
    param.unk0 = 0;
    param.speed = RAND_FLOAT() * 3.5f + 2.5f;
    param.turnMax = RAND_FLOAT() * 2.0f + 1.0f;
    param.width = RAND_FLOAT() * 1.2f;
    param.num = 5;
    param.color = 0;
    Vec4_Copy(param.start, &start.x);
    Vec4_Copy(param.target, &target.x);
    Vec4_Copy(param.dir, &dir.x);
    param.start[3] = 1.0f;
    func_001F3398(gRibbonSet->group, &gRibbonFxClass, &param);
}

void Ribbon_CreateParam(RibbonParam *src) {
    RibbonParam param;

    memset(&param, 0, sizeof(RibbonParam));
    param = *src;
    if (param.num < 3) {
        param.num = 3;
    }
    if (param.speed < 0.0f) {
        param.speed = 0.1f;
    }
    if (param.turnMax < 0.0f) {
        param.turnMax = 0.0f;
    }
    if (param.width < 0.1f) {
        param.width = 0.1f;
    }
    param.start[3] = 1.0f;
    func_001F3398(gRibbonSet->group, &gRibbonFxClass, &param);
}

void Ribbon_SendTex(s32 num) {
    do {
        func_001F3B10(&gRibbonSet->tex, 1, 0);
    } while (0);
}

/* Has no effect: the colour is passed by value. */
void Ribbon_GetColor(RibbonVec color, u32 kind) {
    switch (kind) {
    case 0:
        Vec4_Set(&color.x, 10.0f, 65.0f, 128.0f, 90.0f);
        break;
    case 1:
        Vec4_Set(&color.x, 65.0f, 20.0f, 128.0f, 90.0f);
        break;
    case 2:
        Vec4_Set(&color.x, 128.0f, 80.0f, 10.0f, 90.0f);
        break;
    case 3:
        Vec4_Set(&color.x, 128.0f, 40.0f, 10.0f, 90.0f);
        break;
    case 4:
        Vec4_Set(&color.x, 10.0f, 123.0f, 75.0f, 90.0f);
        break;
    case 5:
        Vec4_Set(&color.x, 55.0f, 86.0f, 128.0f, 90.0f);
        break;
    case 6:
        Vec4_Set(&color.x, 128.0f, 60.0f, 128.0f, 90.0f);
        break;
    default:
        Vec4_Set(&color.x, 0.0f, 0.0f, 0.0f, 0.0f);
        break;
    }
}
