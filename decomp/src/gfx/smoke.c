#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/smoke.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Smoke that rises from places of a stage.
 */

#define PUFF_NUM 40
#define PUFF_FADE 50 /* over the last pictures it gets thinner */

#define TEX0_TW 26
#define TEX0_TH 30

typedef struct {
    VuVec pos;
    VuVec speed;
    u16 life; /* 0x20: 0: unused */
} Puff; /* 0x30 */

typedef struct {
    TexSet *tex;
    u8 unk4[0xC];
    SmokeParam param; /* 0x10 */
    s32 flags; /* 0x60: bit 0: no new puffs, ends with the last one */
    u8 unk64[0xC];
    Puff puff[PUFF_NUM]; /* 0x70 */
} Smoke; /* 0x7F0 */

typedef struct {
    EftGroup *group;
    s32 unk4;
    TexSet tex;
} SmokeSet; /* 0x210 */

/* A place with smoke in a stage's file. */
typedef struct {
    f32 pos[3];
    f32 damping;
    f32 size; /* 0x10 */
    f32 speed;
    u16 life;
    u16 interval;
    u8 colorA[4]; /* 0x1C */
    u8 colorB[4]; /* 0x20 */
    u8 unk24[0xC];
} StageSmoke; /* 0x30 */

typedef struct {
    u8 unk0;
    u8 num;
} StageSmokeHead;

typedef struct {
    u8 unk0[0x100];
    VuMtx mtx;
} SmokeCamera;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
StageSmokeHead *func_002768D8(s32 kind);
StageSmoke *func_002769F0(void);
void func_00276828(f32 *dir); /* the direction of the light */
void Prim_DrawSceneRect(f32 x, f32 y, f32 z, s32 r, s32 g, s32 b, s32 a, u32 width, u32 height, s32 u, s32 v, s32 texWidth,
                   s32 texHeight, s32 arg13, s32 arg14, TexEntry *tex);

extern SmokeCamera *D_00387A34;

void SmokeSet_Init(EftTask *task, void *param);
void SmokeSet_Term(EftTask *task);
void SmokeSet_LoadTexture(EftTask *task);
void Smoke_TaskInit(EftTask *task, void *param);
void Smoke_TaskTerm(EftTask *task);
void Smoke_TaskStub(EftTask *task);
void Smoke_TaskUpdate(EftTask *task);
void Smoke_TaskDraw(EftTask *task);


EftClass gSmokeSetClass = { SmokeSet_LoadTexture, SmokeSet_Init, SmokeSet_Term };
EftClass gSmokeClass = { Smoke_TaskUpdate, Smoke_TaskInit, Smoke_TaskTerm, NULL, Smoke_TaskStub, Smoke_TaskDraw };
SmokeSet *gSmoke = NULL;

EftTask *Smoke_Create(SmokeParam *param) {
    return func_001F3398(gSmoke->group, &gSmokeClass, param);
}

void Smoke_Stop(EftTask *task) {
    Smoke *smoke;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Smoke_TaskUpdate) {
        return;
    }
    if ((u8)(task->flags & 1)) {
        return;
    }
    smoke = task->work;
    smoke->flags |= 1;
}

f32 *Smoke_GetPos(EftTask *task) {
    if (task == NULL) {
        return NULL;
    }
    if (task->cls->update != Smoke_TaskUpdate) {
        return NULL;
    }
    if ((u8)(task->flags & 1)) {
        return NULL;
    }
    return ((Smoke *)task->work)->param.pos.f;
}

void Smoke_SetPos(EftTask *task, f32 *pos) {
    Smoke *smoke;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Smoke_TaskUpdate) {
        return;
    }
    if ((u8)(task->flags & 1)) {
        return;
    }
    smoke = task->work;
    Vec4_Copy(smoke->param.pos.f, pos);
}

void SmokeSet_Init(EftTask *task, void *param_) {
    u32 *file = gBattle->unk4;
    StageSmokeHead *head;
    StageSmoke *stage;
    StageSmoke *src;
    SmokeParam param;
    s32 i;

    gSmoke = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SmokeSet));
    memset(gSmoke, 0, sizeof(SmokeSet));
    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)((u8 *)gBattle->unk4 + 0x40);
    }
    func_001F3DC8(&gSmoke->tex, file + (file[0x12] >> 2));
    gSmoke->group = func_001F3048(task, 17, sizeof(Smoke));
    head = func_002768D8(11);
    if (head == NULL) {
        return;
    }
    stage = func_002769F0();
    for (i = 0; i < head->num; i++) {
        src = &stage[i];
        memset(&param, 0, sizeof(param));
        param.pos.f[0] = src->pos[0];
        param.pos.f[1] = src->pos[1];
        param.pos.f[2] = src->pos[2];
        param.pos.f[3] = 1.0f;
        param.colorA.f[0] = src->colorA[0];
        param.colorA.f[1] = src->colorA[1];
        param.colorA.f[2] = src->colorA[2];
        param.colorA.f[3] = src->colorA[3];
        param.colorB.f[0] = src->colorB[0];
        param.colorB.f[1] = src->colorB[1];
        param.colorB.f[2] = src->colorB[2];
        param.colorB.f[3] = src->colorB[3];
        param.alpha = src->colorA[3];
        param.size = src->size;
        param.damping = src->damping;
        param.life = src->life;
        param.lifeRange = 30;
        param.interval = src->interval;
        param.speed = src->speed;
        Smoke_Create(&param);
    }
}

void SmokeSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSmoke);
    gSmoke = NULL;
}

void SmokeSet_LoadTexture(EftTask *task) {
    if (gSmoke->group->first != NULL) {
        gSmoke->tex.entry[2].tex0 = func_001F3830(&gSmoke->tex.entry[2], 1, 0);
    }
}

void Smoke_TaskInit(EftTask *task, void *param) {
    Smoke *smoke = task->work;
    s32 num;
    s32 i;

    memset(smoke, 0, sizeof(Smoke));
    smoke->param = *(SmokeParam *)param;
    smoke->tex = &gSmoke->tex;
    num = rand() % 30 + 60;
    for (i = 0; i < num; i++) {
        Smoke_TaskUpdate(task);
    }
}

void Smoke_TaskTerm(EftTask *task) {
}

void Smoke_TaskStub(EftTask *task) {
}

void Smoke_TaskUpdate(EftTask *task) {
    Smoke *smoke = task->work;
    Puff *first;
    Puff *puff;
    s32 i;
    s32 num;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    if (!(smoke->flags & 1) && rand() % smoke->param.interval == 0) {
        puff = smoke->puff;
        for (i = 0; i < PUFF_NUM; i++, puff++) {
            if (puff->life == 0) {
                f32 x;

                Vec4_Copy(puff->pos, smoke->param.pos.f);
                x = Rand_FloatRange(-50.0f, 50.0f);
                Vec4_Set(puff->speed, x, -100.0f, Rand_FloatRange(-50.0f, 50.0f), 1.0f);
                Vec3_Normalize(puff->speed, puff->speed);
                Vec4_Scale(puff->speed, puff->speed, smoke->param.speed);
                puff->life = smoke->param.life + rand() % smoke->param.lifeRange;
                break;
            }
        }
    }
    first = smoke->puff;
    if (smoke->flags & 1) {
        puff = first;
        num = 0;
        for (i = 0; i < PUFF_NUM; i++, puff++) {
            if (puff->life != 0) {
                num++;
            }
        }
        if (num == 0) {
            func_001F3638(task);
            return;
        }
    }
    puff = first;
    for (i = 0; i < PUFF_NUM; i++, puff++) {
        if (puff->life != 0) {
            Vec3_Add(puff->pos, puff->pos, puff->speed);
            puff->speed[0] *= smoke->param.damping;
            puff->speed[2] *= smoke->param.damping;
            puff->life--;
        }
    }
}

/* Width or height of a picture, from the register that describes it. */
static __inline__ s32 Tex_GetSize(u64 tex0, s32 shift) {
    return 1 << ((tex0 >> shift) & 0xF);
}

void Smoke_TaskDraw(EftTask *task) {
    VuVec middle;
    VuVec lightDir;
    VuVec color;
    VuVec colorB;
    VuVec colorA;
    VuVec diff;
    Smoke *smoke = task->work;
    TexEntry *tex = &smoke->tex->entry[2];
    Puff *puff;
    f32 brightness;
    f32 alpha;
    s32 texWidth;
    s32 fade;
    s32 texHeight;
    s32 i;

    if (!StageEft_IsVisible()) {
        return;
    }
    puff = smoke->puff;
    brightness = Stage_GetBrightness();
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(D_00387A34->mtx);
    func_00276828(lightDir);
    Vec3_Normalize(lightDir, lightDir);
    Vec4_Set(middle, smoke->param.pos.f[0], smoke->param.pos.f[1] - 50.0f, smoke->param.pos.f[2], 1.0f);
    Vec4_Set(colorA, smoke->param.colorA.f[0], smoke->param.colorA.f[1], smoke->param.colorA.f[2], 0.0f);
    Vec4_Set(colorB, smoke->param.colorB.f[0], smoke->param.colorB.f[1], smoke->param.colorB.f[2], 0.0f);
    fade = PUFF_FADE;
    texWidth = Tex_GetSize(tex->tex0, TEX0_TW);
    texHeight = Tex_GetSize(tex->tex0, TEX0_TH);
    for (i = 0; i < PUFF_NUM; i++, puff++) {
        s32 life;

        if (puff->life == 0) {
            continue;
        }
        life = puff->life;
        alpha = smoke->param.alpha;
        if (life < fade) {
            alpha = alpha * life / fade;
        }
        Vec3_Sub(diff, puff->pos, middle);
        diff[1] *= 0.8f;
        Vec3_Normalize(diff, diff);
        Vec3_Scale(color, colorB, Vec3_Dot(diff, lightDir));
        if (color[0] < 0.0f) {
            color[0] = 0.0f;
        }
        if (color[1] < 0.0f) {
            color[1] = 0.0f;
        }
        if (color[2] < 0.0f) {
            color[2] = 0.0f;
        }
        Vec3_Add(color, color, colorA);
        if (color[0] > 255.0f) {
            color[0] = 255.0f;
        }
        if (color[1] > 255.0f) {
            color[1] = 255.0f;
        }
        if (color[2] > 255.0f) {
            color[2] = 255.0f;
        }
        Prim_DrawSceneRect(puff->pos[0], puff->pos[1], puff->pos[2], color[0] * brightness, color[1] * brightness,
                      color[2] * brightness, alpha, smoke->param.size * 128.0f, smoke->param.size * 128.0f, 0, 0, texWidth,
                      texHeight, 0, 0, tex);
    }
    Vu0Cur_Pop();
}
