#include "common.h"
#include "battle/battle_scene.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/lib.h"

/*
 * Comets: parts that fly away from a place, each with a tail of points that follow its way. Built like the swarms
 * (swarm.c). Used by the shots, ShotFx_Update4.
 */

#define COMET_MAX 10
#define COMET_PART_MAX 200 /* heads and points of tails */
#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define SPRITE_MAX 0xFFEF
#define SPRITE_Z_FRONT 0xFFFFFF
#define SCREEN_MAX 0xFFF0

/* CometPart.flags */
#define PART_ON 0x1
#define PART_FULL 0x2 /* the colour is there */
#define PART_FADES 0x4
#define PART_LATE 0x8 /* goes to its last sizes */

/* CometWork.flags */
#define COMET_READY 0x1
#define COMET_STOPS 0x2
#define COMET_OVER 0x4
#define COMET_ENDLESS 0x8
#define COMET_ONE_VIEW 0x10
#define COMET_CLIPS 0x20 /* cut at the borders of the view */

#define WRAP_ANGLE_AT(x) \
    if ((x) >= PI) { \
        (x) -= TWO_PI; \
    } else if ((x) <= -PI) { \
        (x) += TWO_PI; \
    }

/* The change in each picture that leads to `to` (times the size) in `time` pictures. */
#define STEP_TO(out, to, cur, time) \
    { \
        value = to; \
        value *= param->size; \
        out = (value - (cur)) / (time); \
    }

typedef struct CometPart {
    s32 flags;
    u8 unk4;
    u8 layer;
    u8 tailNum;
    f32 age; /* 0x8 */
    f32 life;
    f32 lateFrom; /* 0x10: when it begins to go to its last sizes */
    f32 fadeFrom;
    f32 speed; /* 0x18 */
    f32 speedStep;
    f32 width; /* 0x20 */
    f32 widthStep;
    f32 length;
    f32 lengthStep;
    f32 angle; /* 0x30: of the swirl */
    f32 angleStep;
    f32 swirl;
    VuVec move; /* 0x40: how far it flew */
    VuVec pos;
    VuVec dir; /* 0x60 */
    VuVec color;
    VuVec colorStep; /* 0x80 */
    VuVec bend;
    VuMtx mtx; /* 0xA0 */
    struct CometPart *next; /* 0xE0 */
    struct CometPart *prev;
    struct CometPart *tailFirst;
    struct CometPart *tailLast;
    struct CometPart *tailNext; /* 0xF0: for a point of a tail */
    struct CometPart *tailPrev;
} CometPart; /* 0x100 */

typedef struct {
    f32 from;
    f32 fromRange;
    f32 to;
    f32 toRange;
    f32 last;
    f32 lastRange;
} CometRange; /* 0x18 */

typedef struct {
    u8 unk0;
    u8 gathers;
    u8 isFlat; /* the directions lie in a plane */
    u8 shape;
    u8 colorKind; /* 0x4 */
    u8 layer;
    u8 num; /* parts at once */
    u8 numRange;
    u8 tailNum; /* 0x8 */
    u8 isCentered;
    f32 wait; /* 0xC */
    f32 spin; /* 0x10 */
    f32 spinRange;
    f32 life; /* 0x18: in seconds */
    f32 lifeRange;
    f32 late; /* 0x20 */
    f32 offset;
    f32 gap;
    f32 gapRange;
    CometRange speed; /* 0x30 */
    CometRange width; /* 0x48 */
    CometRange length; /* 0x60 */
    f32 fadeIn; /* 0x78: in pictures */
    f32 fadeOut;
    f32 bend; /* 0x80 */
    f32 rise;
    f32 swirl;
    f32 swirlAngle;
    f32 swirlStep; /* 0x90 */
    f32 swirlStepTo;
    f32 spread;
    f32 spreadRange;
} CometDesc; /* 0xA0 */

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} CometVec;

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} CometPos;

typedef struct {
    u8 unk0[0x10];
    CometVec from;
    CometVec fromRange;
    CometVec to; /* 0x30 */
    CometVec toRange;
} CometColor; /* 0x50 */

typedef struct {
    TexEntry entry[32];
    s32 num;
    s32 isSent;
} CometTex; /* 0x208 */

typedef struct {
    f32 time; /* in seconds, 0: no end */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    CometTex *tex;
    CometDesc *desc;
    CometColor *color;
    s32 side; /* 0x40 */
} CometParam; /* 0x50 */

typedef struct {
    CometPart *first;
    CometPart *last;
    CometParam param; /* 0x10 */
    s32 flags; /* 0x60 */
    u8 kind;
    s32 num;
    s32 side;
    f32 time; /* 0x70 */
    f32 wait;
    f32 delay;
    f32 rest;
    VuMtx mtx; /* 0x80 */
    VuMtx turn; /* 0xC0 */
    f32 pitch; /* 0x100 */
    f32 yaw;
    f32 spin;
} CometWork; /* 0x110 */

typedef struct {
    CometPart *part;
    s32 cur;
    s32 num;
} CometMain; /* 0xC */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} CometPacket; /* 0x90 */

void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */
u64 EftTex_Add(TexEntry *entry, s32 a, s32 b);

s32 CometPart_AddTail(CometPart *part, s32 num);
CometPart *CometPart_Add(CometWork *work);
void CometPart_CutTail(CometPart *part);
void CometPart_RemoveTail(CometPart *part);
void CometPart_Remove(CometWork *work, CometPart *part);
void CometPart_RemoveAll(CometWork *work);
void CometPart_StartTail(CometPart *part);
s32 Comet_AddParts(CometWork *work, CometParam *param, s32 num);
void Comet_Start(CometWork *work, CometParam *param);
void Comet_UpdateTail(CometParam *param, CometPart *part);
void Comet_UpdateParts(CometWork *work, CometParam *param);
void Comet_Emit(CometWork *work, CometParam *param);
void Comet_Step(CometWork *work, CometParam *param);
void Comet_DrawRibbon(CometWork *work, CometParam *param, CometPart *part, CometDesc *desc);
void Comet_DrawTailStrips(CometWork *work, CometParam *param, CometPart *part, CometDesc *desc);
void Comet_DrawStrips(CometWork *work, CometParam *param, CometDesc *desc);
void Comet_DrawClipped(CometWork *work, CometParam *param, CometDesc *desc);
s32 Comet_IsOff(s32 x, s32 y, s32 z);
void Comet_DrawSprite(CometWork *work, CometPart *part, f32 width, f32 height, EmitVec color, u64 tex0);
void Comet_DrawTailSquares(CometWork *work, CometParam *param, CometPart *part);
void Comet_DrawSquares(CometWork *work, CometParam *param);
void Comet_DrawTailSprites(CometWork *work, CometParam *param, CometPart *part);
void Comet_DrawSprites(CometWork *work, CometParam *param);
void Comet_SendTex(CometWork *work, CometParam *param);
void Comet_Init(EftTask *task, void *param);
void Comet_Term(EftTask *task);
void Comet_Update(EftTask *task);
void Comet_PostUpdate(EftTask *task);
void Comet_Reset(EftTask *task);
void Comet_Draw(EftTask *task);
void CometMain_Init(EftTask *task, void *param);
void CometMain_Term(EftTask *task);
void CometMain_Update(EftTask *task);
void CometMain_Reset(EftTask *task);
EftTask *Comet_Create(CometParam *param);
s32 Comet_Stop(EftTask *task);
s32 Comet_End(EftTask *task);
s32 Comet_IsReady(EftTask *task);
s32 Comet_SetPos(EftTask *task, f32 *pos);
s32 Comet_SetDir(EftTask *task, f32 *dir);
s32 Comet_SetScale(EftTask *task, f32 size);
s32 Comet_SetDelay(EftTask *task, f32 delay);
s32 Comet_SetRest(EftTask *task, f32 rest);
s32 Comet_SetOneView(EftTask *task, s32 side);
s32 Comet_SetKind(EftTask *task, s32 kind);
s32 Comet_SetClips(EftTask *task, u8 isOn);

EftClass gCometMainClass = { CometMain_Update, CometMain_Init, CometMain_Term, NULL, CometMain_Reset };
EftClass gCometClass = { Comet_Update, Comet_Init, Comet_Term, Comet_PostUpdate, Comet_Reset, Comet_Draw };

CometMain *gComet = NULL;
EftGroup *gCometGroup = NULL;

/* Adds `num` points to the tail of a part. */
s32 CometPart_AddTail(CometPart *part, s32 num) {
    s32 idx = gComet->cur;
    s32 count = 0;
    s32 i;

    for (i = 0; i < COMET_PART_MAX; i++) {
        if (gComet->part[idx].flags == 0) {
            CometPart *tail = &gComet->part[idx];

            tail->tailFirst = NULL;
            tail->tailLast = NULL;
            tail->tailNext = NULL;
            tail->tailPrev = NULL;
            if (part->tailFirst == NULL) {
                part->tailFirst = tail;
            }
            if (part->tailLast != NULL) {
                tail->tailPrev = part->tailLast;
                part->tailLast->tailNext = tail;
                part->tailLast = tail;
            } else {
                part->tailLast = tail;
            }
            gComet->cur = idx + 1;
            if (gComet->cur >= COMET_PART_MAX) {
                gComet->cur = 0;
            }
            gComet->num++;
            count++;
            if (count >= num) {
                break;
            }
        }
        idx++;
        if (idx >= COMET_PART_MAX) {
            idx = 0;
        }
    }
    if (count < num) {
        return 0;
    }
    part->tailNum = num;
    return 1;
}

CometPart *CometPart_Add(CometWork *work) {
    CometPart *part = NULL;
    s32 idx = gComet->cur;
    s32 i;

    for (i = 0; i < COMET_PART_MAX; i++) {
        if (gComet->part[idx].flags == 0) {
            part = &gComet->part[idx];
            part->next = NULL;
            part->prev = NULL;
            part->tailFirst = NULL;
            part->tailLast = NULL;
            part->tailNext = NULL;
            part->tailPrev = NULL;
            gComet->cur = idx + 1;
            if (gComet->cur >= COMET_PART_MAX) {
                gComet->cur = 0;
            }
            gComet->num++;
            break;
        }
        idx++;
        if (idx >= COMET_PART_MAX) {
            idx = 0;
        }
    }
    if (part != NULL) {
        if (work->first == NULL) {
            work->first = part;
        }
        if (work->last != NULL) {
            part->prev = work->last;
            work->last->next = part;
            work->last = part;
        } else {
            work->last = part;
        }
    }
    return part;
}

/* Takes the last point off the tail. */
void CometPart_CutTail(CometPart *part) {
    CometPart *last = part->tailLast;

    if (last->tailPrev != NULL) {
        last->flags = 0;
        part->tailLast = last->tailPrev;
        part->tailLast->tailNext = NULL;
        part->tailNum--;
        gComet->num--;
    } else {
        part->tailFirst = last;
    }
}

void CometPart_RemoveTail(CometPart *part) {
    CometPart *tail;
    CometPart **link;

    for (link = &part->tailFirst; *link != NULL; link = &tail->tailNext) {
        tail = *link;
        tail->flags = 0;
        gComet->num--;
    }
    part->tailFirst = NULL;
    part->tailLast = NULL;
    part->tailNext = NULL;
    part->tailPrev = NULL;
}

void CometPart_Remove(CometWork *work, CometPart *part) {
    if (part->prev != NULL) {
        part->prev->next = part->next;
    } else {
        work->first = part->next;
    }
    if (part->next != NULL) {
        part->next->prev = part->prev;
    } else {
        work->last = part->prev;
    }
    gComet->num--;
}

void CometPart_RemoveAll(CometWork *work) {
    CometPart *part;
    CometPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->tailFirst != NULL) {
            CometPart_RemoveTail(part);
        }
        part->flags = 0;
        gComet->num--;
    }
    work->first = NULL;
    work->last = NULL;
}

void CometPart_StartTail(CometPart *part) {
    CometPart *tail;
    CometPart **link;

    for (link = &part->tailFirst; *link != NULL; link = &tail->tailNext) {
        tail = *link;
        tail->flags |= PART_ON;
        tail->layer = part->layer;
        Vec4_Copy(tail->move, part->move);
        Vec4_Copy(tail->dir, part->dir);
    }
}

s32 Comet_AddParts(CometWork *work, CometParam *param, s32 num) {
    s32 left;
    VuVec out;
    f32 value;

    for (left = num; left > 0; left--) {
        s32 hasTail = 0;
        CometPart *part = CometPart_Add(work);
        CometDesc *desc;
        CometColor *color;

        if (part == NULL) {
            return 0;
        }
        desc = param->desc;
        color = param->color;
        part->flags |= PART_ON;
        part->tailFirst = NULL;
        part->tailNext = NULL;
        part->tailPrev = NULL;
        if (desc->tailNum != 0) {
            hasTail = 1;
            if (!CometPart_AddTail(part, desc->tailNum)) {
                CometPart_RemoveTail(part);
                CometPart_Remove(work, part);
                part->flags = 0;
                return 0;
            }
        }
        part->life = (desc->life + desc->lifeRange * RAND()) * 30.0f;
        part->age = 0.0f;
        part->lateFrom = part->life * desc->late;
        part->fadeFrom = part->life - desc->fadeOut;
        part->layer = desc->layer;
        value = (desc->spread - desc->spreadRange) * 0.5f * RAND();
        value += desc->spreadRange * 0.5f;
        if (!desc->isFlat) {
            Vec4_Set(part->dir, 0.0f, 0.0f, 1.0f, 1.0f);
            Mtx_RotateX(part->mtx, work->mtx, value);
            Mtx_RotateZ(part->mtx, part->mtx, work->spin);
        } else {
            part->dir[0] = 0.0f;
            part->dir[1] = sinf(value);
            part->dir[2] = cosf(value);
            part->dir[3] = 1.0f;
            Mtx_RotateZ(part->mtx, work->mtx, work->spin);
        }
        Mtx_MulVec4(part->dir, part->mtx, part->dir);
        Mtx_MulVec4(part->dir, work->turn, part->dir);
        Vec3_Scale(part->move, part->dir, desc->gap + desc->gapRange * RAND());
        part->move[3] = 1.0f;
        if (desc->offset > 0.0f || desc->offset < 0.0f) {
            Vec4_Set(out, 0.0f, desc->offset, 0.0f, 1.0f);
            Mtx_MulVec4(out, part->mtx, out);
            Mtx_MulVec4(out, work->turn, out);
            Vec3_Add(part->move, part->move, out);
        }
        part->move[3] = 1.0f;
        Vec3_Sub(part->bend, param->dir, part->dir);
        part->bend[3] = 1.0f;
        Vec3_Normalize(part->bend, part->bend);
        Vec3_Scale(part->bend, part->bend, desc->bend);
        part->bend[1] += desc->rise;
        part->swirl = desc->swirl;
        if (part->swirl > 0.0f) {
            part->angle = desc->swirlAngle * RAND();
            if (part->angle >= PI) {
                part->angle -= TWO_PI;
            }
            value = (desc->swirlStepTo - desc->swirlStep) * RAND();
            part->angleStep = desc->swirlStep + value;
        }
        part->color[0] = color->fromRange.x * RAND();
        part->color[1] = color->fromRange.y * RAND();
        part->color[2] = color->fromRange.z * RAND();
        Vec3_Add(part->color, part->color, &color->from.x);
        part->color[3] = 0.0f;
        part->colorStep[0] = 0.0f;
        part->colorStep[1] = 0.0f;
        part->colorStep[2] = 0.0f;
        value = color->from.w + color->fromRange.w * RAND();
        part->colorStep[3] = value / desc->fadeIn;
        if (desc->colorKind == 0 || (desc->colorKind == 1 && !(rand() & 1))) {
            part->colorStep[0] = color->toRange.x * RAND();
            part->colorStep[1] = color->toRange.y * RAND();
            part->colorStep[2] = color->toRange.z * RAND();
            Vec3_Add(part->colorStep, part->colorStep, &color->to.x);
            Vec3_Sub(part->colorStep, part->colorStep, &color->from.x);
            Vec3_Scale(part->colorStep, part->colorStep, 1.0f / part->life);
        }
        part->speed = desc->speed.from + desc->speed.fromRange * RAND();
        part->width = desc->width.from + desc->width.fromRange * RAND();
        part->length = desc->length.from + desc->length.fromRange * RAND();
        part->speed *= param->size;
        part->width *= param->size;
        part->length *= param->size;
        STEP_TO(part->speedStep, desc->speed.to + desc->speed.toRange * RAND(), part->speed, part->lateFrom);
        STEP_TO(part->widthStep, desc->width.to + desc->width.toRange * RAND(), part->width, part->lateFrom);
        STEP_TO(part->lengthStep, desc->length.to + desc->length.toRange * RAND(), part->length, part->lateFrom);
        Vec4_Scale(part->colorStep, part->colorStep, 1.0f);
        if (desc->gathers == 1) {
            /* Lets it begin where its flight would end, and turns it round. */
            VuVec add;
            VuVec dir;
            f32 speed = part->speed;
            f32 rest = part->life - part->lateFrom;
            f32 age = 0.0f;
            s32 isLate = 0;

            value = part->speedStep;
            Vec4_Copy(dir, part->dir);
            while (age < part->life) {
                Vec3_Scale(add, dir, speed);
                Vec3_Add(part->move, part->move, add);
                if (!isLate && age >= part->lateFrom) {
                    isLate = 1;
                    value = desc->speed.last + desc->speed.lastRange * 0.3f - speed;
                    value /= rest;
                }
                age += 1.0f;
                speed += value;
            }
            Vec3_Scale(part->dir, part->dir, -1.0f);
        }
        if (hasTail) {
            CometPart_StartTail(part);
        }
        work->spin += desc->spin + desc->spinRange * RAND();
        WRAP_ANGLE_AT(work->spin);
        work->num++;
    }
    return 1;
}

void Comet_Start(CometWork *work, CometParam *param) {
    CometDesc *desc = param->desc;

    work->flags |= COMET_READY;
    if (param->time <= 0.0f) {
        work->flags |= COMET_ENDLESS;
    } else {
        work->time = param->time * 30.0f;
    }
    Mtx_StoreIdentity(work->mtx);
    work->pitch = asinf(-param->dir[1]);
    work->yaw = atan2f(param->dir[0], param->dir[2]);
    Mtx_RotateX(work->turn, work->mtx, work->pitch);
    Mtx_RotateY(work->turn, work->turn, work->yaw);
    work->spin = desc->spin + desc->spinRange * RAND();
    WRAP_ANGLE_AT(work->spin);
}

/* Each point goes where the one before it was. */
void Comet_UpdateTail(CometParam *param, CometPart *part) {
    CometDesc *desc = param->desc;
    VuVec move;
    VuVec oldMove;
    VuVec dir;
    VuVec oldDir;
    CometPart *tail;
    CometPart **link;

    if (part->age + desc->tailNum >= part->life) {
        CometPart_CutTail(part);
    }
    Vec4_Copy(move, part->move);
    Vec4_Copy(dir, part->dir);
    for (link = &part->tailFirst; *link != NULL; link = &tail->tailNext) {
        tail = *link;
        Vec3_Copy(oldMove, tail->move);
        Vec3_Copy(tail->move, move);
        Vec3_Copy(move, oldMove);
        Vec3_Add(tail->pos, tail->move, param->pos);
        Vec3_Copy(oldDir, tail->dir);
        Vec3_Copy(tail->dir, dir);
        Vec3_Copy(dir, oldDir);
    }
}

void Comet_UpdateParts(CometWork *work, CometParam *param) {
    VuMtx m;
    VuVec axis;
    VuVec out;
    CometDesc *desc = param->desc;
    CometPart **link;
    CometPart *part;
    f32 left;
    f32 value;

    Vec3_Set(axis, 0.0f, -0.5f, 0.5f);
    link = &work->first;
    while (*link != NULL) {
        part = *link;
        if (part->age < part->life) {
            Vec3_ScaleAdd(part->move, part->dir, part->speed, part->move);
            Vec3_Add(part->pos, part->move, param->pos);
            Vec3_Add(part->dir, part->dir, part->bend);
            if (part->swirl > 0.0f) {
                Mtx_RotateZ(m, work->mtx, part->angle);
                Mtx_MulVec4(out, m, axis);
                Mtx_MulVec4(out, part->mtx, out);
                Mtx_MulVec4(out, work->turn, out);
                Vec3_ScaleAdd(part->dir, out, part->swirl, part->dir);
                part->angle += part->angleStep;
                WRAP_ANGLE_AT(part->angle);
            }
            Vec3_Normalize(part->dir, part->dir);
            if (!(part->flags & PART_FULL) && part->age >= desc->fadeIn) {
                part->flags |= PART_FULL;
                part->colorStep[3] = 0.0f;
            }
            if (!(part->flags & PART_FADES) && part->age >= part->fadeFrom) {
                part->flags |= PART_FADES;
                left = part->life - part->age;
                part->colorStep[3] = -part->color[3] / left;
            }
            if (!(part->flags & PART_LATE) && part->age >= part->lateFrom) {
                left = part->life - part->age;
                STEP_TO(part->speedStep, desc->speed.last + desc->speed.lastRange * RAND(), part->speed, left);
                STEP_TO(part->widthStep, desc->width.last + desc->width.lastRange * RAND(), part->width, left);
                STEP_TO(part->lengthStep, desc->length.last + desc->length.lastRange * RAND(), part->length, left);
                part->flags |= PART_LATE;
            }
            Vec4_Add(part->color, part->color, part->colorStep);
            Vec4_Clamp(part->color, part->color, 0.0f, 255.0f);
            part->speed += part->speedStep;
            part->width += part->widthStep;
            if (part->width < 0.0f) {
                part->width = 0.0f;
            }
            part->length += part->lengthStep;
            if (part->length < 0.0f) {
                part->length = 0.0f;
            }
            if (part->tailFirst != NULL) {
                Comet_UpdateTail(param, part);
            }
            part->age += 1.0f;
            link = &part->next;
        } else {
            link = &part->next;
            if (part->tailFirst != NULL) {
                CometPart_RemoveTail(part);
            }
            CometPart_Remove(work, part);
            part->flags = 0;
            work->num--;
        }
    }
}

void Comet_Emit(CometWork *work, CometParam *param) {
    CometDesc *desc = param->desc;
    s32 num = 0;
    s32 isOk;
    s32 left;

    while (work->wait <= 0.0f) {
        isOk = 0;
        left = COMET_PART_MAX - gComet->num;
        if (left > 0) {
            num = desc->num;
            if (desc->numRange != 0) {
                num += rand() % desc->numRange;
            }
            if (desc->tailNum == 0) {
                if (num > left) {
                    num = left;
                }
                isOk = 1;
            } else if (desc->tailNum < left) {
                if (num + (desc->tailNum + num) > left) {
                    num = left / (desc->tailNum + 1);
                }
                isOk = 1;
            }
        }
        if (isOk) {
            Comet_AddParts(work, param, num);
        }
        work->wait += desc->wait;
        if (!isOk) {
            break;
        }
    }
}

void Comet_Step(CometWork *work, CometParam *param) {
    if ((work->flags & COMET_STOPS) && work->rest <= 0.0f) {
        if (work->num <= 0) {
            work->flags |= COMET_OVER;
        }
    } else if (work->delay <= 0.0f) {
        if (!(work->wait <= 0.0f)) {
            work->wait -= 1.0f;
        } else {
            Comet_Emit(work, param);
        }
    } else {
        work->delay -= 1.0f;
    }
    if ((work->flags & COMET_STOPS) && work->rest > 0.0f) {
        work->rest -= 1.0f;
    }
    Comet_UpdateParts(work, param);
    if (!(work->flags & COMET_ENDLESS) && work->delay <= 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->flags |= COMET_STOPS;
        }
    }
}

/* The tail in one piece: the picture is spread over its whole length. */
void Comet_DrawRibbon(CometWork *work, CometParam *param, CometPart *part, CometDesc *desc) {
    VuVec quad[4];
    VuVec lastA;
    VuVec lastB;
    VuVec eye;
    VuVec side;
    VuVec view;
    CometVec st[4];
    CometVec stq[4];
    VuVec color;
    VuVec half;
    CometPos pos[4];
    CometPart **link;
    CometPart *tail;
    CometPart *next;
    CometPacket *packet;
    s32 isFirst = 1;
    f32 q;
    f32 from = 0.0f;
    f32 to = 0.0f;
    f32 step;
    s32 idx = 0;
    s32 isOff;
    s32 z;
    s32 i;

    Vec4_Copy(eye, gCamera->pos);
    step = 1.0f / (part->tailNum - 1);
    to += step;
    for (i = 0; i < 4; i++) {
        st[i].x = i % 2;
        st[i].y = i / 2;
        st[i].z = 1.0f;
        st[i].w = 0.0f;
        Vec4_Set(quad[i], 0.0f, 0.0f, 0.0f, 1.0f);
    }
    Vec4_Copy(color, part->color);
    for (link = &part->tailFirst; *link != NULL; link = &tail->tailNext) {
        tail = *link;
        next = tail->tailNext;
        if (next != NULL) {
            Vec3_Sub(side, next->pos, tail->pos);
            Vec3_Sub(view, tail->pos, eye);
            Vec3_Cross(side, side, view);
            Vec3_Normalize(side, side);
            Vec3_Scale(half, side, part->width);
            if (isFirst) {
                Vec3_Add(quad[0], tail->pos, half);
                isFirst = 0;
                Vec3_Sub(quad[1], tail->pos, half);
            } else {
                Vec3_Copy(quad[0], lastA);
                Vec3_Copy(quad[1], lastB);
            }
            Vec3_Add(quad[2], next->pos, half);
            Vec3_Sub(quad[3], next->pos, half);
            Vec3_Copy(lastA, quad[2]);
            Vec3_Copy(lastB, quad[3]);
            if (idx >= part->tailNum - 2) {
                to = 1.0f;
            }
            st[0].y = from;
            st[1].y = from;
            st[2].y = to;
            st[3].y = to;
            isOff = 0;
            for (i = 0; i < 4; i++) {
                Vu0Cur_ProjectPoint(&pos[i].x, quad[i], 1);
                if ((u32)pos[i].x > SCREEN_MAX) {
                    isOff = 1;
                    break;
                }
                if ((u32)pos[i].y > SCREEN_MAX) {
                    isOff = 1;
                    break;
                }
                if (pos[i].z < 0) {
                    isOff = 1;
                    break;
                }
                q = 1.0f / pos[i].w;
                Vec3_Scale(&stq[i].x, &st[i].x, q);
            }
            if (!isOff) {
                packet = (CometPacket *)gPacketCur;
                gPacketCur += sizeof(CometPacket);
                if (packet == NULL) {
                    break;
                }
                packet->prim = 0x5C;
                packet->tag = PACKET_TAG(8);
                packet->gifTag = 0xE400000000008001;
                packet->gifRegs = 0x42142142142160;
                z = (pos[0].z + pos[2].z + (pos[3].z + pos[1].z)) >> 10;
                if (work->flags & COMET_ONE_VIEW) {
                    for (i = 0; i < 4; i++) {
                        pos[i].z = SPRITE_Z_FRONT;
                    }
                }
                packet->vtx[0].r = color[0];
                packet->vtx[0].g = color[1];
                packet->vtx[0].b = color[2];
                packet->vtx[0].a = color[3];
                packet->vtx[0].q = stq[0].z;
                packet->vtx[1].r = color[0];
                packet->vtx[1].g = color[1];
                packet->vtx[1].b = color[2];
                packet->vtx[1].a = color[3];
                packet->vtx[1].q = stq[1].z;
                packet->vtx[2].r = color[0];
                packet->vtx[2].g = color[1];
                packet->vtx[2].b = color[2];
                packet->vtx[2].a = color[3];
                packet->vtx[2].q = stq[2].z;
                packet->vtx[3].r = color[0];
                packet->vtx[3].g = color[1];
                packet->vtx[3].b = color[2];
                packet->vtx[3].a = color[3];
                packet->vtx[3].q = stq[3].z;
                packet->vtx[0].s = stq[0].x;
                packet->vtx[0].t = stq[0].y;
                packet->vtx[1].s = stq[1].x;
                packet->vtx[1].t = stq[1].y;
                packet->vtx[2].s = stq[2].x;
                packet->vtx[2].t = stq[2].y;
                packet->vtx[3].s = stq[3].x;
                packet->vtx[3].t = stq[3].y;
                packet->vtx[0].x = pos[0].x;
                packet->vtx[0].y = pos[0].y;
                packet->vtx[0].z = pos[0].z;
                packet->vtx[0].f = 0xFF;
                packet->vtx[1].x = pos[1].x;
                packet->vtx[1].y = pos[1].y;
                packet->vtx[1].z = pos[1].z;
                packet->vtx[1].f = 0xFF;
                packet->vtx[2].x = pos[2].x;
                packet->vtx[2].y = pos[2].y;
                packet->vtx[2].z = pos[2].z;
                packet->vtx[2].f = 0xFF;
                packet->vtx[3].x = pos[3].x;
                packet->vtx[3].y = pos[3].y;
                packet->vtx[3].z = pos[3].z;
                packet->vtx[3].f = 0xFF;
                packet->tex0 = param->tex->entry[param->texIdx].tex0;
                Packet_Add(packet, z, tail->layer);
            }
        }
        from += step;
        to += step;
        idx++;
    }
}

/* The tail as one piece of its own for each point. */
void Comet_DrawTailStrips(CometWork *work, CometParam *param, CometPart *part, CometDesc *desc) {
    s32 isOff;
    VuVec quad[4];
    VuVec eye;
    VuVec side;
    CometVec st[4];
    CometVec stq[4];
    VuVec half;
    VuVec along;
    CometPos pos[4];
    s32 color[4];
    CometPart **link;
    CometPart *tail;
    s32 idx = 0;
    CometPacket *packet;
    f32 inv;
    s32 z;
    s32 i;

    Vec4_Copy(eye, gCamera->pos);
    for (i = 0; i < 4; i++) {
        st[i].x = i % 2;
        st[i].y = i / 2;
        st[i].z = 1.0f;
        st[i].w = 0.0f;
        Vec4_Set(quad[i], 0.0f, 0.0f, 0.0f, 1.0f);
    }
    Vec4_ToInt(color, part->color);
    for (link = &part->tailFirst; *link != NULL; link = &tail->tailNext, idx++) {
        tail = *link;
        if (tail->tailNext == NULL) {
            continue;
        }
        Vec3_Sub(side, tail->pos, eye);
        Vec3_Cross(side, tail->dir, side);
        Vec3_Normalize(side, side);
        Vec3_Scale(half, side, tail->width);
        Vec3_Add(quad[0], tail->pos, half);
        Vec3_Sub(quad[1], tail->pos, half);
        Vec3_Scale(along, tail->dir, tail->length);
        Vec3_Add(quad[2], quad[0], along);
        Vec3_Add(quad[3], quad[1], along);
        isOff = !Vu0Cur_ProjectPoints((s32 *)pos, quad, 4, 1);
        if (isOff) {
            continue;
        }
        packet = (CometPacket *)gPacketCur;
        gPacketCur += sizeof(CometPacket);
        if (packet == NULL) {
            break;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = 0xE400000000008001;
        packet->gifRegs = 0x42142142142160;
        for (i = 0; i < 4; i++) {
            inv = 1.0f / pos[i].w;
            Vec3_Scale(&stq[i].x, &st[i].x, inv);
        }
        z = (pos[0].z + pos[2].z + (pos[3].z + pos[1].z)) >> 10;
        if (work->flags & COMET_ONE_VIEW) {
            for (i = 0; i < 4; i++) {
                pos[i].z = SPRITE_Z_FRONT;
            }
        }
        packet->vtx[0].r = color[0];
        packet->vtx[0].g = color[1];
        packet->vtx[0].b = color[2];
        packet->vtx[0].a = color[3];
        packet->vtx[0].q = stq[0].z;
        packet->vtx[1].r = color[0];
        packet->vtx[1].g = color[1];
        packet->vtx[1].b = color[2];
        packet->vtx[1].a = color[3];
        packet->vtx[1].q = stq[1].z;
        packet->vtx[2].r = color[0];
        packet->vtx[2].g = color[1];
        packet->vtx[2].b = color[2];
        packet->vtx[2].a = color[3];
        packet->vtx[2].q = stq[2].z;
        packet->vtx[3].r = color[0];
        packet->vtx[3].g = color[1];
        packet->vtx[3].b = color[2];
        packet->vtx[3].a = color[3];
        packet->vtx[3].q = stq[3].z;
        packet->vtx[0].s = stq[0].x;
        packet->vtx[0].t = stq[0].y;
        packet->vtx[1].s = stq[1].x;
        packet->vtx[1].t = stq[1].y;
        packet->vtx[2].s = stq[2].x;
        packet->vtx[2].t = stq[2].y;
        packet->vtx[3].s = stq[3].x;
        packet->vtx[3].t = stq[3].y;
        packet->vtx[0].x = pos[0].x;
        packet->vtx[0].y = pos[0].y;
        packet->vtx[0].z = pos[0].z;
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = pos[1].x;
        packet->vtx[1].y = pos[1].y;
        packet->vtx[1].z = pos[1].z;
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = pos[2].x;
        packet->vtx[2].y = pos[2].y;
        packet->vtx[2].z = pos[2].z;
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = pos[3].x;
        packet->vtx[3].y = pos[3].y;
        packet->vtx[3].z = pos[3].z;
        packet->vtx[3].f = 0xFF;
        packet->tex0 = param->tex->entry[param->texIdx].tex0;
        Packet_Add(packet, z, tail->layer);
        if (idx >= part->tailNum - 2) { /* left over from Comet_DrawRibbon (guess) */
            inv = 1.0f;
        }
    }
}

void Comet_DrawStrips(CometWork *work, CometParam *param, CometDesc *desc) {
    s32 isOff;
    VuVec quad[4];
    VuVec eye;
    VuVec side;
    CometVec st[4];
    CometVec stq[4];
    VuVec half;
    VuVec along;
    CometPos pos[4];
    s32 color[4];
    CometPart **link;
    CometPart *part;
    CometPacket *packet;
    f32 inv;
    s32 z;
    s32 i;

    Vec4_Copy(eye, gCamera->pos);
    for (i = 0; i < 4; i++) {
        st[i].x = i % 2;
        st[i].y = i / 2;
        st[i].z = 1.0f;
        st[i].w = 0.0f;
        Vec4_Set(quad[i], 0.0f, 0.0f, 0.0f, 1.0f);
    }
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->tailFirst != NULL) {
            if (desc->shape == 0) {
                Comet_DrawTailStrips(work, param, part, desc);
            } else {
                Comet_DrawRibbon(work, param, part, desc);
            }
            continue;
        }
        Vec3_Sub(side, part->pos, eye);
        Vec3_Cross(side, part->dir, side);
        Vec3_Normalize(side, side);
        Vec3_Scale(half, side, part->width);
        Vec3_Add(quad[0], part->pos, half);
        Vec3_Sub(quad[1], part->pos, half);
        if (!desc->isCentered) {
            Vec3_Scale(along, part->dir, part->length);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
        } else {
            Vec3_Scale(along, part->dir, part->length * 0.5f);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
            Vec3_Sub(quad[0], quad[0], along);
            Vec3_Sub(quad[1], quad[1], along);
        }
        isOff = !Vu0Cur_ProjectPoints((s32 *)pos, quad, 4, 1);
        if (isOff) {
            continue;
        }
        packet = (CometPacket *)gPacketCur;
        gPacketCur += sizeof(CometPacket);
        if (packet == NULL) {
            break;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = 0xE400000000008001;
        packet->gifRegs = 0x42142142142160;
        for (i = 0; i < 4; i++) {
            inv = 1.0f / pos[i].w;
            Vec3_Scale(&stq[i].x, &st[i].x, inv);
        }
        Vec4_ToInt(color, part->color);
        z = (pos[0].z + pos[2].z + (pos[3].z + pos[1].z)) >> 10;
        if (work->flags & COMET_ONE_VIEW) {
            for (i = 0; i < 4; i++) {
                pos[i].z = SPRITE_Z_FRONT;
            }
        }
        packet->vtx[0].r = color[0];
        packet->vtx[0].g = color[1];
        packet->vtx[0].b = color[2];
        packet->vtx[0].a = color[3];
        packet->vtx[0].q = stq[0].z;
        packet->vtx[1].r = color[0];
        packet->vtx[1].g = color[1];
        packet->vtx[1].b = color[2];
        packet->vtx[1].a = color[3];
        packet->vtx[1].q = stq[1].z;
        packet->vtx[2].r = color[0];
        packet->vtx[2].g = color[1];
        packet->vtx[2].b = color[2];
        packet->vtx[2].a = color[3];
        packet->vtx[2].q = stq[2].z;
        packet->vtx[3].r = color[0];
        packet->vtx[3].g = color[1];
        packet->vtx[3].b = color[2];
        packet->vtx[3].a = color[3];
        packet->vtx[3].q = stq[3].z;
        packet->vtx[0].s = stq[0].x;
        packet->vtx[0].t = stq[0].y;
        packet->vtx[1].s = stq[1].x;
        packet->vtx[1].t = stq[1].y;
        packet->vtx[2].s = stq[2].x;
        packet->vtx[2].t = stq[2].y;
        packet->vtx[3].s = stq[3].x;
        packet->vtx[3].t = stq[3].y;
        packet->vtx[0].x = pos[0].x;
        packet->vtx[0].y = pos[0].y;
        packet->vtx[0].z = pos[0].z;
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = pos[1].x;
        packet->vtx[1].y = pos[1].y;
        packet->vtx[1].z = pos[1].z;
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = pos[2].x;
        packet->vtx[2].y = pos[2].y;
        packet->vtx[2].z = pos[2].z;
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = pos[3].x;
        packet->vtx[3].y = pos[3].y;
        packet->vtx[3].z = pos[3].z;
        packet->vtx[3].f = 0xFF;
        packet->tex0 = param->tex->entry[param->texIdx].tex0;
        Packet_Add(packet, z, part->layer);
    }
}

void Comet_DrawClipped(CometWork *work, CometParam *param, CometDesc *desc) {
    VuVec quad[4];
    VuVec eye;
    VuVec side;
    CometVec st[4];
    VuVec half;
    VuVec along;
    VuVec stq[POLY_MAX];
    IVec4 screen[POLY_MAX];
    VuVec color[4];
    ClipVtx vtx[POLY_MAX];
    VuVec *plane = ViewClip_GetPlanes();
    CometPart **link;
    CometPart *part;
    s32 num;
    s32 i;

    Vec4_Copy(eye, gCamera->pos);
    for (i = 0; i < 4; i++) {
        st[i].x = i % 2;
        st[i].y = i / 2;
        st[i].z = 1.0f;
        st[i].w = 1.0f;
        Vec4_Set(quad[i], 0.0f, 0.0f, 0.0f, 1.0f);
    }
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->tailFirst != NULL) {
            if (desc->shape == 0) {
                Comet_DrawTailStrips(work, param, part, desc);
            } else {
                Comet_DrawRibbon(work, param, part, desc);
            }
            continue;
        }
        Vec3_Sub(side, part->pos, eye);
        Vec3_Cross(side, part->dir, side);
        Vec3_Normalize(side, side);
        Vec3_Scale(half, side, part->width);
        Vec3_Add(quad[0], part->pos, half);
        Vec3_Sub(quad[1], part->pos, half);
        if (!desc->isCentered) {
            Vec3_Scale(along, part->dir, part->length);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
        } else {
            Vec3_Scale(along, part->dir, part->length * 0.5f);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
            Vec3_Sub(quad[0], quad[0], along);
            Vec3_Sub(quad[1], quad[1], along);
        }
        Vec4_Copy(color[0], part->color);
        Vec4_Copy(color[1], part->color);
        Vec4_Copy(color[2], part->color);
        Vec4_Copy(color[3], part->color);
        ClipVtx_SetArray(vtx, quad, (VuVec *)st, color, 3);
        num = 3;
        for (i = 0; i < VIEW_PLANE_NUM; i++) {
            num = ClipPoly_ClipPlane((s32)vtx, vtx, plane[i], num);
        }
        if (num != 0) {
            ClipPoly_ProjectCur(screen, stq, vtx, num);
            for (i = 2; i < num; i++) {
                ClipPoly_DrawTri(screen[0], screen[i - 1], screen[i], vtx[0].color, vtx[i - 1].color, vtx[i].color,
                                 stq[0], stq[i - 1], stq[i], 0, 0, part->layer, screen[0][2] >> 8,
                                 param->tex->entry[param->texIdx].tex0);
            }
        }
        ClipVtx_SetArray(vtx, quad + 1, (VuVec *)st + 1, color + 1, 3);
        num = 3;
        for (i = 0; i < VIEW_PLANE_NUM; i++) {
            num = ClipPoly_ClipPlane((s32)vtx, vtx, plane[i], num);
        }
        if (num != 0) {
            ClipPoly_ProjectCur(screen, stq, vtx, num);
            for (i = 2; i < num; i++) {
                ClipPoly_DrawTri(screen[0], screen[i - 1], screen[i], vtx[0].color, vtx[i - 1].color, vtx[i].color,
                                 stq[0], stq[i - 1], stq[i], 0, 0, part->layer, screen[0][2] >> 8,
                                 param->tex->entry[param->texIdx].tex0);
            }
        }
    }
}

s32 Comet_IsOff(s32 x, s32 y, s32 z) {
    if (z <= 0) {
        return 1;
    }
    if (x > SPRITE_MAX) {
        return 1;
    }
    if (x <= 0) {
        return 1;
    }
    if (y > SPRITE_MAX) {
        return 1;
    }
    if (y <= 0) {
        return 1;
    }
    return 0;
}

static __inline__ void Comet_AddSprite(s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, s32 z,
                                       f32 *color, f32 s0, f32 t0, f32 s1, f32 t1, u64 tex0, s32 order,
                                       CometPart *part) {
    PacketSprite *packet;

    z = (z >> 8) << 8;
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    if (packet == NULL) {
        return;
    }
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = PACKET_SPRITE_REGS;
    packet->r = color[0];
    packet->g = color[1];
    packet->b = color[2];
    packet->a = color[3];
    packet->q = 1.0f;
    packet->vtx[0].s = s0;
    packet->vtx[0].t = t0;
    packet->vtx[1].s = s0;
    packet->vtx[1].t = t1;
    packet->vtx[2].s = s1;
    packet->vtx[2].t = t0;
    packet->vtx[3].s = s1;
    packet->vtx[3].t = t1;
    packet->vtx[0].x = x0;
    packet->vtx[0].y = y0;
    packet->vtx[0].z = z;
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = x1;
    packet->vtx[1].y = y1;
    packet->vtx[1].z = z;
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = x2;
    packet->vtx[2].y = y2;
    packet->vtx[2].z = z;
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = x3;
    packet->vtx[3].y = y3;
    packet->vtx[3].z = z;
    packet->vtx[3].f = 0xFF;
    packet->tex0 = tex0;
    Packet_Add(packet, order, part->layer);
}

/*
 * `moveX` and `moveY` are inferred: only a 0 that is shifted, and so known to the compiler late, leaves the copies of
 * the corners that the original has. Emit_DrawSprite moves its picture by two values of that kind.
 */
void Comet_DrawSprite(CometWork *work, CometPart *part, f32 width, f32 height, EmitVec color, u64 tex0) {
    VuMtx m;
    VuVec aspect = { 1.0f, 1.16666667f, 1.0f, 1.0f };
    f32 viewScale = gCamera->scale;
    VuVec pos;
    VuVec a;
    VuVec b;
    s32 at[4];
    s32 cornerA[4];
    s32 cornerB[4];
    s32 x;
    s32 y;
    s32 z;
    s32 ax;
    s32 ay;
    s32 bx;
    s32 by;
    s32 order;
    u32 w;
    u32 h;
    u32 scale;
    s32 one = 0x1000;
    s32 moveX = 0;
    s32 moveY = 0;

    pos[0] = part->pos[0];
    pos[1] = part->pos[1];
    pos[2] = part->pos[2];
    pos[3] = 1.0f;
    func_00312F18(at, gCamera->toScreen, pos, 1);
    order = at[2] >> 8;
    w = width * 32.0f;
    h = height * 32.0f;
    scale = viewScale * one / at[3];
    w = w * scale >> 12;
    h = h * scale >> 12;
    if (w < 2 || h < 2) {
        return;
    }
    cornerA[0] = w;
    cornerA[1] = h;
    cornerA[2] = 0;
    cornerA[3] = 1;
    cornerB[0] = -w;
    cornerB[1] = h;
    cornerB[2] = 0;
    cornerB[3] = 1;
    func_00312730(a, cornerA);
    func_00312730(b, cornerB);
    sceVu0UnitMatrix(m);
    sceVu0RotMatrixZ(m, m, 0.0f);
    sceVu0ApplyMatrix(a, m, a);
    sceVu0ApplyMatrix(b, m, b);
    func_00312668(a, a, aspect);
    func_00312668(b, b, aspect);
    func_00312710(cornerA, a);
    func_00312710(cornerB, b);
    x = at[0];
    ax = cornerA[0];
    y = at[1];
    ay = cornerA[1];
    z = at[2];
    if (Comet_IsOff(x - ax, y - ay, z)) {
        return;
    }
    bx = cornerB[0];
    by = cornerB[1];
    if (Comet_IsOff(x + bx, y + by, z)) {
        return;
    }
    if (Comet_IsOff(x - bx, y - by, z)) {
        return;
    }
    if (Comet_IsOff(x + ax, y + ay, z)) {
        return;
    }
    if (work->flags & COMET_ONE_VIEW) {
        z = SPRITE_Z_FRONT;
        at[2] = z;
    }
    Comet_AddSprite((x - ax) + (moveX << 4), (y - ay) + (moveY << 4), (x + bx) + (moveX << 4),
                    (y + by) + (moveY << 4), (x - bx) + (moveX << 4), (y - by) + (moveY << 4),
                    (x + ax) + (moveX << 4), (y + ay) + (moveY << 4), z, &color.x, 0.0f,
                    0.0f, 1.0f, 1.0f, tex0, order, part);
}

void Comet_DrawTailSquares(CometWork *work, CometParam *param, CometPart *part) {
    VuVec color;
    CometPart *tail;
    CometPart **link;

    Vec4_Copy(color, part->color);
    for (link = &part->tailFirst; *link != NULL; link = &tail->tailNext) {
        tail = *link;
        Comet_DrawSprite(work, tail, part->length, part->length, *(EmitVec *)color,
                         param->tex->entry[param->texIdx].tex0);
    }
}

void Comet_DrawSquares(CometWork *work, CometParam *param) {
    CometPart *part;
    CometPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->tailFirst != NULL) {
            Comet_DrawTailSquares(work, param, part);
        } else {
            Comet_DrawSprite(work, part, part->length, part->length, *(EmitVec *)part->color,
                             param->tex->entry[param->texIdx].tex0);
        }
    }
}

void Comet_DrawTailSprites(CometWork *work, CometParam *param, CometPart *part) {
    VuVec color;
    CometPart *tail;
    CometPart **link;

    Vec4_Copy(color, part->color);
    for (link = &part->tailFirst; *link != NULL; link = &tail->tailNext) {
        tail = *link;
        Comet_DrawSprite(work, tail, part->width, part->length, *(EmitVec *)color,
                         param->tex->entry[param->texIdx].tex0);
    }
}

void Comet_DrawSprites(CometWork *work, CometParam *param) {
    CometPart *part;
    CometPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->tailFirst != NULL) {
            Comet_DrawTailSprites(work, param, part);
        } else {
            Comet_DrawSprite(work, part, part->width, part->length, *(EmitVec *)part->color,
                             param->tex->entry[param->texIdx].tex0);
        }
    }
}

void Comet_SendTex(CometWork *work, CometParam *param) {
    s32 i;
    s32 end;
    s32 mask;

    mask = param->tex->isSent & (1 << param->texIdx);
    if (!mask) {
        end = param->texIdx + 1;
        for (i = param->texIdx; i < end; i++) {
            param->tex->entry[i].tex0 = EftTex_Add(&param->tex->entry[i], 1, 0);
        }
        param->tex->isSent = 1 << param->texIdx;
    }
}

void Comet_Init(EftTask *task, void *param) {
    CometWork *work = task->work;

    memset(work, 0, sizeof(CometWork));
    work->param = *(CometParam *)param;
    Comet_Start(work, param);
}

void Comet_Term(EftTask *task) {
    CometWork *work = task->work;

    work->flags = 0;
    CometPart_RemoveAll(work);
}

void Comet_Update(EftTask *task) {
    CometWork *work = task->work;
    CometParam *param = &work->param;

    if (!BtlScene_IsEffectStopped(param->side, work->kind)) {
        Comet_Step(work, param);
    }
    if (work->flags & COMET_OVER) {
        EftTask_End(task);
    } else {
        Comet_SendTex(work, param);
    }
}

void Comet_PostUpdate(EftTask *task) {
}

void Comet_Reset(EftTask *task) {
    EftTask_End(task);
}

void Comet_Draw(EftTask *task) {
    CometWork *work = task->work;
    CometParam *param = &work->param;
    CometDesc *desc = param->desc;

    if (BtlScene_IsEffectHidden(param->side, work->kind)) {
        return;
    }
    if ((work->flags & COMET_ONE_VIEW) && !BtlScene_IsCharInView(work->side)) {
        return;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(gCamera->toScreen);
    switch (desc->shape) {
    case 1:
        Comet_DrawSquares(work, param);
        break;
    case 3:
        Comet_DrawSprites(work, param);
        break;
    case 0:
    case 2:
        if (work->flags & COMET_CLIPS) {
            Comet_DrawClipped(work, param, desc);
        } else {
            Comet_DrawStrips(work, param, desc);
        }
        break;
    }
    Vu0Cur_Pop();
}

void CometMain_Init(EftTask *task, void *param) {
    gComet = EftHeap_Alloc(EftHeap_GetCur(), sizeof(CometMain));
    memset(gComet, 0, sizeof(CometMain));
    gComet->part = EftHeap_Alloc(EftHeap_GetCur(), sizeof(CometPart) * COMET_PART_MAX);
    memset(gComet->part, 0, sizeof(CometPart) * COMET_PART_MAX);
    gCometGroup = EftTask_MakeGroup(task, COMET_MAX, sizeof(CometWork));
}

void CometMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gComet->part);
    EftHeap_Free(EftHeap_GetCur(), gComet);
    gComet = NULL;
}

void CometMain_Update(EftTask *task) {
}

void CometMain_Reset(EftTask *task) {
}

EftTask *Comet_Create(CometParam *param) {
    CometParam copy = *param;

    return EftTask_Add(gCometGroup, &gCometClass, &copy);
}

s32 Comet_Stop(EftTask *task) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    work->flags |= COMET_STOPS;
    return 1;
}

s32 Comet_End(EftTask *task) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    work->flags |= COMET_OVER;
    return 1;
}

/* 0: it has ended. */
s32 Comet_IsReady(EftTask *task) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    return (work->flags & COMET_READY) && work->flags;
}

s32 Comet_SetPos(EftTask *task, f32 *pos) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

s32 Comet_SetDir(EftTask *task, f32 *dir) {
    CometWork *work;
    CometParam *param;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    param = &work->param;
    Vec3_Normalize(param->dir, dir);
    param->dir[3] = 1.0f;
    work->pitch = asinf(-param->dir[1]);
    work->yaw = atan2f(param->dir[0], param->dir[2]);
    Mtx_RotateX(work->turn, work->mtx, work->pitch);
    Mtx_RotateY(work->turn, work->turn, work->yaw);
    return 1;
}

s32 Comet_SetScale(EftTask *task, f32 size) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    work->param.size = size;
    return 1;
}

s32 Comet_SetDelay(EftTask *task, f32 delay) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    work->delay = delay;
    return 1;
}

/* How long it goes on after it was stopped. */
s32 Comet_SetRest(EftTask *task, f32 rest) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    work->rest = rest;
    return 1;
}

/* Only on the half of the screen of this fighter, in front. */
s32 Comet_SetOneView(EftTask *task, s32 side) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    work->flags |= COMET_ONE_VIEW;
    work->side = side;
    return 1;
}

s32 Comet_SetKind(EftTask *task, s32 kind) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}

s32 Comet_SetClips(EftTask *task, u8 isOn) {
    CometWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Comet_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & COMET_READY)) {
        return 0;
    }
    if (isOn) {
        work->flags |= COMET_CLIPS;
    } else {
        work->flags &= ~COMET_CLIPS;
    }
    return 1;
}
