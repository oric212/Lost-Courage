#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Jets: pictures that fly out in a cone around a direction, turning, each on its own (used by the shots, ShotFx_Update6).
 */

#define JET_TASK_NUM 30
#define JET_TEX_MAX 8

/* Bits of a part. */
#define PART_BEFORE_MID 0x1
#define PART_AFTER_MID 0x8
#define PART_ENDS 0x10

/* Bits of a jet. */
#define JET_READY 0x2
#define JET_STOPS 0x4
#define JET_CLEAR 0x20
#define JET_ONE_VIEW 0x200
#define JET_OWN_TEX 0x400 /* picture and palette chosen by Jet_UseTex */
#define JET_STAY 0x800 /* the parts stay where they began when the jet moves */

typedef struct {
    TexEntry entry[JET_TEX_MAX];
    s32 num;
    s32 isSent; /* 0x84 */
} JetTexSet; /* 0x88 */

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
} JetDesc; /* 0xB4 */

typedef struct JetPart {
    VuVec pos;
    VuVec origin; /* 0x10 */
    VuVec dir;
    VuVec dirStep; /* 0x30 */
    VuVec color;
    VuVec colorStep; /* 0x50 */
    VuVec angle;
    VuVec quad[4]; /* 0x70 */
    f32 turn; /* 0xB0 */
    f32 life;
    f32 speed;
    f32 speedRate;
    f32 speedStepA; /* 0xC0 */
    f32 speedStepB;
    s32 unkC8;
    f32 size;
    f32 startSize; /* 0xD0 */
    f32 sizeRate;
    f32 sizeStepA;
    f32 sizeStepB;
    f32 time; /* 0xE0: that is left */
    f32 fadeIn;
    f32 fadeOut;
    s32 flags;
    u8 tex; /* 0xF0 */
    struct JetPart *next;
    struct JetPart *prev;
} JetPart; /* 0x100 */

typedef struct {
    JetPart part[PART_MAX];
    JetTexSet tex; /* 0x9600 (guess) */
    EftGroup *group; /* 0x9688 */
} JetSet; /* 0x9690 */

typedef struct {
    JetTexSet *tex;
    JetDesc *desc;
    EmitColor *color;
    VuVec pos; /* 0x10 */
    VuVec dir;
    f32 scale; /* 0x30 */
    f32 time;
    f32 age;
    f32 delay;
    f32 rest; /* 0x40 */
    u8 texIdx[JET_TEX_MAX];
    u8 texNum; /* 0x4C */
    u8 texCur;
    u8 clutOffset;
    s32 side; /* 0x50 */
    u8 kind;
    u16 flags;
    TexEntry image[JET_TEX_MAX]; /* 0x58 */
    TexEntry clut[JET_TEX_MAX]; /* 0xD8 */
    JetPart *first; /* 0x158 */
    JetPart *last;
} JetWork; /* 0x160 */

typedef struct {
    JetDesc *desc;
    EmitColor *color;
    JetTexSet *tex;
    EmitVec pos; /* 0x10 */
    EmitVec dir;
    f32 scale; /* 0x30 */
    f32 time;
    s32 side;
} JetParam; /* 0x40 */

void JetSet_Init(EftTask *task, void *param);
void JetSet_Update(EftTask *task);
void JetSet_Reset(EftTask *task);
void JetSet_Term(EftTask *task);
void Jet_Init(EftTask *task, void *arg);
void Jet_Update(EftTask *task);
void Jet_PostUpdate(EftTask *task);
void Jet_Draw(EftTask *task);
void Jet_Reset(EftTask *task);
void Jet_Term(EftTask *task);
void JetPart_Init(JetPart *part, JetDesc *desc, EmitColor *color, EmitVec pos, EmitVec dir, u8 *texIdx, u8 texNum,
                  u8 *texCur, s32 clutOffset, u8 hasOwnTex);
void JetPart_SetQuad(JetPart *part, EmitMtx mtx, EmitVec pos, EmitVec dir, f32 scale);
void Jet_DrawParts(JetWork *work, s32 layer, s32 mirrorMask);
s32 Jet_AddPart(JetWork *work);
void JetPart_Add(JetPart **first, JetPart **last, JetPart *part);
void JetPart_Remove(JetPart **first, JetPart **last, JetPart *part);
void Jet_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, s32 texIdx, u8 unused, u8 isFront,
                  JetTexSet *tex);
void Jet_SendTex(JetWork *work, JetTexSet *tex);
void Jet_Clamp(f32 *value, f32 min, f32 max);
void Jet_ClampColor(f32 *color, f32 min, f32 max);
EftTask *Jet_Start(JetDesc *desc, EmitColor *color, JetTexSet *tex, EmitVec pos, EmitVec dir, f32 scale, f32 time);
EftTask *Jet_Create(JetParam *param);
void Jet_Finish(EftTask *task);
void Jet_Stop(EftTask *task);
void Jet_SetPosDir(EftTask *task, EmitVec pos, EmitVec dir);
void Jet_End(EftTask *task);
void Jet_SetPos(EftTask *task, EmitVec pos);
void Jet_MoveTo(EftTask *task, EmitVec pos);
void Jet_SetDir(EftTask *task, EmitVec dir);
void Jet_SetScale(EftTask *task, f32 scale);
void Jet_SetTime(EftTask *task, f32 time);
void Jet_SetTex(EftTask *task, JetTexSet *tex);
void Jet_UseTex(EftTask *task, JetTexSet *tex, s32 image, s32 clutOffset);
void Jet_SetDelay(EftTask *task, s32 delay);
void Jet_SetRest(EftTask *task, s32 rest);
s32 Jet_SetOneView(EftTask *task);
s32 Jet_IsReady(EftTask *task);
void Jet_SetStay(EftTask *task, u8 isOn);
void Jet_SetKind(EftTask *task, s32 kind);
void Jet_CopyDesc(JetDesc *out, JetDesc *in);

EftClass gJetSetClass = { JetSet_Update, JetSet_Init, JetSet_Term, NULL, JetSet_Reset, NULL };
EftClass gJetClass = { Jet_Update, Jet_Init, Jet_Term, Jet_PostUpdate, Jet_Reset, Jet_Draw };

JetSet *gJet = NULL;

void JetSet_Init(EftTask *task, void *param) {
    gJet = EftHeap_Alloc(EftHeap_GetCur(), sizeof(JetSet));
    memset(gJet, 0, sizeof(JetSet));
    gJet->group = func_001F3048(task, JET_TASK_NUM, sizeof(JetWork));
}

void JetSet_Update(EftTask *task) {
}

void JetSet_Reset(EftTask *task) {
    memset(gJet->part, 0, sizeof(gJet->part));
}

void JetSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gJet);
    gJet = NULL;
}

void Jet_Init(EftTask *task, void *arg) {
    JetWork *work = task->work;
    JetParam *param = arg;
    s32 i;

    memset(work, 0, sizeof(JetWork));
    work->tex = param->tex;
    work->desc = param->desc;
    work->color = param->color;
    work->side = param->side;
    *(EmitVec *)work->pos = param->pos;
    *(EmitVec *)work->dir = param->dir;
    work->scale = param->scale;
    work->time = param->time * 30.0f;
    for (i = 0; i < JET_TEX_MAX; i++) {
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
    work->clutOffset = 0;
    work->first = NULL;
    work->last = NULL;
    work->flags |= JET_READY;
}

void Jet_Update(EftTask *task) {
    JetWork *work = task->work;
    JetDesc *desc = work->desc;
    JetPart *part;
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
    if (!(work->flags & JET_STOPS)) {
        if ((s32)work->age % desc->interval == 0) {
            for (i = 0; i < desc->num; i++) {
                Jet_AddPart(work);
            }
        }
    } else if (work->rest > 0.0f) {
        if ((s32)work->age % desc->interval == 0) {
            for (i = 0; i < desc->num; i++) {
                Jet_AddPart(work);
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
        if (!(part->flags & PART_KEEPS_COLOR)) {
            Vec3_Add(part->color, part->color, part->colorStep);
        }
        Vec3_Add(part->dir, part->dir, part->dirStep);
        Vec3_Scale(&move.x, part->dir, speed);
        Vec3_Add(part->pos, part->pos, &move.x);
        Vec3_Scale(&move.x, work->dir, -1.0f);
        if (work->flags & JET_STAY) {
            JetPart_SetQuad(part, mtx, *(EmitVec *)part->origin, move, work->scale);
        } else {
            JetPart_SetQuad(part, mtx, *(EmitVec *)work->pos, move, work->scale);
        }
        if (part->flags & PART_FADES_IN) {
            part->color[3] += part->fadeIn;
        }
        if (part->flags & PART_FADES_OUT) {
            part->color[3] -= part->fadeOut;
        }
        Jet_ClampColor(part->color, 0.0f, 255.0f);
        part->time -= 0.1f;
        if (part->flags & PART_ENDS) {
            part->flags = 0;
            JetPart_Remove(&work->first, &work->last, part);
        }
    }
    if (work->flags & JET_CLEAR) {
        for (part = work->first; part != NULL; part = part->next) {
            part->flags = 0;
            JetPart_Remove(&work->first, &work->last, part);
        }
    }
    if (work->time > 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->time = 0.0f;
            work->flags |= JET_STOPS;
        }
    }
    work->age += 1.0f;
    if (work->first == NULL && (work->flags & JET_STOPS)) {
        work->flags = 0;
        func_001F3638(task);
    }
}

void Jet_PostUpdate(EftTask *task) {
    JetWork *work = task->work;

    if (task == NULL) {
        return;
    }
    Jet_SendTex(work, work->tex);
}

void Jet_Draw(EftTask *task) {
    JetWork *work = task->work;
    JetDesc *desc = work->desc;

    if (work->tex == NULL) {
        return;
    }
    if (BtlScene_IsEffectHidden(work->side, work->kind)) {
        return;
    }
    Jet_DrawParts(work, desc->layer, desc->mirrorMask);
}

void Jet_Reset(EftTask *task) {
    JetWork *work = task->work;
    JetPart *part;

    for (part = work->first; part != NULL; part = part->next) {
        JetPart_Remove(&work->first, &work->last, part);
    }
    work->flags = 0;
    func_001F3638(task);
}

void Jet_Term(EftTask *task) {
    memset(task->work, 0, sizeof(JetWork));
}

void JetPart_Init(JetPart *part, JetDesc *desc, EmitColor *color, EmitVec pos, EmitVec dir, u8 *texIdx, u8 texNum,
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
    Vec4_Copy(part->origin, &pos.x);
    part->turn = Rand_FloatRange(desc->turn, desc->turn + desc->turnRange) * PI;
    part->unkC8 = 0;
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
    part->fadeIn = alpha / (frames * desc->fadeInTo);
    part->fadeOut = alpha / (frames * (1.0f - desc->fadeOutFrom));
    Jet_ClampColor(part->color, 0.0f, 255.0f);
    Jet_Clamp(&part->fadeIn, 0.0f, 255.0f);
    Jet_Clamp(&part->fadeOut, 0.0f, 255.0f);
    to[0] = Rand_FloatRange(color->to[0], color->to[0] + color->toRange[0]);
    to[1] = Rand_FloatRange(color->to[1], color->to[1] + color->toRange[1]);
    to[2] = Rand_FloatRange(color->to[2], color->to[2] + color->toRange[2]);
    to[3] = 0.0f;
    Jet_ClampColor(to, 0.0f, 255.0f);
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

void JetPart_SetQuad(JetPart *part, EmitMtx mtx, EmitVec pos, EmitVec dir, f32 scale) {
    VuVec away;
    f32 pitch;
    f32 yaw;
    s32 i;

    Mtx_RotateZ(mtx.m, mtx.m, Mathf_WrapAngle(part->angle[2]));
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(part->angle[0]));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(part->angle[1]));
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

void Jet_DrawParts(JetWork *work, s32 layer, s32 mirrorMask) {
    JetPart *part;
    EmitMtx view;
    EmitVec stA;
    EmitVec stB;
    s32 mask;
    u8 isFront = 0;

    if (work->flags & JET_ONE_VIEW) {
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
        Jet_DrawQuad(part->quad, view, stA, stB, *(EmitVec *)part->color, layer, part->tex, 0, isFront, work->tex);
    }
}

s32 Jet_AddPart(JetWork *work) {
    JetPart *part = gJet->part;
    s32 i;

    for (i = 0; i < PART_MAX; i++, part++) {
        if (part->flags == 0) {
            part->flags = PART_BEFORE_MID;
            JetPart_Init(part, work->desc, work->color, *(EmitVec *)work->pos, *(EmitVec *)work->dir, work->texIdx,
                         work->texNum, &work->texCur, work->clutOffset, (work->flags & JET_OWN_TEX) != 0);
            JetPart_Add(&work->first, &work->last, part);
            return 1;
        }
    }
    return 0;
}

void JetPart_Add(JetPart **first, JetPart **last, JetPart *part) {
    if (*first == NULL) {
        *first = part;
        *last = part;
    } else {
        part->prev = *last;
        (*last)->next = part;
        *last = part;
    }
}

void JetPart_Remove(JetPart **first, JetPart **last, JetPart *part) {
    JetPart *prev;
    JetPart *next;
    JetPart *n = NULL;
    JetPart *p = NULL;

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

void Jet_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, s32 texIdx, u8 unused, u8 isFront,
                  JetTexSet *tex) {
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

void Jet_SendTex(JetWork *work, JetTexSet *tex) {
    s32 i;
    s32 mask;
    u64 tex0;
    s32 idx;

    if (tex == NULL) {
        return;
    }
    for (i = 0; i < work->texNum; i++) {
        if (!(work->flags & JET_OWN_TEX)) {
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
                ((TexEntry *)&work->image)[idx] = ((TexEntry *)tex)[idx];
                tex0 = func_001F3918(&((TexEntry *)&work->image)[idx], 1, 0);
                ((TexEntry *)&work->clut)[clutIdx] = ((TexEntry *)tex)[clutIdx];
                tex->entry[clutIdx].tex0 = tex0 | (func_001F39D8((TexEntry *)&work->clut + clutIdx) << 37);
                tex->isSent |= mask;
            }
        }
    }
}

void Jet_Clamp(f32 *value, f32 min, f32 max) {
    if (*value > max) {
        *value = max;
    }
    if (*value < min) {
        *value = min;
    }
}

void Jet_ClampColor(f32 *color, f32 min, f32 max) {
    Vec4_Set(color, max < color[0] ? max : color[0], max < color[1] ? max : color[1], max < color[2] ? max : color[2],
             max < color[3] ? max : color[3]);
    Vec4_Set(color, color[0] < min ? min : color[0], color[1] < min ? min : color[1], color[2] < min ? min : color[2],
             color[3] < min ? min : color[3]);
}

EftTask *Jet_Start(JetDesc *desc, EmitColor *color, JetTexSet *tex, EmitVec pos, EmitVec dir, f32 scale, f32 time) {
    JetParam param;

    memset(&param, 0, sizeof(JetParam));
    if (gJet == NULL) {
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
    return func_001F3398(gJet->group, &gJetClass, &param);
}

EftTask *Jet_Create(JetParam *param) {
    if (gJet == NULL) {
        return NULL;
    }
    if (param == NULL) {
        return NULL;
    }
    return func_001F3398(gJet->group, &gJetClass, param);
}

void Jet_Finish(EftTask *task) {
    Jet_Stop(task);
}

void Jet_Stop(EftTask *task) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->flags |= JET_STOPS;
    }
}

void Jet_SetPosDir(EftTask *task, EmitVec pos, EmitVec dir) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        Vec3_Copy(work->pos, &pos.x);
        Vec3_Copy(work->dir, &dir.x);
    }
}

void Jet_End(EftTask *task) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->flags |= JET_STOPS | JET_CLEAR;
    }
}

void Jet_SetPos(EftTask *task, EmitVec pos) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        Vec3_Copy(work->pos, &pos.x);
    }
}

/* Moves the jet and its parts at once. */
void Jet_MoveTo(EftTask *task, EmitVec pos) {
    JetWork *work;
    JetPart *part;
    EmitMtx mtx;
    EmitVec dir;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        Vec3_Copy(work->pos, &pos.x);
        Mtx_StoreIdentity(mtx.m);
        Mtx_ScaleDiagUniform(mtx.m, mtx.m, work->scale);
        for (part = work->first; part != NULL; part = part->next) {
            Vec3_Scale(&dir.x, work->dir, -1.0f);
            JetPart_SetQuad(part, mtx, *(EmitVec *)work->pos, dir, work->scale);
        }
    }
}

void Jet_SetDir(EftTask *task, EmitVec dir) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        Vec3_Copy(work->dir, &dir.x);
    }
}

void Jet_SetScale(EftTask *task, f32 scale) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        if (scale <= 0.0f) {
            scale = 0.0001f;
        }
        work->scale = scale;
    }
}

void Jet_SetTime(EftTask *task, f32 time) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->time = time * 30.0f;
    }
}

void Jet_SetTex(EftTask *task, JetTexSet *tex) {
    JetWork *work;

    if (gJet == NULL || task == NULL || tex == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->tex = tex;
    }
}

void Jet_UseTex(EftTask *task, JetTexSet *tex, s32 image, s32 clutOffset) {
    JetWork *work;

    if (gJet == NULL || task == NULL || tex == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->flags |= JET_OWN_TEX;
        work->clutOffset = clutOffset;
        work->texIdx[0] = image;
        work->tex = tex;
        work->texNum = 1;
    }
}

void Jet_SetDelay(EftTask *task, s32 delay) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->delay = delay;
    }
}

void Jet_SetRest(EftTask *task, s32 rest) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->rest = rest;
    }
}

s32 Jet_SetOneView(EftTask *task) {
    JetWork *work;

    if (gJet == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & JET_READY)) {
        return 0;
    }
    work->flags |= JET_ONE_VIEW;
    return 1;
}

s32 Jet_IsReady(EftTask *task) {
    JetWork *work;

    if (gJet == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & JET_READY)) {
        return 0;
    }
    return 1;
}

void Jet_SetStay(EftTask *task, u8 isOn) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        if (isOn) {
            work->flags |= JET_STAY;
        } else {
            work->flags &= ~JET_STAY;
        }
    }
}

void Jet_SetKind(EftTask *task, s32 kind) {
    JetWork *work;

    if (gJet == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & JET_READY)) {
        work->kind = kind;
    }
}

void Jet_CopyDesc(JetDesc *out, JetDesc *in) {
    s32 i;

    memset(out, 0, sizeof(JetDesc));
    for (i = 0; i < 3; i++) {
        out->size[i] = in->size[i];
        out->sizeRange[i] = in->sizeRange[i];
        out->speed[i] = in->speed[i];
        out->speedRange[i] = in->speedRange[i];
    }
    out->unk0 = 1;
    out->fadeInTo = in->fadeInTo;
    out->fadeOutFrom = in->fadeOutFrom;
    out->midAt = in->midAt;
    out->x = in->x;
    out->xRange = in->xRange;
    out->y = in->y;
    out->yRange = in->yRange;
    out->z = in->z;
    out->zRange = in->zRange;
    out->angleX = in->angleX;
    out->angleXRange = in->angleXRange;
    out->angleY = in->angleY;
    out->angleYRange = in->angleYRange;
    out->angleZ = 0.0f;
    out->angleZRange = 1.0f;
    out->life = in->life;
    out->lifeRange = in->lifeRange;
    out->spread = in->spread;
    out->spreadRange = in->spreadRange;
    out->scale = in->scale;
    out->scaleRange = in->scaleRange;
    out->turn = in->turn;
    out->turnRange = in->turnRange;
    out->force = in->force;
    out->forceRange = in->forceRange;
    out->layer = in->layer;
    out->num = in->num;
    out->interval = in->interval;
    out->unkA8 = in->unkA8;
    out->texOrder = in->texOrder;
    out->keepColor = in->keepColor;
    out->mirrorMask = in->mirrorMask;
    out->texMask = in->texMask;
}
