#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* Puffs that fly off behind a fighter from one point: a few bright fast ones, and faint ones that grow. */

#define TASK_NUM 4
#define PART_NUM 8
#define FAST_NUM 5
#define UV_NUM 3

#define FILE_TEX 0x11D

#define PART_ON 1 /* PuffPart.flags */

#define PI 3.1415927f
#define RAND_FLOAT() ((f32)rand() / 2147483600.0f)

typedef struct {
    s32 side;
    VuVec pos; /* 0x10 */
} BackPuffParam; /* 0x20 */

typedef struct {
    VuVec pos;
    VuVec dir; /* 0x10 */
    f32 alpha; /* 0x20 */
    f32 alphaSpeed;
    f32 time; /* 0x28: until it fades */
    f32 angle;
    f32 turn; /* 0x30 */
    f32 size;
    f32 grow; /* 0x38 */
    f32 speed;
    f32 rise; /* 0x40: always 0 */
    s32 uv;
    s32 flags; /* 0x48 */
    s32 delay;
    s32 tex; /* 0x50 */
    s32 layer;
} PuffPart; /* 0x60 */

typedef struct {
    s32 unk0[4];
    BackPuffParam param; /* 0x10 */
    PuffPart part[PART_NUM]; /* 0x30 */
    TexSet *tex; /* 0x330 */
} BackPuff; /* 0x340 */

typedef struct {
    EftGroup *group;
    TexSet tex; /* 0x8 */
} BackPuffSet; /* 0x210 */

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
/* A picture that faces the camera. */
void func_001F0418(s32 r, s32 g, s32 b, s32 a, f32 x, f32 y, f32 z, s32 width, s32 height, f32 u0, f32 v0, f32 u1,
                   f32 v1, s32 arg13, u32 scale, s32 arg15, f32 angle, s32 layer, TexEntry *tex);
void func_002088F0(s32 side, f32 *angles);

void BackPuff_Update(EftTask *task);
void BackPuff_Init(EftTask *task, void *param);
void BackPuff_Term(EftTask *task);
void BackPuff_TaskUpdate(EftTask *task);
void BackPuff_TaskInit(EftTask *task, void *param);
void BackPuff_TaskTerm(EftTask *task);
void BackPuff_TaskReset(EftTask *task);
void BackPuff_TaskDraw(EftTask *task);
void BackPuff_AddFast(BackPuff *puff, f32 *pos, f32 *dir);
void BackPuff_AddSlow(BackPuff *puff, f32 *pos, f32 *dir);
void BackPuff_MoveParts(BackPuff *puff);
void BackPuff_DrawParts(BackPuff *puff);
s32 BackPuff_IsAlive(BackPuff *puff);

EftClass gBackPuffClass = { BackPuff_Update, BackPuff_Init, BackPuff_Term };
EftClass gBackPuffTaskClass = {
    BackPuff_TaskUpdate, BackPuff_TaskInit, BackPuff_TaskTerm, NULL, BackPuff_TaskReset, BackPuff_TaskDraw,
};

BackPuffSet *gBackPuff = NULL;

void BackPuff_Start(s32 side, f32 *pos) {
    BackPuffParam param;

    param.side = side;
    sceVu0CopyVector(param.pos, pos);
    func_001F3398(gBackPuff->group, &gBackPuffTaskClass, &param);
}

void BackPuff_Init(EftTask *task, void *param) {
    gBackPuff = EftHeap_Alloc(EftHeap_GetCur(), sizeof(BackPuffSet));
    memset(gBackPuff, 0, sizeof(BackPuffSet));
    func_001F3DC8(&gBackPuff->tex, BtlScene_GetCommonEntry(FILE_TEX));
    gBackPuff->group = func_001F3048(task, TASK_NUM, sizeof(BackPuff));
}

void BackPuff_Term(EftTask *task) {
    if (gBackPuff != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gBackPuff);
        gBackPuff = NULL;
    }
}

void BackPuff_Update(EftTask *task) {
    if (task->group->first != NULL) {
        func_001F3B10(&gBackPuff->tex, 1, 0);
    }
}

void BackPuff_TaskInit(EftTask *task, void *param) {
    TexSet *tex = &gBackPuff->tex;
    BackPuff *puff = task->work;

    memset(puff, 0, sizeof(BackPuff));
    puff->param = *(BackPuffParam *)param;
    puff->tex = tex;
    {
        VuVec angles;
        VuVec dir = { 0.0f, 0.0f, 1.0f, 1.0f };

        func_002088F0(puff->param.side, angles);
        dir[0] = -sinf(angles[1]);
        dir[1] = 0.0f;
        dir[2] = -cosf(angles[1]);
        BackPuff_AddFast(puff, puff->param.pos, dir);
        BackPuff_AddSlow(puff, puff->param.pos, dir);
    }
}

void BackPuff_TaskTerm(EftTask *task) {
}

void BackPuff_TaskUpdate(EftTask *task) {
    BackPuff *puff = task->work;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    BackPuff_MoveParts(puff);
    if (!BackPuff_IsAlive(puff)) {
        func_001F3638(task);
    }
}

void BackPuff_TaskReset(EftTask *task) {
    func_001F3638(task);
}

void BackPuff_TaskDraw(EftTask *task) {
    BackPuff_DrawParts(task->work);
}

void BackPuff_AddFast(BackPuff *puff, f32 *pos, f32 *dir) {
    PuffPart *part = puff->part;
    s32 i;

    for (i = 0; i < FAST_NUM; i++, part++) {
        if (!(part->flags & PART_ON)) {
            sceVu0CopyVector(part->pos, pos);
            part->dir[0] = dir[0] + (RAND_FLOAT() * 0.5f - 0.25f);
            part->dir[1] = dir[1] + (RAND_FLOAT() * 1.2f - 0.6f);
            part->dir[2] = dir[2] + (RAND_FLOAT() * 0.5f - 0.25f);
            sceVu0Normalize(part->dir, part->dir);
            part->alpha = 1.0f;
            part->alphaSpeed = 0.07f;
            part->time = 0.2f * 30.0f;
            part->flags = PART_ON;
            part->uv = rand() % UV_NUM;
            part->angle = RAND_FLOAT() * PI * 2.0f - PI;
            part->turn = RAND_FLOAT() * 0.08f - 0.04f;
            part->size = RAND_FLOAT() + 1.0f;
            part->grow = 0.0f;
            part->speed = RAND_FLOAT() + 0.5f;
            part->rise = 0.0f;
            part->tex = 1;
            part->layer = 1;
            part->delay = i < FAST_NUM ? 0 : 7;
        }
    }
}

void BackPuff_AddSlow(BackPuff *puff, f32 *pos, f32 *dir) {
    PuffPart *part = puff->part;
    s32 count = 0;
    s32 i;

    for (i = 0; i < PART_NUM; i++, part++) {
        if (!(part->flags & PART_ON)) {
            sceVu0CopyVector(part->pos, pos);
            count++;
            part->dir[0] = dir[0] + (RAND_FLOAT() * 0.4f - 0.2f);
            part->dir[1] = dir[1] + (RAND_FLOAT() - 0.5f);
            part->dir[2] = dir[2] + (RAND_FLOAT() * 0.4f - 0.2f);
            sceVu0Normalize(part->dir, part->dir);
            part->alpha = 0.4f;
            part->alphaSpeed = 0.05f;
            part->time = 15.0f;
            part->flags = PART_ON;
            part->uv = 0;
            part->angle = RAND_FLOAT() * PI * 2.0f - PI;
            part->turn = RAND_FLOAT() * 0.04f - 0.02f;
            part->size = RAND_FLOAT() + 1.0f;
            part->grow = 0.05f;
            part->speed = RAND_FLOAT() * 0.5f + 0.7f;
            part->rise = 0.0f;
            part->delay = 0;
            part->tex = 0;
            part->layer = 0;
            if (count > PART_NUM) {
                break;
            }
        }
    }
}

void BackPuff_MoveParts(BackPuff *puff) {
    s32 i;

    for (i = 0; i < PART_NUM; i++) {
        PuffPart *part = &puff->part[i];

        if (part->flags & PART_ON) {
            part->delay--;
            if (part->delay <= 0) {
                part->delay = 0;
                part->pos[0] += part->dir[0] * part->speed;
                part->pos[1] += part->dir[1] * part->speed;
                part->pos[2] += part->dir[2] * part->speed;
                part->pos[1] += part->rise;
                part->speed *= 0.9f;
                part->angle += part->turn;
                part->angle = Mathf_WrapAngle(part->angle);
                part->size += part->grow;
                part->time -= 1.0f;
                if (part->time < 0.0f) {
                    part->time = 0.0f;
                    part->alpha -= part->alphaSpeed;
                }
                if (part->alpha < 0.0f) {
                    part->flags &= ~PART_ON;
                }
            }
        }
    }
}

void BackPuff_DrawParts(BackPuff *puff) {
    PuffPart *part = puff->part;
    f32 uv[UV_NUM][4] = { { 0.0f, 0.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } };
    s32 i;

    for (i = PART_NUM - 1; i >= 0; i--, part++) {
        if ((part->flags & PART_ON) && part->delay <= 0) {
            func_001F0418(0x80, 0x80, 0x80, (u8)(u32)(part->alpha * 128.0f), part->pos[0], part->pos[1], part->pos[2],
                          0x20, 0x20, uv[part->uv][0], uv[part->uv][1], uv[part->uv][2], uv[part->uv][3], 0,
                          part->size * 4096.0f, 0, part->angle, part->layer, &puff->tex->entry[part->tex]);
        }
    }
}

s32 BackPuff_IsAlive(BackPuff *puff) {
    s32 i;

    for (i = 0; i < PART_NUM; i++) {
        if (puff->part[i].flags & PART_ON) {
            return 1;
        }
    }
    return 0;
}
