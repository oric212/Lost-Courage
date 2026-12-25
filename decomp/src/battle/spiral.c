#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Spirals: like the jets of jet.c, but the parts also circle around the axis (used by the shots, ShotFx_Update9).
 */

#define SPIRAL_TASK_NUM 3
#define SPIRAL_PART_MAX 80
#define SPIRAL_TEX_MAX 8

/* Bits of a part. */
#define PART_BEFORE_MID 0x1
#define PART_AFTER_MID 0x8
#define PART_ENDS 0x10

/* Bits of a spiral. */
#define SPIRAL_READY 0x2
#define SPIRAL_STOPS 0x4
#define SPIRAL_CLEAR 0x20
#define SPIRAL_ONE_VIEW 0x200
#define SPIRAL_OWN_TEX 0x400 /* picture and palette chosen by Spiral_UseTex */

typedef struct {
    TexEntry entry[SPIRAL_TEX_MAX];
    s32 num;
    s32 isSent; /* 0x84 */
} SpiralTexSet; /* 0x88 */

/* Most values are a base and a range. Angles in half turns. */
typedef struct {
    s32 unk0;
    f32 size[3]; /* 0x4: at the start, in between, at the end */
    f32 sizeRange[3]; /* 0x10 */
    f32 speed[3]; /* 0x1C */
    f32 speedRange[3]; /* 0x28 */
    f32 fadeInTo; /* 0x34: 0 to 1 */
    f32 fadeOutFrom;
    f32 midAt;
    f32 x; /* 0x40 */
    f32 xRange;
    f32 y;
    f32 yRange;
    f32 z; /* 0x50 */
    f32 zRange;
    f32 angleX;
    f32 angleXRange;
    f32 angleY; /* 0x60 */
    f32 angleYRange;
    f32 angleZ; /* in full turns */
    f32 angleZRange;
    f32 life; /* 0x70: ten pictures each */
    f32 lifeRange;
    f32 spread;
    f32 spreadRange;
    f32 scale; /* 0x80 */
    f32 scaleRange;
    f32 turn;
    f32 turnRange;
    f32 force; /* 0x90 */
    f32 forceRange;
    f32 accel;
    s32 layer;
    s32 num; /* 0xA0: how many at once */
    s32 interval;
    u8 unkA8;
    u8 texOrder; /* 0: the first, 1: any, 2: in turn */
    u8 keepColor; /* 1: yes, 2: half of them */
    s32 mirrorMask; /* the pictures that are mirrored when they turn the other way */
    s32 texMask; /* 0xB0: the pictures that are used */
    f32 circleX; /* turns around the axis for each frame */
    f32 circleXRange;
    f32 circleY;
    f32 circleYRange; /* 0xC0 */
    f32 circleZ;
    f32 circleZRange;
} SpiralDesc; /* 0xCC (guess) */

typedef struct SpiralPart {
    VuVec pos;
    VuVec dir; /* 0x10 */
    VuVec dirStep;
    VuVec color; /* 0x30 */
    VuVec colorStep;
    VuVec angle; /* 0x50 */
    VuVec circle;
    VuVec circleStep; /* 0x70 */
    VuVec quad[4];
    f32 turn; /* 0xC0 */
    f32 life;
    f32 speed;
    f32 speedRate;
    f32 speedStepA; /* 0xD0 */
    f32 speedStepB;
    s32 unkD8;
    f32 size;
    f32 startSize; /* 0xE0 */
    f32 sizeRate;
    f32 sizeStepA;
    f32 sizeStepB;
    f32 time; /* 0xF0: that is left */
    f32 fadeIn;
    f32 fadeOut;
    u16 flags;
    u8 tex;
    struct SpiralPart *next; /* 0x100 */
    struct SpiralPart *prev;
} SpiralPart; /* 0x110 */

typedef struct {
    SpiralPart part[SPIRAL_PART_MAX];
    SpiralTexSet tex; /* 0x5500 (guess) */
    EftGroup *group; /* 0x5588 */
} SpiralSet; /* 0x5590 */

typedef struct {
    SpiralTexSet *tex;
    SpiralDesc *desc;
    EmitColor *color;
    VuVec pos; /* 0x10 */
    VuVec dir;
    f32 scale; /* 0x30 */
    f32 time;
    f32 age;
    f32 delay;
    f32 rest; /* 0x40 */
    u16 flags;
    u8 texIdx[SPIRAL_TEX_MAX];
    u8 texNum; /* 0x4E */
    u8 texCur;
    u8 clutOffset; /* 0x50 */
    s32 side;
    u8 kind;
    SpiralPart *first; /* 0x5C */
    SpiralPart *last;
} SpiralWork; /* 0x70 */

typedef struct {
    SpiralDesc *desc;
    EmitColor *color;
    SpiralTexSet *tex;
    EmitVec pos; /* 0x10 */
    EmitVec dir;
    f32 scale; /* 0x30 */
    f32 time;
    s32 side;
} SpiralParam; /* 0x40 */

void SpiralSet_Init(EftTask *task, void *param);
void SpiralSet_Update(EftTask *task);
void SpiralSet_Reset(EftTask *task);
void SpiralSet_Term(EftTask *task);
void Spiral_Init(EftTask *task, void *arg);
void Spiral_Update(EftTask *task);
void Spiral_PostUpdate(EftTask *task);
void Spiral_Draw(EftTask *task);
void Spiral_Reset(EftTask *task);
void Spiral_Term(EftTask *task);
void SpiralPart_Init(SpiralPart *part, SpiralDesc *desc, EmitColor *color, EmitVec dir, u8 *texIdx, u8 texNum,
                  u8 *texCur, s32 clutOffset, u8 hasOwnTex);
void SpiralPart_SetQuad(SpiralPart *part, EmitMtx mtx, EmitVec pos, EmitVec dir, f32 scale);
void Spiral_DrawParts(SpiralWork *work, s32 layer, s32 mirrorMask);
s32 Spiral_AddPart(SpiralWork *work);
void SpiralPart_Add(SpiralPart **first, SpiralPart **last, SpiralPart *part);
void SpiralPart_Remove(SpiralPart **first, SpiralPart **last, SpiralPart *part);
void Spiral_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, s32 texIdx, u8 unused, u8 isFront,
                  SpiralTexSet *tex);
void Spiral_SendTex(SpiralWork *work, SpiralTexSet *tex);
void Spiral_Clamp(f32 *value, f32 min, f32 max);
void Spiral_ClampColor(f32 *color, f32 min, f32 max);
EftTask *Spiral_Start(SpiralDesc *desc, EmitColor *color, SpiralTexSet *tex, EmitVec pos, EmitVec dir, f32 scale, f32 time);
EftTask *Spiral_Create(SpiralParam *param);
void Spiral_Finish(EftTask *task);
void Spiral_Stop(EftTask *task);
void Spiral_SetPosDir(EftTask *task, EmitVec pos, EmitVec dir);
void Spiral_End(EftTask *task);
void Spiral_SetPos(EftTask *task, EmitVec pos);
void Spiral_MoveTo(EftTask *task, EmitVec pos);
void Spiral_SetDir(EftTask *task, EmitVec dir);
void Spiral_SetScale(EftTask *task, f32 scale);
void Spiral_SetTime(EftTask *task, f32 time);
void Spiral_SetTex(EftTask *task, SpiralTexSet *tex);
void Spiral_UseTex(EftTask *task, SpiralTexSet *tex, s32 image, s32 clutOffset);
void Spiral_SetDelay(EftTask *task, s32 delay);
void Spiral_SetRest(EftTask *task, s32 rest);
s32 Spiral_SetOneView(EftTask *task);
s32 Spiral_IsReady(EftTask *task);
s32 Spiral_SetKind(EftTask *task, s32 kind);
void Spiral_Stub(void);

EftClass gSpiralSetClass = { SpiralSet_Update, SpiralSet_Init, SpiralSet_Term, NULL, SpiralSet_Reset, NULL };
EftClass gSpiralClass = { Spiral_Update, Spiral_Init, Spiral_Term, Spiral_PostUpdate, Spiral_Reset, Spiral_Draw };

SpiralSet *gSpiral = NULL;

void SpiralSet_Init(EftTask *task, void *param) {
    gSpiral = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SpiralSet));
    memset(gSpiral, 0, sizeof(SpiralSet));
    gSpiral->group = func_001F3048(task, SPIRAL_TASK_NUM, sizeof(SpiralWork));
}

void SpiralSet_Update(EftTask *task) {
}

void SpiralSet_Reset(EftTask *task) {
    memset(gSpiral->part, 0, sizeof(gSpiral->part));
}

void SpiralSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSpiral);
    gSpiral = NULL;
}

void Spiral_Init(EftTask *task, void *arg) {
    SpiralWork *work = task->work;
    SpiralParam *param = arg;
    s32 i;

    memset(work, 0, sizeof(SpiralWork));
    work->tex = param->tex;
    work->desc = param->desc;
    work->color = param->color;
    work->side = param->side;
    *(EmitVec *)work->pos = param->pos;
    *(EmitVec *)work->dir = param->dir;
    work->scale = param->scale;
    work->time = param->time * 30.0f;
    for (i = 0; i < SPIRAL_TEX_MAX; i++) {
        s32 mask = 1 << i;

        if (work->desc->texMask & mask) {
            work->texIdx[work->texNum] = i;
            work->texNum++;
        }
    }
    if (work->texNum == 0) {
        work->texIdx[work->texNum] = 0;
        work->texNum++;
    }
    work->first = NULL;
    work->last = NULL;
    work->flags |= SPIRAL_READY;
}

void Spiral_Update(EftTask *task) {
    SpiralWork *work = task->work;
    SpiralDesc *desc = work->desc;
    SpiralPart *part;
    EmitMtx mtx;
    EmitVec move;
    f32 fadeInTo;
    f32 fadeOutFrom;
    f32 midAt;
    f32 rate;
    f32 speed = 0.0f;
    s32 i;

    memset(&mtx, 0, sizeof(EmitMtx));
    memset(&move, 0, sizeof(EmitVec));
    if (BtlScene_IsEffectStopped(work->side, work->kind)) {
        return;
    }
    Mtx_StoreIdentity(mtx.m);
    Mtx_ScaleDiagUniform(mtx.m, mtx.m, work->scale);
    midAt = 1.0f - desc->midAt;
    fadeInTo = 1.0f - desc->fadeInTo;
    fadeOutFrom = 1.0f - desc->fadeOutFrom;
    if (work->delay > 0.0f) {
        work->delay -= 1.0f;
        return;
    }
    if (!(work->flags & SPIRAL_STOPS)) {
        if ((s32)work->age % desc->interval == 0) {
            for (i = 0; i < desc->num; i++) {
                Spiral_AddPart(work);
            }
        }
    } else if (work->rest > 0.0f) {
        if ((s32)work->age % desc->interval == 0) {
            for (i = 0; i < desc->num; i++) {
                Spiral_AddPart(work);
            }
        }
        work->rest -= 1.0f;
    }
    for (part = work->first; part != NULL; part = part->next) {
        rate = part->time <= 0.0f ? 0.0f : part->time / part->life;
        if (rate > midAt) {
            part->flags |= PART_BEFORE_MID;
        }
        if (rate <= midAt && rate > 0.0f) {
            if (part->flags & PART_BEFORE_MID) {
                part->flags ^= PART_BEFORE_MID;
            }
            part->flags |= PART_AFTER_MID;
        }
        if (rate > fadeInTo) {
            part->flags |= PART_FADES_IN;
        } else if (part->flags & PART_FADES_IN) {
            part->flags ^= PART_FADES_IN;
        }
        if (rate < fadeOutFrom) {
            part->flags |= PART_FADES_OUT;
        }
        if (rate <= 0.0f) {
            if (part->flags & PART_AFTER_MID) {
                part->flags ^= PART_AFTER_MID;
            }
            part->flags = PART_ENDS;
        }
        if (part->flags & PART_BEFORE_MID) {
            part->speedRate += part->speedStepA;
            part->sizeRate += part->sizeStepA;
        }
        if (part->flags & PART_AFTER_MID) {
            part->speedRate += part->speedStepB;
            part->sizeRate += part->sizeStepB;
        }
        if (part->speedRate < 0.0f) {
            part->speedRate = 1.0f;
        }
        if (part->sizeRate < 0.0f) {
            part->sizeRate = 1.0f;
        }
        part->size = part->startSize * part->sizeRate;
        part->angle[2] += part->turn;
        speed = part->speed * part->speedRate;
        Vec3_Add(part->circle, part->circle, part->circleStep);
        if (!(part->flags & PART_KEEPS_COLOR)) {
            Vec3_Add(part->color, part->color, part->colorStep);
        }
        Vec3_Add(part->dir, part->dir, part->dirStep);
        Vec3_Scale(&move.x, part->dir, speed);
        Vec3_Add(part->pos, part->pos, &move.x);
        Vec3_Scale(&move.x, work->dir, -1.0f);
        SpiralPart_SetQuad(part, mtx, *(EmitVec *)work->pos, move, work->scale);
        if (part->flags & PART_FADES_IN) {
            part->color[3] += part->fadeIn;
        }
        if (part->flags & PART_FADES_OUT) {
            part->color[3] -= part->fadeOut;
        }
        Spiral_ClampColor(part->color, 0.0f, 255.0f);
        part->time -= 0.1f;
        if (part->flags & PART_ENDS) {
            part->flags = 0;
            SpiralPart_Remove(&work->first, &work->last, part);
        }
    }
    if (work->flags & SPIRAL_CLEAR) {
        for (part = work->first; part != NULL; part = part->next) {
            part->flags = 0;
            SpiralPart_Remove(&work->first, &work->last, part);
        }
    }
    if (work->time > 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->time = 0.0f;
            work->flags |= SPIRAL_STOPS;
        }
    }
    work->age += 1.0f;
    if (work->first == NULL && (work->flags & SPIRAL_STOPS)) {
        work->flags = 0;
        func_001F3638(task);
    }
}

void Spiral_PostUpdate(EftTask *task) {
    SpiralWork *work = task->work;

    if (task == NULL) {
        return;
    }
    Spiral_SendTex(work, work->tex);
}

void Spiral_Draw(EftTask *task) {
    SpiralWork *work = task->work;
    SpiralDesc *desc = work->desc;

    if (work->tex == NULL) {
        return;
    }
    if (BtlScene_IsEffectHidden(work->side, work->kind)) {
        return;
    }
    Spiral_DrawParts(work, desc->layer, desc->mirrorMask);
}

void Spiral_Reset(EftTask *task) {
    SpiralWork *work = task->work;
    SpiralPart *part;

    for (part = work->first; part != NULL; part = part->next) {
        SpiralPart_Remove(&work->first, &work->last, part);
    }
    work->flags = 0;
    func_001F3638(task);
}

void Spiral_Term(EftTask *task) {
    memset(task->work, 0, sizeof(SpiralWork));
}

void SpiralPart_Init(SpiralPart *part, SpiralDesc *desc, EmitColor *color, EmitVec dir, u8 *texIdx, u8 texNum,
                  u8 *texCur, s32 clutOffset, u8 hasOwnTex) {
    f32 x;
    f32 y;
    f32 z;
    f32 frames;
    f32 alpha;
    f32 angle;
    VuVec to;
    VuVec value;
    VuMtx mtx;
    VuVec axis;
    s32 isOneWay;

    x = Rand_FloatRange(desc->x, desc->x + desc->xRange);
    y = Rand_FloatRange(desc->y, desc->y + desc->yRange);
    z = Rand_FloatRange(desc->z, desc->z + desc->zRange);
    Vec4_Set(part->pos, x, y, z, 1.0f);
    part->turn = Rand_FloatRange(desc->turn, desc->turn + desc->turnRange) * PI;
    part->unkD8 = 0;
    part->life = part->time = Rand_FloatRange(desc->life, desc->life + desc->lifeRange);
    part->next = NULL;
    part->prev = NULL;
    part->angle[0] = Rand_FloatRange(desc->angleX, desc->angleX + desc->angleXRange) * PI;
    part->angle[1] = Rand_FloatRange(desc->angleY, desc->angleY + desc->angleYRange) * PI;
    part->angle[2] = Rand_FloatRange(desc->angleZ, desc->angleZ + desc->angleZRange) * TWO_PI;
    part->angle[3] = 1.0f;
    frames = part->time * 10.0f;
    if (!hasOwnTex) {
        switch (desc->texOrder) {
            case 0:
                part->tex = texIdx[0];
                break;
            case 1:
                part->tex = texIdx[Rand_IntRange(0, texNum - 1)];
                break;
            case 2:
                part->tex = texIdx[*texCur];
                (*texCur)++;
                if (*texCur > texNum - 1) {
                    *texCur = 0;
                }
                break;
        }
    } else {
        part->tex = texIdx[0] + clutOffset;
    }
    memset(to, 0, sizeof(to));
    if (desc->keepColor == 1 || (desc->keepColor == 2 && !(rand() & 1))) {
        part->flags |= PART_KEEPS_COLOR;
    }
    part->color[0] = Rand_FloatRange(color->from[0], color->from[0] + color->fromRange[0]);
    part->color[1] = Rand_FloatRange(color->from[1], color->from[1] + color->fromRange[1]);
    part->color[2] = Rand_FloatRange(color->from[2], color->from[2] + color->fromRange[2]);
    part->color[3] = 0.0f;
    alpha = Rand_FloatRange(color->from[3], color->from[3] + color->fromRange[3]);
    part->fadeIn = alpha * (frames * desc->fadeInTo);
    part->fadeOut = alpha * (frames * (1.0f - desc->fadeOutFrom));
    Spiral_ClampColor(part->color, 0.0f, 255.0f);
    Spiral_Clamp(&part->fadeIn, 0.0f, 255.0f);
    Spiral_Clamp(&part->fadeOut, 0.0f, 255.0f);
    to[0] = Rand_FloatRange(color->to[0], color->to[0] + color->toRange[0]);
    to[1] = Rand_FloatRange(color->to[1], color->to[1] + color->toRange[1]);
    to[2] = Rand_FloatRange(color->to[2], color->to[2] + color->toRange[2]);
    to[3] = 0.0f;
    Spiral_ClampColor(to, 0.0f, 255.0f);
    Vec3_Sub(part->colorStep, to, part->color);
    Vec3_Div(part->colorStep, part->colorStep, frames);
    value[0] = Rand_FloatRange(desc->size[0], desc->size[0] + desc->sizeRange[0]);
    value[1] = Rand_FloatRange(desc->size[1], desc->size[1] + desc->sizeRange[1]);
    value[2] = Rand_FloatRange(desc->size[2], desc->size[2] + desc->sizeRange[2]);
    part->sizeRate = 1.0f;
    part->sizeStepA = (value[1] - value[0]) / (frames * desc->midAt);
    part->sizeStepB = (value[2] - value[1]) / (frames * (1.0f - desc->midAt));
    part->startSize = part->size = Rand_FloatRange(desc->scale, desc->scale + desc->scaleRange) * value[0];
    value[0] = Rand_FloatRange(desc->speed[0], desc->speed[0] + desc->speedRange[0]);
    value[1] = Rand_FloatRange(desc->speed[1], desc->speed[1] + desc->speedRange[1]);
    value[2] = Rand_FloatRange(desc->speed[2], desc->speed[2] + desc->speedRange[2]);
    part->speedRate = 1.0f;
    part->speedStepA = (value[1] - value[0]) / (frames * desc->midAt);
    part->speedStepB = (value[2] - value[1]) / (frames * (1.0f - desc->midAt));
    part->speed = Rand_FloatRange(desc->force, desc->force + desc->forceRange) * value[0];
    if (!(Rand_IntRange(0, 0x400) & 1)) {
        part->angle[0] = -part->angle[0];
    }
    if (!(Rand_IntRange(0, 0x400) & 1)) {
        part->angle[1] = -part->angle[1];
    }
    if (!(Rand_IntRange(0, 0x400) & 1)) {
        part->angle[2] = -part->angle[2];
    }
    isOneWay = 1;
    if (desc->turn < 0.0f && desc->turn + desc->turnRange > 0.0f) {
        isOneWay = 0;
    }
    if (desc->turn > 0.0f && desc->turn + desc->turnRange < 0.0f) {
        isOneWay = 0;
    }
    if (isOneWay && !(Rand_IntRange(0, 0x400) & 1)) {
        part->turn = -part->turn;
    }
    part->circleStep[0] = Rand_FloatRange(desc->circleX, desc->circleX + desc->circleXRange) * TWO_PI;
    part->circleStep[1] = Rand_FloatRange(desc->circleY, desc->circleY + desc->circleYRange) * TWO_PI;
    part->circleStep[2] = Rand_FloatRange(desc->circleZ, desc->circleZ + desc->circleZRange) * TWO_PI;
    part->circleStep[3] = 1.0f;
    part->circle[0] = 0.0f;
    part->circle[1] = 0.0f;
    part->circle[2] = 0.0f;
    part->circle[3] = 1.0f;
    Mtx_StoreIdentity(mtx);
    Vec4_Set(axis, 0.0f, 0.0f, 1.0f, 1.0f);
    angle = Rand_FloatRange(desc->spread, desc->spread + desc->spreadRange) * PI;
    part->dir[0] = sinf(angle);
    part->dir[1] = 0.0f;
    part->dir[2] = cosf(angle);
    part->dir[3] = 1.0f;
    Mtx_RotateZ(mtx, mtx, Mathf_WrapAngle(Rand_FloatRange(0.0f, 1.0f) * TWO_PI));
    Mtx_MulVec4(part->dir, mtx, part->dir);
    Vec3_Sub(part->dirStep, axis, part->dir);
    Vec3_Normalize(part->dirStep, part->dirStep);
    Vec3_Scale(part->dirStep, part->dirStep, desc->accel);
}

void SpiralPart_SetQuad(SpiralPart *part, EmitMtx mtx, EmitVec pos, EmitVec dir, f32 scale) {
    VuVec away;
    f32 pitch;
    f32 yaw;
    s32 i;

    Mtx_RotateZ(mtx.m, mtx.m, Mathf_WrapAngle(part->angle[2]));
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(part->angle[0]));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(part->angle[1]));
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(part->circle[0]));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(part->circle[1]));
    Mtx_RotateZ(mtx.m, mtx.m, Mathf_WrapAngle(part->circle[2]));
    Vec3_Scale(away, part->pos, scale);
    Mtx_Translate(mtx.m, mtx.m, away);
    pitch = Mathf_WrapAngle(func_0030D610(-dir.y));
    yaw = Mathf_WrapAngle(atan2f(dir.x, dir.z));
    Mtx_RotateX(mtx.m, mtx.m, pitch);
    Mtx_RotateY(mtx.m, mtx.m, yaw);
    Mtx_Translate(mtx.m, mtx.m, &pos.x);
    Vec4_Set(part->quad[0], -part->size, -part->size, 0.0f, 1.0f);
    Vec4_Set(part->quad[2], -part->size, part->size, 0.0f, 1.0f);
    Vec4_Set(part->quad[1], part->size, -part->size, 0.0f, 1.0f);
    Vec4_Set(part->quad[3], part->size, part->size, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(part->quad[i], mtx.m, part->quad[i]);
    }
}

void Spiral_DrawParts(SpiralWork *work, s32 layer, s32 mirrorMask) {
    SpiralPart *part;
    EmitMtx view;
    EmitVec stA;
    EmitVec stB;
    s32 mask;
    u8 isFront = 0;

    if (work->flags & SPIRAL_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    for (part = work->first; part != NULL; part = part->next) {
        mask = 1 << part->tex;
        if ((mirrorMask & mask) && part->turn < 0.0f) {
            Vec4_Set(&stA.x, 0.984375f, 0.015625f, 0.984375f, 0.984375f);
            Vec4_Set(&stB.x, 0.015625f, 0.015625f, 0.015625f, 0.984375f);
        } else {
            Vec4_Set(&stA.x, 0.015625f, 0.015625f, 0.015625f, 0.984375f);
            Vec4_Set(&stB.x, 0.984375f, 0.015625f, 0.984375f, 0.984375f);
        }
        func_0029D920(view.m);
        Spiral_DrawQuad(part->quad, view, stA, stB, *(EmitVec *)part->color, layer, part->tex, 0, isFront, work->tex);
    }
}

s32 Spiral_AddPart(SpiralWork *work) {
    SpiralPart *part = gSpiral->part;
    s32 i;

    for (i = 0; i < SPIRAL_PART_MAX; i++, part++) {
        if (part->flags == 0) {
            part->flags = PART_BEFORE_MID;
            SpiralPart_Init(part, work->desc, work->color, *(EmitVec *)work->dir, work->texIdx, work->texNum,
                         &work->texCur, work->clutOffset, (work->flags & SPIRAL_OWN_TEX) != 0);
            SpiralPart_Add(&work->first, &work->last, part);
            return 1;
        }
    }
    return 0;
}

void SpiralPart_Add(SpiralPart **first, SpiralPart **last, SpiralPart *part) {
    if (*first == NULL) {
        *first = part;
        *last = part;
    } else {
        part->prev = *last;
        (*last)->next = part;
        *last = part;
    }
}

void SpiralPart_Remove(SpiralPart **first, SpiralPart **last, SpiralPart *part) {
    SpiralPart *prev;
    SpiralPart *next;
    SpiralPart *n = NULL;
    SpiralPart *p = NULL;

    if (*first == NULL) {
        return;
    }
    prev = part->prev;
    if (prev == NULL) {
        part = part->next;
        if (part == NULL) {
            *first = NULL;
            *last = NULL;
        } else {
            *first = part;
            part->prev = NULL;
        }
        return;
    }
    next = part->next;
    if (next == NULL) {
        *last = prev;
        prev->next = NULL;
    } else {
        n = next;
        p = prev;
        do {
            n->prev = p;
            p->next = n;
        } while (0);
    }
}

void Spiral_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, s32 texIdx, u8 unused, u8 isFront,
                  SpiralTexSet *tex) {
    VuVec corner[4];
    EmitPos pos[4];
    VuVec st[4];
    VuVec stOut[4];
    PolyVtx poly;
    s32 z;

    st[0][0] = stA.x;
    st[0][1] = stA.y;
    st[0][2] = 1.0f;
    st[0][3] = 1.0f;
    st[1][0] = stA.z;
    st[1][1] = stA.w;
    st[1][2] = 1.0f;
    st[1][3] = 1.0f;
    st[2][0] = stB.x;
    st[2][1] = stB.y;
    st[2][2] = 1.0f;
    st[2][3] = 1.0f;
    st[3][0] = stB.z;
    st[3][1] = stB.w;
    st[3][2] = 1.0f;
    st[3][3] = 1.0f;
    COPY_VEC(corner[0], quad[0]);
    COPY_VEC(corner[1], quad[1]);
    COPY_VEC(corner[2], quad[2]);
    COPY_VEC(corner[3], quad[3]);
    PolyVtx_Project((IVec4 *)pos, mtx.m, corner, 4, stOut, st);
    z = (pos[0].z + pos[1].z + pos[2].z + pos[3].z) >> 10;
    COPY_VEC(poly.pos[0], corner[0]);
    COPY_VEC(poly.pos[1], corner[1]);
    COPY_VEC(poly.pos[2], corner[2]);
    COPY_VEC(poly.st[0], st[0]);
    COPY_VEC(poly.st[1], st[1]);
    COPY_VEC(poly.st[2], st[2]);
    SET_COLOR(poly.color[0], color);
    SET_COLOR(poly.color[1], color);
    SET_COLOR(poly.color[2], color);
    if (!isFront) {
        PolyVtx_Draw(&poly, mtx.m, layer, 1, 0, 0, tex->entry[texIdx].tex0, z);
    } else {
        PolyVtx_DrawFixedZ(&poly, mtx.m, &tex->entry[texIdx], layer, ORDER_Z_MAX);
    }
    COPY_VEC(poly.pos[0], corner[1]);
    COPY_VEC(poly.pos[1], corner[2]);
    COPY_VEC(poly.pos[2], corner[3]);
    COPY_VEC(poly.st[0], st[1]);
    COPY_VEC(poly.st[1], st[2]);
    COPY_VEC(poly.st[2], st[3]);
    SET_COLOR(poly.color[0], color);
    SET_COLOR(poly.color[1], color);
    SET_COLOR(poly.color[2], color);
    if (!isFront) {
        PolyVtx_Draw(&poly, mtx.m, layer, 1, 0, 0, tex->entry[texIdx].tex0, z);
    } else {
        PolyVtx_DrawFixedZ(&poly, mtx.m, &tex->entry[texIdx], layer, ORDER_Z_MAX);
    }
}

void Spiral_SendTex(SpiralWork *work, SpiralTexSet *tex) {
    s32 i;
    s32 mask;
    u64 tex0;
    s32 idx;

    if (tex == NULL) {
        return;
    }
    for (i = 0; i < work->texNum; i++) {
        if (!(work->flags & SPIRAL_OWN_TEX)) {
            idx = work->texIdx[i];
            mask = 1 << idx;
            if (!(tex->isSent & mask)) {
                tex0 = func_001F3918(&tex->entry[idx], 1, 0);
                tex->entry[idx].tex0 = tex0 | (func_001F39D8(&tex->entry[idx]) << 37);
                tex->isSent |= mask;
            }
        } else {
            s32 clutIdx;

            idx = work->texIdx[i];
            clutIdx = idx + work->clutOffset;
            mask = 1 << clutIdx;
            if (!(tex->isSent & mask)) {
                tex0 = func_001F3918(&tex->entry[idx], 1, 0);
                tex->entry[clutIdx].tex0 = tex0 | (func_001F39D8(&tex->entry[clutIdx]) << 37);
                tex->isSent |= mask;
            }
        }
    }
}

void Spiral_Clamp(f32 *value, f32 min, f32 max) {
    if (*value > max) {
        *value = max;
    }
    if (*value < min) {
        *value = min;
    }
}

void Spiral_ClampColor(f32 *color, f32 min, f32 max) {
    Vec4_Set(color, max < color[0] ? max : color[0], max < color[1] ? max : color[1], max < color[2] ? max : color[2],
             max < color[3] ? max : color[3]);
    Vec4_Set(color, color[0] < min ? min : color[0], color[1] < min ? min : color[1], color[2] < min ? min : color[2],
             color[3] < min ? min : color[3]);
}

EftTask *Spiral_Start(SpiralDesc *desc, EmitColor *color, SpiralTexSet *tex, EmitVec pos, EmitVec dir, f32 scale, f32 time) {
    SpiralParam param;

    memset(&param, 0, sizeof(SpiralParam));
    if (gSpiral == NULL) {
        return NULL;
    }
    if (desc == NULL) {
        return NULL;
    }
    if (color == NULL) {
        return NULL;
    }
    param.tex = tex;
    param.desc = desc;
    param.color = color;
    param.pos = pos;
    param.dir = dir;
    param.scale = scale;
    param.time = time;
    return func_001F3398(gSpiral->group, &gSpiralClass, &param);
}

EftTask *Spiral_Create(SpiralParam *param) {
    if (gSpiral == NULL) {
        return NULL;
    }
    if (param == NULL) {
        return NULL;
    }
    return func_001F3398(gSpiral->group, &gSpiralClass, param);
}

void Spiral_Finish(EftTask *task) {
    Spiral_Stop(task);
}

void Spiral_Stop(EftTask *task) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        work->flags |= SPIRAL_STOPS;
    }
}

void Spiral_SetPosDir(EftTask *task, EmitVec pos, EmitVec dir) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        Vec3_Copy(work->pos, &pos.x);
        Vec3_Copy(work->dir, &dir.x);
    }
}

void Spiral_End(EftTask *task) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        work->flags |= SPIRAL_STOPS | SPIRAL_CLEAR;
    }
}

void Spiral_SetPos(EftTask *task, EmitVec pos) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        Vec3_Copy(work->pos, &pos.x);
    }
}

/* Moves the spiral and its parts at once. */
void Spiral_MoveTo(EftTask *task, EmitVec pos) {
    SpiralWork *work;
    SpiralPart *part;
    EmitMtx mtx;
    EmitVec dir;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        Vec3_Copy(work->pos, &pos.x);
        Mtx_StoreIdentity(mtx.m);
        Mtx_ScaleDiagUniform(mtx.m, mtx.m, work->scale);
        for (part = work->first; part != NULL; part = part->next) {
            Vec3_Scale(&dir.x, work->dir, -1.0f);
            SpiralPart_SetQuad(part, mtx, *(EmitVec *)work->pos, dir, work->scale);
        }
    }
}

void Spiral_SetDir(EftTask *task, EmitVec dir) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        Vec3_Copy(work->dir, &dir.x);
    }
}

void Spiral_SetScale(EftTask *task, f32 scale) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        if (scale <= 0.0f) {
            scale = 0.0001f;
        }
        work->scale = scale;
    }
}

void Spiral_SetTime(EftTask *task, f32 time) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        work->time = time * 30.0f;
    }
}

void Spiral_SetTex(EftTask *task, SpiralTexSet *tex) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL || tex == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        work->tex = tex;
    }
}

void Spiral_UseTex(EftTask *task, SpiralTexSet *tex, s32 image, s32 clutOffset) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL || tex == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        work->flags |= SPIRAL_OWN_TEX;
        work->tex = tex;
        work->clutOffset = clutOffset;
        work->texIdx[0] = image;
        work->texNum = 1;
    }
}

void Spiral_SetDelay(EftTask *task, s32 delay) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        work->delay = delay;
    }
}

void Spiral_SetRest(EftTask *task, s32 rest) {
    SpiralWork *work;

    if (gSpiral == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & SPIRAL_READY)) {
        work->rest = rest;
    }
}

s32 Spiral_SetOneView(EftTask *task) {
    SpiralWork *work;

    if (gSpiral == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & SPIRAL_READY)) {
        return 0;
    }
    work->flags |= SPIRAL_ONE_VIEW;
    return 1;
}

s32 Spiral_SetKind(EftTask *task, s32 kind) {
    SpiralWork *work;

    if (gSpiral == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & SPIRAL_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}

s32 Spiral_IsReady(EftTask *task) {
    SpiralWork *work;

    if (gSpiral == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & SPIRAL_READY)) {
        return 0;
    }
    return 1;
}

void Spiral_Stub(void) {
}
