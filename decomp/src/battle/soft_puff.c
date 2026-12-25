#include "common.h"
#include "battle/soft_puff.h"
#include "battle/battle_work.h"
#include "gfx/poly.h"
#include "gfx/screen_tex.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Puffs drawn into the small copy of the picture that is laid over the view afterwards, so that they come out soft.
 * One place sends out up to ten of them, in one of three ways. Nothing in the program starts them (guess: left over).
 */

#define PUFF_NUM 10
#define EMITTER_MAX 4
#define CIRCLE_NUM 32
#define PUFF_IS_USED 0x1
#define POS_MAX 0xFFEF

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)
#define GRAVITY (9.8f / 30.0f)

typedef struct SoftPuff {
    VuVec pos;
    VuVec dir;    /* 0x10 */
    VuVec vel;    /* 0x20 */
    s32 color[4]; /* 0x30 */
    f32 size;     /* 0x40 */
    f32 speed;
    f32 angle;
    f32 dist;
    f32 time; /* 0x50 */
    f32 height;
    s32 kind;
    s32 flags;
} SoftPuff; /* 0x60 */

typedef struct {
    EftGroup *group;
    SoftPuff puff[PUFF_NUM];
} SoftPuffWork; /* 0x3D0 */

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} __attribute__((aligned(16))) PuffVec;

typedef struct {
    f32 s;
    f32 t;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} PuffVtx; /* 0x10 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    PuffVtx vtx[4]; /* 0x38 */
    u64 pad;
} PacketPuff; /* 0x80 */

extern PacketLink *gPacketList;
extern PuffVec gSoftPuffCircle[CIRCLE_NUM];

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void func_003129D8(VuMtx out, VuMtx in, f32 *angle); /* sceVu0RotMatrix (guess) */
void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

void SoftPuffSet_Update(EftTask *task);
void SoftPuffSet_Init(EftTask *task, void *param);
void SoftPuffSet_Term(EftTask *task);
void SoftPuff_TaskReset(EftTask *task);
void SoftPuff_TaskDraw(EftTask *task);
void SoftPuffFly_Update(EftTask *task);
void SoftPuffFly_Init(EftTask *task, void *param);
void SoftPuffFly_Term(EftTask *task);
void SoftPuffGather_Update(EftTask *task);
void SoftPuffGather_Init(EftTask *task, void *param);
void SoftPuffGather_Term(EftTask *task);
void SoftPuffTurn_Update(EftTask *task);
void SoftPuffTurn_Init(EftTask *task, void *param);
void SoftPuffTurn_Term(EftTask *task);
void SoftPuff_Clear(SoftPuffParam *work);
SoftPuff *SoftPuff_Alloc(SoftPuffParam *work);
s32 SoftPuff_GetNum(SoftPuffParam *work);
SoftPuff *SoftPuff_Add(SoftPuffParam *work, f32 dist);
void SoftPuff_Draw(SoftPuffParam *work);
void SoftPuff_Age(SoftPuffParam *work, SoftPuff *puff);
s32 SoftPuff_IsOff(s32 x, s32 y, s32 z);
void SoftPuff_DrawSprite(s32 *color, f32 *pos, u32 width, u32 height, f32 u0, f32 v0, f32 u1, f32 v1, f32 angle,
                         u32 scale, TexEntry *tex);

EftClass gSoftPuffSetClass = { SoftPuffSet_Update, SoftPuffSet_Init, SoftPuffSet_Term, NULL, NULL, NULL };
EftClass gSoftPuffFlyClass = {
    SoftPuffFly_Update, SoftPuffFly_Init, SoftPuffFly_Term, NULL, SoftPuff_TaskReset, SoftPuff_TaskDraw,
};
EftClass gSoftPuffGatherClass = {
    SoftPuffGather_Update, SoftPuffGather_Init, SoftPuffGather_Term, NULL, SoftPuff_TaskReset, SoftPuff_TaskDraw,
};
EftClass gSoftPuffTurnClass = {
    SoftPuffTurn_Update, SoftPuffTurn_Init, SoftPuffTurn_Term, NULL, SoftPuff_TaskReset, SoftPuff_TaskDraw,
};

SoftPuffWork *gSoftPuff = NULL;

void SoftPuff_Start(SoftPuffParam *param) {
    SoftPuffParam p = *param;

    p.puff = gSoftPuff->puff;
    p.num = 0;
    switch (p.kind) {
    case SOFT_PUFF_FLY:
        p.task = func_001F3398(gSoftPuff->group, &gSoftPuffFlyClass, &p);
        break;
    case SOFT_PUFF_GATHER:
        p.task = func_001F3398(gSoftPuff->group, &gSoftPuffGatherClass, &p);
        break;
    case SOFT_PUFF_TURN:
        p.task = func_001F3398(gSoftPuff->group, &gSoftPuffTurnClass, &p);
        break;
    }
    param->task = p.task;
}

static __inline__ u8 SoftPuff_IsFreed(EftTask *task) {
    return task->flags & 1;
}

/* No new puffs; those in sight fade. */
void SoftPuff_Stop(SoftPuffParam *param) {
    EftTask *task = param->task;

    if (!SoftPuff_IsFreed(task)) {
        SoftPuffParam *work = task->work;

        work->flags |= SOFT_PUFF_STOPPED;
    }
}

void SoftPuff_Free(SoftPuffParam *param) {
    func_001F3638(param->task);
    param->task = NULL;
}

s32 SoftPuff_IsActive(SoftPuffParam *param) {
    return param->num > 0;
}

void SoftPuffSet_Init(EftTask *task, void *param) {
    gSoftPuff = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SoftPuffWork));
    memset(gSoftPuff, 0, sizeof(SoftPuffWork));
    gSoftPuff->group = func_001F3048(task, EMITTER_MAX, sizeof(SoftPuffParam));
}

void SoftPuffSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSoftPuff);
    gSoftPuff = NULL;
}

void SoftPuffSet_Update(EftTask *task) {
}

void SoftPuff_TaskReset(EftTask *task) {
    func_001F3638(task);
}

void SoftPuff_TaskDraw(EftTask *task) {
    SoftPuff_Draw(task->work);
}

void SoftPuffFly_Init(EftTask *task, void *param) {
    SoftPuffParam *work = task->work;

    *work = *(SoftPuffParam *)param;
}

void SoftPuffFly_Term(EftTask *task) {
    SoftPuff_Clear(task->work);
}

void SoftPuffFly_Update(EftTask *task) {
    VuVec accel;
    SoftPuffParam *work = task->work;
    SoftPuff *puff = work->puff;
    f32 drag = work->drag;
    s32 num;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    work->age += 1.0f;
    num = SoftPuff_GetNum(work);
    for (i = 0; i < num; i++) {
        SoftPuff_Add(work, 1.0f);
    }
    for (i = 0; i < PUFF_NUM; i++, puff++) {
        if (puff->flags & PUFF_IS_USED) {
            sceVu0ScaleVector(puff->vel, puff->vel, drag);
            sceVu0ScaleVector(accel, work->accel, GRAVITY);
            sceVu0AddVector(puff->vel, puff->vel, accel);
            sceVu0AddVector(puff->pos, puff->pos, puff->vel);
            SoftPuff_Age(work, puff);
        }
    }
}

void SoftPuffGather_Init(EftTask *task, void *param) {
    SoftPuffParam *work = task->work;

    *work = *(SoftPuffParam *)param;
}

void SoftPuffGather_Term(EftTask *task) {
    SoftPuff_Clear(task->work);
}

void SoftPuffGather_Update(EftTask *task) {
    VuVec accel;
    VuVec dir;
    SoftPuffParam *work = task->work;
    SoftPuff *puff;
    f32 drag = work->drag;
    s32 num;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    work->age += 1.0f;
    num = SoftPuff_GetNum(work);
    for (i = 0; i < num; i++) {
        puff = SoftPuff_Add(work, 1.0f);
        if (puff != NULL) {
            sceVu0SubVector(dir, work->pos, puff->pos);
            sceVu0Normalize(dir, dir);
            sceVu0CopyVector(puff->dir, dir);
            sceVu0ScaleVector(puff->vel, puff->dir, puff->speed);
        }
    }
    puff = work->puff;
    for (i = 0; i < PUFF_NUM; i++, puff++) {
        if (puff->flags & PUFF_IS_USED) {
            sceVu0ScaleVector(puff->vel, puff->vel, drag);
            sceVu0ScaleVector(accel, work->accel, GRAVITY);
            sceVu0AddVector(puff->vel, puff->vel, accel);
            sceVu0AddVector(puff->pos, puff->pos, puff->vel);
            SoftPuff_Age(work, puff);
        }
    }
}

void SoftPuffTurn_Init(EftTask *task, void *param) {
    SoftPuffParam *work = task->work;

    *work = *(SoftPuffParam *)param;
}

void SoftPuffTurn_Term(EftTask *task) {
    SoftPuff_Clear(task->work);
}

void SoftPuffTurn_Update(EftTask *task) {
    VuVec accel;
    VuVec ofs;
    SoftPuffParam *work = task->work;
    SoftPuff *puff;
    f32 drag = work->drag;
    s32 num;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    for (i = 0; i < CIRCLE_NUM; i++) {
        f32 angle = i * (PI / 8.0f);

        gSoftPuffCircle[i].x = sinf(angle) * 10.0f;
        gSoftPuffCircle[i].y = -15.0f - i;
        gSoftPuffCircle[i].z = cosf(angle) * 10.0f;
        gSoftPuffCircle[i].w = 1.0f;
    }
    work->age += 1.0f;
    num = SoftPuff_GetNum(work);
    for (i = 0; i < num; i++) {
        SoftPuff_Add(work, RAND_FLOAT() * 6.0f + 4.0f);
    }
    puff = work->puff;
    for (i = 0; i < PUFF_NUM; i++, puff++) {
        if (puff->flags & PUFF_IS_USED) {
            sceVu0ScaleVector(puff->vel, puff->vel, drag);
            sceVu0ScaleVector(accel, work->accel, GRAVITY);
            sceVu0AddVector(puff->vel, puff->vel, accel);
            ofs[0] = sinf(puff->angle) * puff->dist;
            ofs[1] = puff->height;
            ofs[2] = cosf(puff->angle) * puff->dist;
            ofs[3] = 1.0f;
            puff->angle += puff->speed;
            if (puff->angle > TWO_PI) {
                puff->angle -= TWO_PI;
            }
            sceVu0AddVector(puff->pos, work->pos, ofs);
            puff->height -= 0.2f;
            puff->dist += 0.03f;
            SoftPuff_Age(work, puff);
        }
    }
}

void SoftPuff_Clear(SoftPuffParam *work) {
    SoftPuff *puff = work->puff;
    s32 i;

    for (i = 0; i < PUFF_NUM; i++, puff++) {
        if (puff->kind == work->kind) {
            memset(puff, 0, sizeof(SoftPuff));
        }
    }
    work->num = 0;
}

SoftPuff *SoftPuff_Alloc(SoftPuffParam *work) {
    SoftPuff *puff = work->puff;
    s32 i;

    for (i = 0; i < PUFF_NUM; i++, puff++) {
        if (!(puff->flags & PUFF_IS_USED)) {
            memset(puff, 0, sizeof(SoftPuff));
            return puff;
        }
    }
    return NULL;
}

/* How many are to be sent out in this picture. */
s32 SoftPuff_GetNum(SoftPuffParam *work) {
    s32 num = 0;

    if (work->flags & SOFT_PUFF_STOPPED) {
        return 0;
    }
    if (work->rate < 1.0f) {
        work->rateSum += work->rate;
        if (work->rateSum >= 1.0f) {
            work->rateSum = 0.0f;
            num = 1;
        }
    } else {
        num = work->rate;
    }
    return num;
}

SoftPuff *SoftPuff_Add(SoftPuffParam *work, f32 dist) {
    VuVec dir;
    VuVec ofs;
    PuffVec angle;
    f32 range;
    SoftPuff *puff = SoftPuff_Alloc(work);

    memset(dir, 0, sizeof(dir));
    dir[3] = 1.0f;
    memset(ofs, 0, sizeof(ofs));
    ofs[3] = 1.0f;
    angle = (PuffVec){ RAND_FLOAT() * TWO_PI - PI, RAND_FLOAT() * TWO_PI - PI, RAND_FLOAT() * TWO_PI - PI, 1.0f };
    if (puff == NULL) {
        return NULL;
    }
    {
        VuMtx mtx;

        puff->speed = work->speed + work->speedRange * RAND_FLOAT();
        puff->time = work->time;
        puff->dist = dist;
        puff->size = work->size;
        puff->flags = PUFF_IS_USED;
        puff->kind = work->kind;
        puff->color[3] = puff->color[2] = puff->color[1] = puff->color[0] = 0x80;
        dir[0] = work->spread * (RAND_FLOAT() * 2.0f - 1.0f);
        dir[1] = work->spread * (RAND_FLOAT() * 2.0f - 1.0f);
        dir[2] = work->spread * (RAND_FLOAT() * 2.0f - 1.0f);
        dir[3] = 1.0f;
        sceVu0AddVector(puff->dir, work->dir, dir);
        sceVu0Normalize(puff->dir, puff->dir);
        sceVu0ScaleVector(puff->vel, puff->dir, puff->speed);
        range = work->distMax - work->distMin;
        ofs[0] = work->distMin + range * RAND_FLOAT();
        ofs[1] = work->distMin + range * RAND_FLOAT();
        ofs[2] = work->distMin + range * RAND_FLOAT();
        ofs[3] = 1.0f;
        sceVu0UnitMatrix(mtx);
        func_003129D8(mtx, mtx, &angle.x);
        sceVu0ApplyMatrix(ofs, mtx, ofs);
        sceVu0AddVector(puff->pos, work->pos, ofs);
        work->num++;
    }
    return puff;
}

void SoftPuff_Draw(SoftPuffParam *work) {
    TexEntry *tex = &work->tex[work->texIdx];
    SoftPuff *puff = work->puff;
    s32 i;

    ScreenTex_Shrink();
    ScreenTex_AddTest();
    ScreenTex_AddAlpha(0x48);
    for (i = 0; i < PUFF_NUM; i++, puff++) {
        if (puff->flags & PUFF_IS_USED) {
            SoftPuff_DrawSprite(puff->color, puff->pos, 16, 16, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f,
                                puff->size * 4096.0f, tex);
        }
    }
    ScreenTex_DrawBack();
}

void SoftPuff_Age(SoftPuffParam *work, SoftPuff *puff) {
    puff->time -= 1.0f;
    if (work->flags & SOFT_PUFF_STOPPED) {
        puff->time = 0.0f;
    }
    if (puff->time <= 0.0f) {
        puff->time = 0.0f;
        puff->color[3] -= 0x10;
        if (puff->color[3] <= 0) {
            puff->color[3] = 0;
            puff->flags &= ~PUFF_IS_USED;
            work->num--;
        }
    }
}

s32 SoftPuff_IsOff(s32 x, s32 y, s32 z) {
    if (z <= 0) {
        return 1;
    }
    if (x > POS_MAX) {
        return 1;
    }
    if (x <= 0) {
        return 1;
    }
    if (y > POS_MAX) {
        return 1;
    }
    if (y <= 0) {
        return 1;
    }
    return 0;
}

static __inline__ void PacketList_Add(void *packet) {
    PacketLink *list = gPacketList;

    list->next->next = packet;
    list->next = packet;
}

void SoftPuff_DrawSprite(s32 *color, f32 *pos, u32 width, u32 height, f32 u0, f32 v0, f32 u1, f32 v1, f32 angle,
                         u32 scale, TexEntry *tex) {
    IVec4 at;
    IVec4 cornerA;
    IVec4 cornerB;
    VuVec a;
    VuVec b;
    VuMtx mtx;
    f32 viewScale = ScreenTex_GetWork()->scale;
    VuVec aspect = { 1.0f, 1.16666667f, 1.0f, 1.0f };
    PacketPuff *packet;
    u8 *cur;
    u32 rate;
    s32 x;
    s32 y;
    s32 z;
    s32 ax;
    s32 ay;
    s32 bx;
    s32 by;

    pos[3] = 1.0f;
    func_00312F18(at, ScreenTex_GetWork()->mtx, pos, 1);
    rate = scale * viewScale / at[3];
    width = width * rate >> 12;
    height = height * rate >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    if (angle > PI) {
        angle -= TWO_PI;
    } else if (angle < -PI) {
        angle += TWO_PI;
    }
    cornerA[0] = width;
    cornerA[1] = height;
    cornerA[2] = 0;
    cornerA[3] = 1;
    cornerB[0] = -width;
    cornerB[1] = height;
    cornerB[2] = 0;
    cornerB[3] = 1;
    func_00312730(a, cornerA);
    func_00312730(b, cornerB);
    sceVu0UnitMatrix(mtx);
    sceVu0RotMatrixZ(mtx, mtx, angle);
    sceVu0ApplyMatrix(a, mtx, a);
    sceVu0ApplyMatrix(b, mtx, b);
    func_00312668(a, a, aspect);
    func_00312668(b, b, aspect);
    func_00312710(cornerA, a);
    func_00312710(cornerB, b);
    x = at[0];
    ax = cornerA[0];
    y = at[1];
    ay = cornerA[1];
    z = at[2];
    if (SoftPuff_IsOff(x - ax, y - ay, z)) {
        return;
    }
    bx = cornerB[0];
    by = cornerB[1];
    if (SoftPuff_IsOff(x + bx, y + by, z)) {
        return;
    }
    if (SoftPuff_IsOff(x - bx, y - by, z)) {
        return;
    }
    if (SoftPuff_IsOff(x + ax, y + ay, z)) {
        return;
    }
    cur = gPacketCur;
    packet = (PacketPuff *)cur;
    cur += sizeof(PacketPuff);
    gPacketCur = cur;
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = 0xF42424242160;
    packet->tex0 = tex->tex0;
    packet->r = color[0];
    packet->g = color[1];
    packet->b = color[2];
    packet->a = color[3];
    packet->q = 1.0f;
    packet->vtx[0].s = u0;
    packet->vtx[0].t = v0;
    packet->vtx[1].s = u1;
    packet->vtx[1].t = v0;
    packet->vtx[2].s = u0;
    packet->vtx[2].t = v1;
    packet->vtx[3].s = u1;
    packet->vtx[3].t = v1;
    packet->vtx[0].x = at[0] - cornerA[0];
    packet->vtx[0].y = at[1] - cornerA[1];
    packet->vtx[0].z = at[2];
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = at[0] + cornerB[0];
    packet->vtx[1].y = at[1] + cornerB[1];
    packet->vtx[1].z = at[2];
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = at[0] - cornerB[0];
    packet->vtx[2].y = at[1] - cornerB[1];
    packet->vtx[2].z = at[2];
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = at[0] + cornerA[0];
    packet->vtx[3].y = at[1] + cornerA[1];
    packet->vtx[3].z = at[2];
    packet->vtx[3].f = 0xFF;
    PacketList_Add(packet);
}
