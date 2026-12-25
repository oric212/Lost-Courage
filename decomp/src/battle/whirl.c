#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * The second kind of emitters: like those of emitter.c, but size, density and turning of the whole change while it runs.
 */

#define DESC_ORBIT 0x4 /* the parts go around the point */
#define DESC_FOLLOW 0x4000 /* a new part starts where the old one was */

/* The base description and what changes while the emitter runs: at the start, after `midAt`, after `endAt`. */
typedef struct {
    EmitDesc base;
    f32 midAt; /* 0xA8: in seconds */
    f32 endAt;
    f32 stepMid; /* 0xB0 */
    f32 stepEnd;
    f32 size[3]; /* 0xB8 */
    f32 sizeRange[3];
    f32 turnX[3]; /* 0xD0: turns of the whole for each frame */
    f32 turnXRange[3];
    f32 turnY[3]; /* 0xE8 */
    f32 turnYRange[3];
    u8 unk100[0x28];
} WhirlDesc; /* 0x128 */

typedef struct {
    u8 unk0[0x110];
    EmitPart part[PART_MAX]; /* 0x110 */
    s32 cur; /* 0x7AF0 */
    EftGroup *group;
} WhirlSet; /* 0x7B00 */

typedef struct {
    EmitTexSet *tex;
    TexEntry image; /* 0x8 */
    TexEntry clut;
    u64 tex0; /* 0x28 */
    WhirlDesc *desc; /* 0x30 */
    EmitColor *color;
    EmitVec pos; /* 0x40 */
    EmitVec from;
    EmitVec to; /* 0x60 */
    EmitVec dir;
    f32 scale; /* 0x80 */
    f32 age;
    f32 size; /* 0x88 */
    f32 sizeStepA;
    f32 sizeStepB; /* 0x90 */
    f32 angleX;
    f32 turnXStepA;
    f32 turnXStepB;
    f32 angleY; /* 0xA0 */
    f32 turnYStepA;
    f32 turnYStepB;
    f32 turnX;
    f32 turnY; /* 0xB0 */
    f32 step;
    f32 stepStepA;
    f32 stepStepB;
    f32 time; /* 0xC0 */
    f32 length;
    f32 delay;
    f32 rest;
    s32 side; /* 0xD0 */
    f32 st[EMIT_FRAME_MAX][4];
    u8 texIdx; /* 0x1D4 */
    u8 frameNum;
    s32 flags; /* 0x1D8 */
    u8 kind;
    EmitPart *first; /* 0x1E0 */
    EmitPart *last;
} WhirlWork; /* 0x1F0 */

typedef struct {
    WhirlDesc *desc;
    EmitColor *color;
    EmitTexSet *tex;
    EmitVec pos; /* 0x10 */
    EmitVec from;
    EmitVec to; /* 0x30 */
    EmitVec unk40;
    f32 scale; /* 0x50 */
    f32 time; /* in seconds, 0: no end (guess) */
    s32 texIdx;
    s32 side;
} WhirlParam; /* 0x60 */

void WhirlSet_Init(EftTask *task, void *param);
void WhirlSet_Term(EftTask *task);
void WhirlSet_Update(EftTask *task);
void WhirlSet_Reset(EftTask *task);
void Whirl_Init(EftTask *task, void *param);
void Whirl_Term(EftTask *task);
void Whirl_Update(EftTask *task);
void Whirl_PostUpdate(EftTask *task);
void Whirl_Reset(EftTask *task);
void Whirl_Draw(EftTask *task);
s32 Whirl_FillPoint(WhirlWork *work);
void WhirlPart_PlaceAround(EmitPart *part, EmitDesc *desc, EmitMtx mtx, f32 pitchA, f32 pitchB, f32 yaw);
s32 Whirl_FillLine(WhirlWork *work);
void WhirlPart_PlaceOnLine(EmitPart *part, EmitDesc *desc, EmitVec pos, EmitVec dir, f32 scale, f32 yaw);
s32 Whirl_Fill(WhirlWork *work);
void WhirlPart_Init(EmitPart *part, EmitDesc *desc, EmitColor *color, u8 frameNum, u8 texIdx);
void WhirlPart_TurnPos(EmitPart *part, EmitMtx mtx, f32 turnX, f32 turnY);
void Whirl_DrawSprites(WhirlWork *work, s32 layer, u8 isWorld, u8 isRelative, u8 isMirrored, f32 offsetX, f32 offsetY);
void Whirl_DrawPointQuads(WhirlWork *work, s32 layer, u8 isOutward, u8 isMirrored, f32 offsetX, f32 offsetY);
void Whirl_DrawLineQuads(WhirlWork *work, s32 layer, u8 isMirrored, f32 offsetX, f32 offsetY);
void WhirlPart_Add(EmitPart **first, EmitPart **last, EmitPart *part);
void WhirlPart_Remove(EmitPart **first, EmitPart **last, EmitPart *part);
EmitPart *WhirlPart_GetFree(void);
void WhirlPart_SetLineQuad(EmitPart *part, EmitMtx mtx, EmitVec dir, EmitVec pos, f32 scale, f32 offsetX, f32 offsetY);
void WhirlPart_SetOutwardQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 angleX, f32 angleY, f32 offsetX,
                             f32 offsetY);
s32 WhirlPart_SetFlatQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 angleX, f32 angleY, f32 offsetX,
                             f32 offsetY);
void Whirl_SetFrames(WhirlWork *work, s32 rows, s32 cols);
void Whirl_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, u8 isFront, TexEntry *tex);
void Whirl_DrawSprite(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 moveX, s32 moveY, u32 width, u32 height, f32 s0,
                     f32 t0, f32 s1, f32 t1, f32 angle, s32 unk, u32 scale, f32 yaw, s32 context, s32 layer, u8 isFront,
                     u64 tex0);
void Whirl_AddSprite(u8 r, u8 g, u8 b, u8 a, s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, f32 s0, f32 t0,
                    f32 s1, f32 t1, s32 z, s32 order, s32 unk, s32 context, s32 layer, u64 tex0);
s32 Whirl_IsOffScreen(s32 x, s32 y, s32 z);
void Whirl_SetTex(WhirlWork *work, EmitTexSet *tex, s32 image, s32 clut);
void Whirl_SendTex(WhirlWork *work);
void Whirl_ClampColor(f32 *color, f32 min, f32 max);

EftClass gWhirlSetClass = { WhirlSet_Update, WhirlSet_Init, WhirlSet_Term, NULL, WhirlSet_Reset, NULL };
EftClass gWhirlClass = { Whirl_Update, Whirl_Init, Whirl_Term, Whirl_PostUpdate, Whirl_Reset, Whirl_Draw };
VuVec sWhirlScreenRatio = { 1.0f, 1.16666667f, 1.0f, 1.0f };

WhirlSet *gWhirl = NULL;

void WhirlSet_Init(EftTask *task, void *param) {
    gWhirl = EftHeap_Alloc(EftHeap_GetCur(), sizeof(WhirlSet));
    memset(gWhirl, 0, sizeof(WhirlSet));
    gWhirl->group = func_001F3048(task, EMIT_TASK_NUM, sizeof(WhirlWork));
}

void WhirlSet_Update(EftTask *task) {
}

void WhirlSet_Reset(EftTask *task) {
    memset(gWhirl->part, 0, sizeof(gWhirl->part));
    gWhirl->cur = 0;
}

void WhirlSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gWhirl);
    gWhirl = NULL;
}

void Whirl_Init(EftTask *task, void *arg) {
    WhirlWork *work = task->work;
    WhirlParam *param = arg;
    VuVec frames;
    VuVec to;

    memset(work, 0, sizeof(WhirlWork));
    if (param->pos.w != 1.0f) {
        param->pos.w = 1.0f;
    }
    work->desc = param->desc;
    work->color = param->color;
    Whirl_SetTex(work, param->tex, param->texIdx, param->texIdx);
    work->side = param->side;
    work->pos = param->pos;
    work->from = param->from;
    work->to = param->from;
    Vec3_Sub(&work->dir.x, &param->to.x, &param->from.x);
    work->time = param->time * 30.0f;
    frames[0] = param->desc->midAt * 30.0f;
    frames[1] = (param->desc->endAt - param->desc->midAt) * 30.0f;
    work->size = Rand_FloatRange(param->desc->size[0], param->desc->size[0] + param->desc->sizeRange[0]);
    to[0] = Rand_FloatRange(param->desc->size[1], param->desc->size[1] + param->desc->sizeRange[1]);
    to[1] = Rand_FloatRange(param->desc->size[2], param->desc->size[2] + param->desc->sizeRange[2]);
    work->sizeStepA = (to[0] - work->size) / frames[0];
    work->sizeStepB = (to[1] - to[0]) / frames[1];
    work->scale = param->scale;
    work->turnX = Rand_FloatRange(param->desc->turnX[0], param->desc->turnX[0] + param->desc->turnXRange[0]) * TWO_PI;
    to[0] = Rand_FloatRange(param->desc->turnX[1], param->desc->turnX[1] + param->desc->turnXRange[1]) * TWO_PI;
    to[1] = Rand_FloatRange(param->desc->turnX[2], param->desc->turnX[2] + param->desc->turnXRange[2]) * TWO_PI;
    work->turnXStepA = (to[0] - work->turnX) / frames[0];
    work->turnXStepB = (to[1] - to[0]) / frames[1];
    work->turnY = Rand_FloatRange(param->desc->turnY[0], param->desc->turnY[0] + param->desc->turnYRange[0]) * TWO_PI;
    to[0] = Rand_FloatRange(param->desc->turnY[1], param->desc->turnY[1] + param->desc->turnYRange[1]) * TWO_PI;
    to[1] = Rand_FloatRange(param->desc->turnY[2], param->desc->turnY[2] + param->desc->turnYRange[2]) * TWO_PI;
    work->turnYStepA = (to[0] - work->turnY) / frames[0];
    work->turnYStepB = (to[1] - to[0]) / frames[1];
    work->step = param->desc->base.step;
    work->stepStepA = (param->desc->stepMid - work->step) / frames[0];
    work->stepStepB = (param->desc->stepEnd - param->desc->stepMid) / frames[1];
    work->delay = 0.0f;
    work->rest = 0.0f;
    work->texIdx = param->texIdx;
    work->flags |= EMIT_READY;
    work->first = NULL;
    work->last = NULL;
    Whirl_SetFrames(work, param->desc->base.rows, param->desc->base.cols);
    work->frameNum = param->desc->base.rows * param->desc->base.cols;
}

void Whirl_Update(EftTask *task) {
    WhirlWork *work = task->work;
    WhirlDesc *desc = work->desc;
    EmitPart *part;
    EmitMtx mtx;
    f32 rate = 0.0f;

    memset(&mtx, 0, sizeof(EmitMtx));
    if (BtlScene_IsEffectStopped(work->side, work->kind)) {
        return;
    }
    Mtx_StoreIdentity(mtx.m);
    if (work->delay > 0.0f) {
        work->delay -= 1.0f;
        return;
    }
    Vec3_Sub(&work->dir.x, &work->to.x, &work->from.x);
    work->length = Vec3_Length(&work->dir.x);
    Vec3_Normalize(&work->dir.x, &work->dir.x);
    if (work->age >= 0.0f && work->age < desc->midAt * 30.0f) {
        work->size += work->sizeStepA;
        work->turnX += work->turnXStepA;
        work->turnY += work->turnYStepA;
        work->step += work->stepStepA;
    }
    if (work->age >= desc->midAt * 30.0f && work->age < desc->endAt * 30.0f) {
        work->size += work->sizeStepB;
        work->turnX += work->turnXStepB;
        work->turnY += work->turnYStepB;
        work->step += work->stepStepB;
    }
    work->angleX += work->turnX;
    work->angleY += work->turnY;
    if (work->age < desc->endAt * 30.0f) {
        work->age += 1.0f;
    }
    if (!(work->flags & EMIT_STOPS)) {
        Whirl_Fill(work);
    } else {
        if (work->rest > 0.0f) {
            Whirl_Fill(work);
        } else {
            work->flags |= EMIT_ENDS;
        }
        work->rest -= 1.0f;
    }
    part = work->first;
    if (part != NULL) {
        for (;;) {
        if (part->delay >= 0.0f) {
            part->delay -= 1.0f;
            part = part->next;
            if (part == NULL) {
                break;
            }
            continue;
        }
        if (!(part->flags & PART_USED)) {
            if (work->flags & EMIT_ENDS) {
                part->flags = 0;
                WhirlPart_Remove(&work->first, &work->last, part);
            }
        }
        rate = part->age / part->life;
        if (part->flags & PART_USED) {
            if (rate < desc->base.fadeInTo) {
                part->flags |= PART_FADES_IN;
            } else {
                part->flags &= ~PART_FADES_IN;
            }
            if (rate >= desc->base.fadeOutFrom && rate < 1.0f) {
                part->flags |= PART_FADES_OUT;
            }
            if (rate >= desc->base.growAt) {
                part->flags &= ~PART_GROWS_A;
                part->flags |= PART_GROWS_B;
            }
        }
        if (part->flags & PART_FADES_IN) {
            part->color[3] += part->fadeIn;
        }
        if (part->flags & PART_FADES_OUT) {
            part->color[3] -= part->fadeOut;
        }
        if (!(part->flags & PART_KEEPS_COLOR)) {
            Vec3_Add(part->color, part->color, part->colorStep);
        }
        Whirl_ClampColor(part->color, 0.0f, 255.0f);
        if (part->flags & PART_GROWS_A) {
            part->width += part->widthStepA;
            part->height += part->heightStepA;
        }
        if (part->flags & PART_GROWS_B) {
            part->width += part->widthStepB;
            part->height += part->heightStepB;
        }
        part->angle += part->turn;
        part->angle = Mathf_WrapAngle(part->angle);
        if (desc->base.flags & DESC_POINT) {
            if (desc->base.flags & DESC_OUTWARD) {
                WhirlPart_SetOutwardQuad(part, mtx, work->pos, work->size * work->scale, work->angleX, work->angleY,
                                        desc->base.offsetX, desc->base.offsetY);
            }
            if (desc->base.flags & DESC_ORBIT) {
                WhirlPart_TurnPos(part, mtx, work->turnX, work->turnY);
            }
        }
        if (desc->base.flags & DESC_LINE) {
            if (desc->base.flags & DESC_LINE_QUAD) {
                WhirlPart_SetLineQuad(part, mtx, work->dir, work->pos, work->size * work->scale, desc->base.offsetX, desc->base.offsetY);
            }
        }
        if ((s32)part->age % desc->base.frameTime == 0) {
            part->frame++;
        }
        if (part->frame >= work->frameNum) {
            part->frame = 0;
        }
        part->age += 1.0f;
        if (part->age >= part->life) {
            if (part->flags & PART_USED) {
                part->flags &= ~PART_USED;
            }
        }
        part = part->next;        if (part == NULL) {
            break;
        }
    }
    }
    if (!(work->flags & EMIT_STOPS) && work->time > 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->time = 0.0f;
            work->flags |= EMIT_STOPS;
        }
    }
    if (work->flags & EMIT_CLEAR) {
        for (part = work->first; part != NULL; part = part->next) {
            part->flags = 0;
            WhirlPart_Remove(&work->first, &work->last, part);
        }
    }
    if (work->first == NULL && (work->flags & EMIT_ENDS)) {
        work->flags = 0;
        func_001F3638(task);
    }
}

void Whirl_PostUpdate(EftTask *task) {
    Whirl_SendTex(task->work);
}

void Whirl_Draw(EftTask *task) {
    WhirlWork *work = task->work;
    EmitDesc *desc = &work->desc->base;

    if (BtlScene_IsEffectHidden(work->side, work->kind)) {
        return;
    }
    if (desc->flags & DESC_POINT) {
        if (desc->flags & (DESC_OUTWARD | DESC_FLAT)) {
            Whirl_DrawPointQuads(work, !(desc->flags & DESC_LAYER0), (desc->flags & DESC_OUTWARD) != 0,
                                (desc->flags & DESC_MIRROR) != 0, desc->offsetX, desc->offsetY);
        } else {
            Whirl_DrawSprites(work, !(desc->flags & DESC_LAYER0), 0, 1, (desc->flags & DESC_MIRROR) != 0, desc->offsetX,
                             desc->offsetY);
        }
    }
    if (desc->flags & DESC_LINE) {
        if (desc->flags & DESC_LINE_QUAD) {
            Whirl_DrawLineQuads(work, !(desc->flags & DESC_LAYER0), (desc->flags & DESC_MIRROR) != 0, desc->offsetX,
                                desc->offsetY);
        } else {
            Whirl_DrawSprites(work, !(desc->flags & DESC_LAYER0), 1, 0, (desc->flags & DESC_MIRROR) != 0, desc->offsetX,
                             desc->offsetY);
        }
    }
}

void Whirl_Reset(EftTask *task) {
    WhirlWork *work = task->work;
    EmitPart *part;

    for (part = work->first; part != NULL; part = part->next) {
        WhirlPart_Remove(&work->first, &work->last, part);
    }
    work->flags = 0;
    func_001F3638(task);
}

void Whirl_Term(EftTask *task) {
}

s32 Whirl_FillPoint(WhirlWork *work) {
    EmitDesc *desc = &work->desc->base;
    EmitColor *color = work->color;
    EmitPart *cur;
    EmitPart *part;
    s32 num = 0;
    EmitMtx mtx;
    f32 step;
    f32 pitchA;
    f32 pitchB;
    s32 i;
    s32 j;

    memset(&mtx, 0, sizeof(EmitMtx));
    Mtx_StoreIdentity(mtx.m);
    step = TWO_PI / work->step;
    cur = work->first;
    for (i = 0; i < (s32)work->step; i++) {
        pitchA = Mathf_WrapAngle(step * i + Rand_FloatRange(desc->pitchA, desc->pitchA + desc->pitchARange) * PI);
        for (j = 0; j < (s32)work->step; j++) {
            pitchB = Mathf_WrapAngle(step * j + Rand_FloatRange(desc->pitchB, desc->pitchB + desc->pitchBRange) * PI);
            if (cur != NULL) {
                part = cur;
                if (cur->flags & PART_USED) {
                    cur = cur->next;
                    continue;
                }
            } else {
                part = WhirlPart_GetFree();
                if (part == NULL) {
                    continue;
                }
                WhirlPart_Add(&work->first, &work->last, part);
                cur = part;
            }
            WhirlPart_Init(part, desc, color, work->frameNum, work->texIdx);
            WhirlPart_PlaceAround(part, desc, mtx, pitchA, pitchB, desc->yaw * num);
            num++;
            part->flags |= PART_USED | PART_GROWS_A;
            cur = cur->next;
        }
    }
    while (cur != NULL) {
        if (!(cur->flags & PART_USED)) {
            cur->flags = 0;
            WhirlPart_Remove(&work->first, &work->last, cur);
        }
        cur = cur->next;
    }
    return 1;
}

void WhirlPart_PlaceAround(EmitPart *part, EmitDesc *desc, EmitMtx mtx, f32 pitchA, f32 pitchB, f32 yaw) {
    f32 dist = desc->distMin + Rand_FloatRange(desc->dist, desc->dist + desc->distRange);

    part->pos[0] = sinf(pitchB) * dist;
    part->pos[1] = 0.0f;
    part->pos[2] = cosf(pitchB) * dist;
    part->pos[3] = 1.0f;
    Mtx_RotateX(mtx.m, mtx.m, pitchA);
    Mtx_MulVec4(part->pos, mtx.m, part->pos);
    Vec3_Normalize(part->dir, part->pos);
    part->yaw = Mathf_WrapAngle(yaw * TWO_PI);
}

s32 Whirl_FillLine(WhirlWork *work) {
    EmitDesc *desc = &work->desc->base;
    EmitColor *color = work->color;
    f32 num = work->length / work->step;
    EmitPart *cur = work->first;
    EmitPart *part;
    EmitVec pos;
    VuVec shift;
    VuVec along;
    s32 i;

    if (num < 1.0f) {
        return 0;
    }
    for (i = 0; i < (s32)num; i++) {
        Vec3_Scale(along, &work->dir.x, work->step * i);
        Vec3_Scale(shift, &work->dir.x, Rand_FloatRange(desc->shiftMin, desc->shiftMax));
        Vec3_Add(along, along, shift);
        Vec3_Add(&pos.x, &work->from.x, along);
        if (cur == NULL) {
            part = WhirlPart_GetFree();
            if (part == NULL) {
                break;
            }
            WhirlPart_Add(&work->first, &work->last, part);
            cur = part;
        } else {
            if (cur->flags & PART_USED) {
                cur = cur->next;
                continue;
            }
            if (desc->flags & DESC_FOLLOW) {
                Vec4_Copy(&pos.x, cur->pos);
            }
            part = cur;
        }
        WhirlPart_Init(part, desc, color, work->frameNum, work->texIdx);
        WhirlPart_PlaceOnLine(part, desc, pos, work->dir, work->size * work->scale, desc->yaw * i);
        part->flags |= PART_USED | PART_GROWS_A;
        cur = cur->next;
    }
    while (cur != NULL) {
        if (!(cur->flags & PART_USED)) {
            cur->flags = 0;
            WhirlPart_Remove(&work->first, &work->last, cur);
        }
        cur = cur->next;
    }
    return 1;
}

void WhirlPart_PlaceOnLine(EmitPart *part, EmitDesc *desc, EmitVec pos, EmitVec dir, f32 scale, f32 yaw) {
    f32 around = Mathf_WrapAngle(Rand_FloatRange(desc->around, desc->aroundMax) * TWO_PI);
    f32 dist = desc->distMin + Rand_FloatRange(desc->dist, desc->dist + desc->distRange);

    dist *= scale;
    part->pos[0] = 0.0f;
    part->pos[1] = sinf(Mathf_WrapAngle(around)) * dist;
    part->pos[2] = cosf(Mathf_WrapAngle(around)) * dist;
    part->pos[3] = 1.0f;
    *(EmitVec *)part->dir = dir;
    Vec4_Add(part->pos, part->pos, &pos.x);
    part->tilt = Mathf_WrapAngle(Rand_FloatRange(desc->tilt, desc->tilt + desc->tiltRange) * TWO_PI);
    part->yaw = Mathf_WrapAngle(yaw * TWO_PI);
}

s32 Whirl_Fill(WhirlWork *work) {
    if (work->desc->base.flags & DESC_POINT) {
        return Whirl_FillPoint(work);
    }
    return Whirl_FillLine(work);
}

void WhirlPart_Init(EmitPart *part, EmitDesc *desc, EmitColor *color, u8 frameNum, u8 texIdx) {
    s32 isOneWay;
    VuVec to;
    VuVec range;
    f32 alpha;

    Vec4_Set(part->pos, 0.0f, 0.0f, 0.0f, 1.0f);
    Vec4_Set(part->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    part->tex = texIdx;
    if (desc->flags & DESC_ANY_FRAME) {
        part->frame = Rand_IntRange(0, frameNum);
    } else {
        part->frame = 0;
    }
    part->flags = 0;
    isOneWay = 1;
    part->life = Rand_FloatRange(desc->life, desc->life + desc->lifeRange);
    part->age = 0.0f;
    part->delay = Rand_FloatRange(desc->delay, desc->delay + desc->delayRange);
    part->angle = Rand_FloatRange(desc->angle, desc->angle + desc->angleRange) * PI;
    part->turn = Rand_FloatRange(desc->turn, desc->turn + desc->turnRange) * PI;
    if (desc->turn < 0.0f && desc->turn + desc->turnRange > 0.0f) {
        isOneWay = 0;
    }
    if (desc->turn > 0.0f && desc->turn + desc->turnRange < 0.0f) {
        isOneWay = 0;
    }
    if (isOneWay && (desc->flags & DESC_ANY_TURN)) {
        if (!(Rand_IntRange(0, 0x400) & 1)) {
            part->turn = -part->turn;
        }
    }
    range[0] = Rand_FloatRange(0.0f, desc->widthRange[0]);
    range[1] = Rand_FloatRange(0.0f, desc->widthRange[1]);
    range[2] = Rand_FloatRange(0.0f, desc->widthRange[2]);
    to[0] = desc->width[0] + range[0];
    to[1] = desc->width[1] + range[1];
    to[2] = desc->width[2] + range[2];
    part->widthStepA = (to[1] - to[0]) / part->life * desc->growAt;
    part->widthStepB = (to[2] - to[1]) / part->life * (1.0f - desc->growAt);
    part->width = to[0];
    to[0] = desc->height[0] + range[0];
    to[1] = desc->height[1] + range[1];
    to[2] = desc->height[2] + range[2];
    part->heightStepA = (to[1] - to[0]) / part->life * desc->growAt;
    part->heightStepB = (to[2] - to[1]) / part->life * (1.0f - desc->growAt);
    part->height = to[0];
    part->color[0] = Rand_FloatRange(color->from[0], color->from[0] + color->fromRange[0]);
    part->color[1] = Rand_FloatRange(color->from[1], color->from[1] + color->fromRange[1]);
    part->color[2] = Rand_FloatRange(color->from[2], color->from[2] + color->fromRange[2]);
    part->color[3] = 0.0f;
    to[0] = Rand_FloatRange(color->to[0], color->to[0] + color->toRange[0]);
    to[1] = Rand_FloatRange(color->to[1], color->to[1] + color->toRange[1]);
    to[2] = Rand_FloatRange(color->to[2], color->to[2] + color->toRange[2]);
    to[3] = 0.0f;
    Whirl_ClampColor(part->color, 0.0f, 255.0f);
    Whirl_ClampColor(to, 0.0f, 255.0f);
    Vec3_Sub(part->colorStep, to, part->color);
    Vec3_Div(part->colorStep, part->colorStep, part->life);
    Vec3_Scale(part->colorStep, part->colorStep, 1.0f);
    alpha = Rand_FloatRange(color->from[3], color->from[3] + color->fromRange[3]);
    if (alpha > 255.0f) {
        alpha = 255.0f;
    }
    part->fadeIn = alpha / (part->life * desc->fadeInTo);
    part->fadeOut = alpha / (part->life * (1.0f - desc->fadeOutFrom));
    if (desc->flags & DESC_KEEP_COLOR) {
        part->flags |= PART_KEEPS_COLOR;
    }
    if (desc->flags & DESC_MAY_KEEP_COLOR) {
        if (!(rand() & 1)) {
            part->flags |= PART_KEEPS_COLOR;
        }
    }
}

void WhirlPart_TurnPos(EmitPart *part, EmitMtx mtx, f32 turnX, f32 turnY) {
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(turnX));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(turnY));
    Mtx_MulVec4(part->pos, mtx.m, part->pos);
}

static __inline__ void Whirl_Clear(void *out, s32 size) {
    memset(out, 0, size);
}

#ifdef NON_MATCHING
void Whirl_DrawSprites(WhirlWork *work, s32 layer, u8 isWorld, u8 isRelative, u8 isMirrored, f32 offsetX, f32 offsetY) {
    EmitPart *part;
    u8 isFront = 0;
    EmitVec pos;
    EmitSize size;
    VuVec st;
    f32 scale;

    Whirl_Clear(&pos, sizeof(pos));
    pos.w = 1.0f;
    Whirl_Clear(&size, sizeof(size));
    Whirl_Clear(st, sizeof(st));
    if (work->flags & EMIT_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    scale = work->size * work->scale;
    for (part = work->first; part != NULL; part = part->next) {
        if (isWorld) {
            pos.x = part->pos[0] + work->pos.x;
            pos.y = part->pos[1] + work->pos.y;
            pos.z = part->pos[2] + work->pos.z;
            if (!isRelative) {
                pos.x = part->pos[0];
                pos.y = part->pos[1];
                pos.z = part->pos[2];
            }
        } else {
            pos.x = part->pos[0] * scale + work->pos.x;
            pos.y = part->pos[1] * scale + work->pos.y;
            pos.z = part->pos[2] * scale + work->pos.z;
        }
        if (part->turn < 0.0f && isMirrored) {
            st[0] = work->st[part->frame][2];
            st[1] = work->st[part->frame][3];
            st[2] = work->st[part->frame][0];
            st[3] = work->st[part->frame][1];
        } else {
            st[0] = work->st[part->frame][0];
            st[1] = work->st[part->frame][1];
            st[2] = work->st[part->frame][2];
            st[3] = work->st[part->frame][3];
        }
        size.width = part->width * scale * 10.0f;
        size.height = part->height * scale * 10.0f;
        Whirl_DrawSprite((u32)part->color[0], (u32)part->color[1], (u32)part->color[2], (u32)part->color[3],
                        pos.x, pos.y, pos.z, offsetX * size.width, offsetY * size.height, size.width, size.height, st[0],
                        st[1], st[2], st[3], part->angle, 0, 0x1000, part->yaw, 0, layer, isFront, work->tex0);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/whirl", Whirl_DrawSprites);
#endif

void Whirl_DrawPointQuads(WhirlWork *work, s32 layer, u8 isOutward, u8 isMirrored, f32 offsetX, f32 offsetY) {
    EmitPart *part;
    u8 isFront = 0;
    TexEntry *tex;
    EmitMtx view;
    EmitMtx mtx;
    EmitVec st[2];

    memset(&view, 0, sizeof(EmitMtx));
    memset(&mtx, 0, sizeof(EmitMtx));
    if (work->flags & EMIT_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    Mtx_StoreIdentity(mtx.m);
    tex = &work->tex->entry[work->texIdx];
    for (part = work->first; part != NULL; part = part->next) {
        if (!isOutward) {
            WhirlPart_SetFlatQuad(part, mtx, work->pos, work->size * work->scale, work->angleX, work->angleY, offsetX,
                                 offsetY);
        }
        if (part->turn < 0.0f && isMirrored) {
            st[0].x = work->st[part->frame][0];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][0];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][2];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][2];
            st[1].w = work->st[part->frame][3];
        } else {
            st[0].x = work->st[part->frame][2];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][2];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][0];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][0];
            st[1].w = work->st[part->frame][3];
        }
        func_0029D920(view.m);
        Whirl_DrawQuad(part->quad, view, st[0], st[1], *(EmitVec *)part->color, layer, isFront, tex);
    }
}

void Whirl_DrawLineQuads(WhirlWork *work, s32 layer, u8 isMirrored, f32 offsetX, f32 offsetY) {
    EmitPart *part;
    u8 isFront = 0;
    TexEntry *tex;
    EmitMtx view;
    EmitVec st[2];

    if (work->flags & EMIT_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    tex = &work->tex->entry[work->texIdx];
    for (part = work->first; part != NULL; part = part->next) {
        if (part->turn < 0.0f && isMirrored) {
            st[0].x = work->st[part->frame][0];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][0];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][2];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][2];
            st[1].w = work->st[part->frame][3];
        } else {
            st[0].x = work->st[part->frame][2];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][2];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][0];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][0];
            st[1].w = work->st[part->frame][3];
        }
        func_0029D920(view.m);
        Whirl_DrawQuad(part->quad, view, st[0], st[1], *(EmitVec *)part->color, layer, isFront, tex);
    }
}

void WhirlPart_Add(EmitPart **first, EmitPart **last, EmitPart *part) {
    if (*first == NULL) {
        *first = part;
        *last = part;
    } else {
        part->prev = *last;
        (*last)->next = part;
        *last = part;
    }
}

void WhirlPart_Remove(EmitPart **first, EmitPart **last, EmitPart *part) {
    EmitPart *prev;
    EmitPart *next;
    EmitPart *n = NULL;
    EmitPart *p = NULL;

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

EmitPart *WhirlPart_GetFree(void) {
    EmitPart *part;

    if (gWhirl->cur >= PART_MAX) {
        gWhirl->cur = 0;
    }
    part = &gWhirl->part[gWhirl->cur];
    do {
        gWhirl->cur++;
        if (part->flags == 0) {
            part->next = NULL;
            part->prev = NULL;
            return part;
        }
        part++;
    } while (gWhirl->cur < PART_MAX);
    gWhirl->cur = 0;
    return NULL;
}

void WhirlPart_SetLineQuad(EmitPart *part, EmitMtx mtx, EmitVec dir, EmitVec pos, f32 scale, f32 offsetX, f32 offsetY) {
    VuVec offset;
    VuVec size;
    f32 pitch;
    f32 yaw;
    s32 i;

    Vec4_Set(part->quad[0], -1.0f, -1.0f, 0.0f, 1.0f);
    Vec4_Set(part->quad[1], -1.0f, 1.0f, 0.0f, 1.0f);
    Vec4_Set(part->quad[2], 1.0f, -1.0f, 0.0f, 1.0f);
    Vec4_Set(part->quad[3], 1.0f, 1.0f, 0.0f, 1.0f);
    Vec4_Set(size, part->width * 0.5f, part->height * 0.5f, 1.0f, 1.0f);
    Vec4_Set(offset, size[0] * offsetX, size[1] * offsetY, 0.0f, 1.0f);
    Mtx_Translate(mtx.m, mtx.m, offset);
    Mtx_ScaleDiag(mtx.m, mtx.m, size);
    Mtx_ScaleDiagUniform(mtx.m, mtx.m, scale);
    Mtx_RotateZ(mtx.m, mtx.m, part->angle);
    Mtx_RotateX(mtx.m, mtx.m, part->tilt);
    Mtx_RotateZ(mtx.m, mtx.m, part->yaw);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(part->quad[i], mtx.m, part->quad[i]);
    }
    Mtx_StoreIdentity(mtx.m);
    Vec3_Scale(&dir.x, &dir.x, -1.0f);
    pitch = Mathf_WrapAngle(func_0030D610(-dir.y));
    yaw = Mathf_WrapAngle(atan2f(dir.x, dir.z));
    Mtx_RotateX(mtx.m, mtx.m, pitch);
    Mtx_RotateY(mtx.m, mtx.m, yaw);
    Mtx_Translate(mtx.m, mtx.m, part->pos);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(part->quad[i], mtx.m, part->quad[i]);
    }
}

void WhirlPart_SetOutwardQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 angleX, f32 angleY, f32 offsetX,
                             f32 offsetY) {
    f32 half = part->width * 0.5f;
    VuVec away;
    VuVec offset;
    f32 pitch;
    f32 yaw;

    Vec4_Set(offset, offsetX * half, offsetY * half, 0.0f, 1.0f);
    Vec3_Scale(away, part->pos, scale);
    Vec4_Set(part->quad[0], -half, -half, 0.0f, 1.0f);
    Vec4_Set(part->quad[1], -half, half, 0.0f, 1.0f);
    Vec4_Set(part->quad[2], half, -half, 0.0f, 1.0f);
    Vec4_Set(part->quad[3], half, half, 0.0f, 1.0f);
    Mtx_Translate(mtx.m, mtx.m, offset);
    Mtx_ScaleDiagUniform(mtx.m, mtx.m, scale);
    Mtx_RotateZ(mtx.m, mtx.m, Mathf_WrapAngle(part->angle + part->yaw));
    pitch = func_0030D610(-part->dir[1]);
    yaw = atan2f(part->dir[0], part->dir[2]);
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(pitch));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(yaw));
    Mtx_Translate(mtx.m, mtx.m, away);
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(angleX));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(angleY));
    Mtx_Translate(mtx.m, mtx.m, &pos.x);
    Mtx_MulVec4(part->quad[0], mtx.m, part->quad[0]);
    Mtx_MulVec4(part->quad[1], mtx.m, part->quad[1]);
    Mtx_MulVec4(part->quad[2], mtx.m, part->quad[2]);
    Mtx_MulVec4(part->quad[3], mtx.m, part->quad[3]);
}

s32 WhirlPart_SetFlatQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 angleX, f32 angleY, f32 offsetX,
                             f32 offsetY) {
    f32 half = part->width * 0.5f;
    VuVec away;
    VuVec world;
    VuVec offset;
    VuVec view;
    f32 pitch;
    f32 yaw;

    Vec4_Set(offset, offsetX * half, 0.0f, offsetY * half, 1.0f);
    Vec3_Scale(away, part->pos, scale);
    Vec3_Add(world, away, &pos.x);
    Vec3_Sub(view, world, D_00387A34->pos);
    Vec4_Set(part->quad[0], -half, 0.0f, -half, 1.0f);
    Vec4_Set(part->quad[1], -half, 0.0f, half, 1.0f);
    Vec4_Set(part->quad[2], half, 0.0f, -half, 1.0f);
    Vec4_Set(part->quad[3], half, 0.0f, half, 1.0f);
    Mtx_Translate(mtx.m, mtx.m, offset);
    Mtx_ScaleDiagUniform(mtx.m, mtx.m, scale);
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(part->angle + part->yaw));
    Mtx_RotateZ(mtx.m, mtx.m, Mathf_WrapAngle(atan2f(view[0], view[1])));
    pitch = func_0030D610(-part->dir[1]);
    yaw = atan2f(part->dir[0], part->dir[2]);
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(pitch));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(yaw));
    Mtx_Translate(mtx.m, mtx.m, away);
    Mtx_RotateX(mtx.m, mtx.m, Mathf_WrapAngle(angleX));
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(angleY));
    Mtx_Translate(mtx.m, mtx.m, &pos.x);
    Mtx_MulVec4(part->quad[0], mtx.m, part->quad[0]);
    Mtx_MulVec4(part->quad[1], mtx.m, part->quad[1]);
    Mtx_MulVec4(part->quad[2], mtx.m, part->quad[2]);
    Mtx_MulVec4(part->quad[3], mtx.m, part->quad[3]);
    return 1;
}

/* Where each picture lies in the file. */
void Whirl_SetFrames(WhirlWork *work, s32 rows, s32 cols) {
    f32 size[2];
    s32 num;
    s32 i;
    s32 j;

    if (rows == 0 || cols == 0) {
        cols = 1;
        rows = 1;
    }
    if (rows * cols >= EMIT_FRAME_MAX) {
        cols = EMIT_FRAME_MAX;
        rows = EMIT_FRAME_MAX;
    }
    size[0] = 1.0f / rows;
    size[1] = 1.0f / cols;
    num = 0;
    for (i = 0; i < cols; i++) {
        for (j = 0; j < rows; j++) {
            work->st[num][0] = size[1] * i;
            work->st[num][1] = size[0] * j;
            work->st[num][2] = size[1] * i + size[1];
            work->st[num][3] = size[0] * j + size[0];
            num++;
        }
    }
}

void Whirl_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, u8 isFront, TexEntry *tex) {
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
        PolyVtx_Draw(&poly, mtx.m, layer, 1, 0, 0, tex->tex0, z);
    } else {
        PolyVtx_DrawFixedZ(&poly, mtx.m, tex, layer, ORDER_Z_MAX);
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
        PolyVtx_Draw(&poly, mtx.m, layer, 1, 0, 0, tex->tex0, z);
    } else {
        PolyVtx_DrawFixedZ(&poly, mtx.m, tex, layer, ORDER_Z_MAX);
    }
}

#define PROJECT_POINT ((s32 (*)(s32 *, VuMtx, f32 *, s32))Mtx_ProjectPoint)

/* A picture that always faces the camera. */
void Whirl_DrawSprite(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 moveX, s32 moveY, u32 width, u32 height, f32 s0,
                     f32 t0, f32 s1, f32 t1, f32 angle, s32 unk, u32 scale, f32 yaw, s32 context, s32 layer, u8 isFront,
                     u64 tex0) {
    EmitPos center;
    EmitPos corner[4];
    VuVec pos;
    EmitCorner turned[4];
    VuMtx mtx;
    f32 camScale = D_00387A34->scale;
    u32 size;
    s32 dx;
    s32 dy;
    s32 i;

    Vec4_Set(pos, x, y, z, 1.0f);
    PROJECT_POINT((s32 *)&center, D_00387A34->toScreen, pos, 1);
    size = scale * camScale / center.w;
    width = (width * size) >> 12;
    height = (height * size) >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    if (angle > PI) {
        angle -= TWO_PI;
    } else if (angle < -PI) {
        angle += TWO_PI;
    }
    if (yaw > PI) {
        yaw -= TWO_PI;
    } else if (yaw < -PI) {
        yaw += TWO_PI;
    }
    Mtx_StoreIdentity(mtx);
    Mtx_RotateZ(mtx, mtx, angle);
    Mtx_RotateZ(mtx, mtx, yaw);
    if (moveX >= 0) {
        dx = (moveX * size) >> 12;
    } else {
        dx = -((-moveX * size) >> 12);
    }
    if (moveY >= 0) {
        dy = (moveY * size) >> 12;
    } else {
        dy = -((-moveY * size) >> 12);
    }
    corner[0].x = dx - width;
    corner[0].y = dy - height;
    corner[0].z = 0;
    corner[0].w = 1;
    corner[1].x = dx - width;
    corner[1].y = height + dy;
    corner[1].z = 0;
    corner[1].w = 1;
    corner[2].x = width + dx;
    corner[2].y = dy - height;
    corner[2].z = 0;
    corner[2].w = 1;
    corner[3].x = width + dx;
    corner[3].y = height + dy;
    corner[3].z = 0;
    corner[3].w = 1;
    for (i = 0; i < 4; i++) {
        turned[i].x = corner[i].x;
        turned[i].y = corner[i].y;
        turned[i].z = corner[i].z;
        turned[i].w = corner[i].w;
        Mtx_MulVec4(&turned[i].x, mtx, &turned[i].x);
        Vec3_Mul(&turned[i].x, &turned[i].x, sWhirlScreenRatio);
        corner[i].x = turned[i].x;
        corner[i].y = turned[i].y;
        corner[i].z = turned[i].z;
        corner[i].w = turned[i].w;
    }
    if (Whirl_IsOffScreen(center.x + corner[0].x, center.y + corner[0].y, center.z)) {
        return;
    }
    if (Whirl_IsOffScreen(center.x + corner[1].x, center.y + corner[1].y, center.z)) {
        return;
    }
    if (Whirl_IsOffScreen(center.x + corner[2].x, center.y + corner[2].y, center.z)) {
        return;
    }
    if (Whirl_IsOffScreen(center.x + corner[3].x, center.y + corner[3].y, center.z)) {
        return;
    }
    if (isFront) {
        center.z = ORDER_Z_MAX;
    }
    Whirl_AddSprite(r, g, b, a, center.x + corner[0].x, center.y + corner[0].y, center.x + corner[1].x,
                   center.y + corner[1].y, center.x + corner[2].x, center.y + corner[2].y, center.x + corner[3].x,
                   center.y + corner[3].y, s0, t0, s1, t1, center.z, center.z >> 8, unk, context, layer, tex0);
}

void Whirl_AddSprite(u8 r, u8 g, u8 b, u8 a, s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, f32 s0, f32 t0,
                    f32 s1, f32 t1, s32 z, s32 order, s32 unk, s32 context, s32 layer, u64 tex0) {
    PacketSprite *sprite = (PacketSprite *)gPacketCur;
    void *start;
    u64 *gif;
    PacketReg *reg;
    s32 isBlend;

    gPacketCur += sizeof(PacketSprite);
    order = z >> 8;
    z = order << 8;
    Emit_SetHead(sprite, context, tex0);
    sprite->r = r;
    sprite->g = g;
    sprite->b = b;
    sprite->a = a;
    sprite->q = 1.0f;
    sprite->vtx[0].s = s0;
    sprite->vtx[0].t = t0;
    sprite->vtx[1].s = s0;
    sprite->vtx[1].t = t1;
    sprite->vtx[2].s = s1;
    sprite->vtx[2].t = t0;
    sprite->vtx[3].s = s1;
    sprite->vtx[3].t = t1;
    sprite->vtx[0].x = x0;
    sprite->vtx[0].y = y0;
    sprite->vtx[0].z = z;
    sprite->vtx[0].f = 0xFF;
    sprite->vtx[1].x = x1;
    sprite->vtx[1].y = y1;
    sprite->vtx[1].z = z;
    sprite->vtx[1].f = 0xFF;
    sprite->vtx[2].x = x2;
    sprite->vtx[2].y = y2;
    sprite->vtx[2].z = z;
    sprite->vtx[2].f = 0xFF;
    sprite->vtx[3].x = x3;
    sprite->vtx[3].y = y3;
    sprite->vtx[3].z = z;
    sprite->vtx[3].f = 0xFF;
    start = gPacketCur;
    gPacketCur += sizeof(PacketReg);
    gif = (u64 *)start + 2;
    reg = start;
    reg->tag = PACKET_TAG(2);
    gif[0] = PACKET_GIF_REG;
    reg->gifRegs = 0xE;
    reg->reg = 0x42;
    switch (layer) {
    case 2:
        reg->value = 0x42;
        layer = 1;
        isBlend = 1;
        Packet_Add(start, (order << 8) >> 8, 1);
        break;
    case 3:
        reg->value = 0x49;
        layer = 1;
        isBlend = 1;
        Packet_Add(start, (order << 8) >> 8, 1);
        break;
    default:
        isBlend = 0;
        break;
    }
    Packet_Add(sprite, (order << 8) >> 8, layer);
    if (isBlend) {
        ADD_REG(reg, 0x48, 0x42, (order << 8) >> 8, 1);
    }
}

s32 Whirl_IsOffScreen(s32 x, s32 y, s32 z) {
    if (z <= 0) {
        return 1;
    }
    if (x > 0xFFEF) {
        return 1;
    }
    if (x <= 0) {
        return 1;
    }
    if (y > 0xFFEF) {
        return 1;
    }
    if (y <= 0) {
        return 1;
    }
    return 0;
}

void Whirl_SetTex(WhirlWork *work, EmitTexSet *tex, s32 image, s32 clut) {
    work->texIdx = clut;
    work->tex = tex;
    work->image = ((TexEntry *)tex)[image];
    work->clut = ((TexEntry *)tex)[clut];
}

void Whirl_SendTex(WhirlWork *work) {
    s32 bit;

    if (work->tex == NULL) {
        return;
    }
    bit = 1;
    if (!(work->tex->isSent & (bit << work->texIdx))) {
        work->tex0 = func_001F3918(&work->image, 1, 0);
        work->tex0 |= func_001F39D8(&work->clut) << 37;
        work->tex->entry[work->texIdx].tex0 = work->tex0;
        work->tex->isSent |= bit << work->texIdx;
    } else {
        work->tex0 = work->tex->entry[work->texIdx].tex0;
    }
}

void Whirl_ClampColor(f32 *color, f32 min, f32 max) {
    Vec4_Set(color, max < color[0] ? max : color[0], max < color[1] ? max : color[1], max < color[2] ? max : color[2],
             max < color[3] ? max : color[3]);
    Vec4_Set(color, color[0] < min ? min : color[0], color[1] < min ? min : color[1], color[2] < min ? min : color[2],
             color[3] < min ? min : color[3]);
}

EftTask *Whirl_Start(WhirlDesc *desc, EmitColor *color, EmitTexSet *tex, EmitVec pos, EmitVec from, EmitVec to, f32 scale,
                    f32 time, s32 texIdx) {
    WhirlParam param;

    memset(&param, 0, sizeof(WhirlParam));
    if (gWhirl == NULL) {
        return NULL;
    }
    param.desc = desc;
    param.color = color;
    param.tex = tex;
    param.pos = pos;
    param.from = from;
    param.to = to;
    param.scale = scale;
    param.time = time;
    param.texIdx = texIdx;
    return func_001F3398(gWhirl->group, &gWhirlClass, &param);
}

EftTask *Whirl_Create(WhirlParam *param) {
    if (gWhirl == NULL) {
        return NULL;
    }
    return func_001F3398(gWhirl->group, &gWhirlClass, param);
}

/* Sends out no more; what is there runs on. */
void Whirl_Stop(EftTask *task) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->flags |= EMIT_STOPS;
    }
}

void Whirl_End(EftTask *task) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->flags |= EMIT_ENDS | EMIT_CLEAR;
    }
}

void Whirl_SetPos(EftTask *task, EmitVec pos) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    if (work->flags & EMIT_READY) {
        if (pos.w != 1.0f) {
            pos.w = 1.0f;
        }
        work->pos = pos;
    }
}

/* Sets the point, or the end of the line, and brings the parts there at once. */
void Whirl_MoveTo(EftTask *task, EmitVec pos) {
    WhirlWork *work;
    EmitDesc *desc;
    EmitPart *part;
    EmitMtx mtx;
    f32 num;
    s32 i;

    memset(&mtx, 0, sizeof(EmitMtx));
    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL || !(work->flags & EMIT_READY)) {
        return;
    }
    desc = &work->desc->base;
    Mtx_StoreIdentity(mtx.m);
    if (pos.w != 1.0f) {
        pos.w = 1.0f;
    }
    if (desc->flags & DESC_POINT) {
        work->pos = pos;
        for (part = work->first; part != NULL; part = part->next) {
            if (desc->flags & DESC_OUTWARD) {
                WhirlPart_SetOutwardQuad(part, mtx, work->pos, work->size * work->scale, work->angleX, work->angleY, desc->offsetX, desc->offsetY);
            }
        }
    }
    if (desc->flags & DESC_LINE) {
        work->to = pos;
        Vec3_Sub(&work->dir.x, &work->to.x, &work->from.x);
        work->length = Vec3_Length(&work->dir.x);
        Vec3_Normalize(&work->dir.x, &work->dir.x);
        num = work->length / work->step;
        if (num < 1.0f) {
            return;
        }
        part = work->first;
        if (part == NULL) {
            return;
        }
        for (i = 0; i < (s32)num; i++) {
            part = part->next;
            if (part == NULL) {
                return;
            }
        }
        while (part != NULL) {
            part->flags = 0;
            WhirlPart_Remove(&work->first, &work->last, part);
            part = part->next;
        }
    }
}

void Whirl_SetFrom(EftTask *task, EmitVec pos) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    if (pos.w != 1.0f) {
        pos.w = 1.0f;
    }
    if (work->flags & EMIT_READY) {
        work->from = pos;
    }
}

void Whirl_SetTo(EftTask *task, EmitVec pos) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    if (pos.w != 1.0f) {
        pos.w = 1.0f;
    }
    if (work->flags & EMIT_READY) {
        work->to = pos;
    }
}

void Whirl_SetDir(EftTask *task, EmitVec dir) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->dir = dir;
    }
}

void Whirl_SetScale(EftTask *task, f32 scale) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->scale = scale;
    }
}

void Whirl_SetTime(EftTask *task, f32 time) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->time = time * 30.0f;
    }
}

void Whirl_ChangeTex(EftTask *task, EmitTexSet *tex, s32 image, s32 clut) {
    WhirlWork *work;

    if (gWhirl != NULL && task != NULL) {
        work = task->work;
        if (work != NULL && (work->flags & EMIT_READY)) {
            Whirl_SetTex(work, tex, image, clut);
        }
    }
}

void Whirl_SetDelay(EftTask *task, s32 delay) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->delay = delay;
    }
}

void Whirl_SetRest(EftTask *task, s32 rest) {
    WhirlWork *work;

    if (gWhirl == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->rest = rest;
    }
}

s32 Whirl_SetOneView(EftTask *task) {
    WhirlWork *work;

    if (gWhirl == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & EMIT_READY)) {
        return 0;
    }
    work->flags |= EMIT_ONE_VIEW;
    return 1;
}

s32 Whirl_SetKind(EftTask *task, s32 kind) {
    WhirlWork *work;

    if (gWhirl == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & EMIT_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}

s32 Whirl_IsReady(EftTask *task) {
    WhirlWork *work;

    if (gWhirl == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & EMIT_READY)) {
        return 0;
    }
    return 1;
}

/* A description for this kind from one for emitter.c: nothing changes. */
WhirlDesc Whirl_MakeDesc(EmitDesc *base) {
    WhirlDesc desc;

    memset(&desc, 0, sizeof(WhirlDesc));
    desc.base = *base;
    desc.midAt = 1.0f;
    desc.endAt = 2.0f;
    desc.stepMid = base->step;
    desc.stepEnd = base->step;
    desc.size[0] = 1.0f;
    desc.size[1] = 1.0f;
    desc.size[2] = 1.0f;
    return desc;
}
