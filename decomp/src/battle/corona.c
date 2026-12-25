#include "common.h"
#include "battle/battle_scene.h"
#include "battle/emitter.h"
#include "sys/lib.h"

/*
 * Coronas: parts start on a ring around a point and fly outwards, tilted against the ring. How many there are and how
 * they look changes over three keys. Used by the shots, ShotFx_Update13.
 */

#define CORONA_MAX 10
#define CORONA_PART_MAX 200
#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define SPRITE_MAX 0xFFEF
#define SPRITE_Z_FRONT 0xFFFFFF

/* CoronaPart.flags */
#define PART_ON 0x1
#define PART_FULL 0x2 /* the colour is there */
#define PART_FADES 0x4
#define PART_LATE 0x8 /* goes to its last sizes */
#define PART_SHRINKS 0x10
#define PART_TURNS_BACK 0x20

/* CoronaWork.flags */
#define CORONA_READY 0x1
#define CORONA_STOPS 0x2
#define CORONA_OVER 0x4
#define CORONA_ENDLESS 0x8
#define CORONA_FRAMES 0x20
#define CORONA_ONE_VIEW 0x40

#define WRAP_ANGLE(x) \
    if ((x) > PI) { \
        (x) -= TWO_PI; \
    } else if ((x) < -PI) { \
        (x) += TWO_PI; \
    }

/* The change in each picture that leads to `to` (times the size) in `time` pictures. */
#define STEP_TO(out, to, cur, time) \
    { \
        value = to; \
        value *= param->size; \
        out = (value - (cur)) / (time); \
    }

typedef struct CoronaPart {
    s32 flags;
    u8 layer;
    u8 frame;
    f32 age; /* 0x8 */
    f32 life;
    f32 lateFrom; /* 0x10: when it begins to go to its last sizes */
    f32 fadeFrom;
    f32 pulse; /* 0x18: goes up and down */
    f32 pulseMax;
    f32 pulseGain; /* 0x20 */
    f32 speed;
    f32 speedStep;
    f32 width;
    f32 widthStep; /* 0x30 */
    f32 length;
    f32 lengthStep;
    f32 curWidth;
    f32 curLength; /* 0x40 */
    f32 tilt;
    f32 angle;
    f32 angleStep;
    f32 roll; /* 0x50 */
    f32 rollStep;
    f32 frameTime;
    f32 radius;
    VuVec from; /* 0x60: on the ring */
    VuVec move;
    VuVec rel; /* 0x80 */
    VuVec pos;
    VuVec way; /* 0xA0 */
    VuVec bend;
    VuVec dir; /* 0xC0 */
    VuVec side;
    VuVec curDir; /* 0xE0 */
    VuVec curSide;
    VuVec bendStep; /* 0x100 */
    VuVec color;
    VuVec colorStep; /* 0x120 */
    f32 uv[4]; /* 0x130: left, right, top, bottom */
    struct CoronaPart *next; /* 0x140 */
    struct CoronaPart *prev;
} CoronaPart; /* 0x150 */

typedef struct {
    f32 from;
    f32 fromRange;
    f32 to;
    f32 toRange;
    f32 last;
    f32 lastRange;
} CoronaRange; /* 0x18 */

/* What the keys change. */
typedef struct {
    f32 num; /* parts at once */
    f32 wait;
    f32 waitRange;
    f32 radius; /* 0xC */
    f32 radiusRange;
    f32 life; /* 0x14: in seconds */
    f32 lifeRange;
    f32 late;
    CoronaRange speed; /* 0x20 */
    CoronaRange width; /* 0x38 */
    CoronaRange length; /* 0x50 */
    f32 pulse; /* 0x68 */
    f32 pulseTo;
    f32 pulseTime;
    f32 bend; /* 0x74 */
    f32 tilt;
    f32 tiltRange;
    f32 angleStep; /* 0x80 */
    f32 angleStepRange;
    CoronaRange roll; /* 0x88 */
} CoronaSet; /* 0xA0 */

typedef struct {
    f32 num;
    f32 radius;
    f32 life;
    f32 speed;
    f32 width;
    f32 length;
    f32 pulse;
    f32 bend;
    f32 tilt;
    f32 angleStep;
    f32 roll;
} CoronaKey; /* 0x2C: factors */

typedef struct {
    f32 time; /* in seconds */
    f32 mid; /* where the second key is, 0 to 1 */
} CoronaTime;

typedef struct {
    u8 unk0;
    u8 facesView;
    u8 unk2;
    u8 shape;
    u8 isCentered;
    u8 pulsesRandom;
    u8 unk6;
    u8 frameKind;
    u8 colorKind; /* 0x8 */
    u8 layer;
    u8 unkA[2];
    f32 fadeIn; /* in pictures */
    f32 fadeOut; /* 0x10 */
    s32 cols;
    s32 rows;
    f32 frameTime;
    CoronaTime time; /* 0x20 */
    CoronaSet set; /* 0x28 */
    CoronaKey key[3]; /* 0xC8 */
} CoronaDesc; /* 0x14C */

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} CoronaVec;

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} CoronaPos;

typedef struct {
    u8 unk0[0x10];
    CoronaVec from;
    CoronaVec fromRange;
    CoronaVec to; /* 0x30 */
    CoronaVec toRange;
    CoronaVec mix[5]; /* 0x50: colours to choose from */
    CoronaVec mixRange[5]; /* 0xA0 */
} CoronaColor; /* 0xF0 */

typedef struct {
    TexEntry entry[16];
    s32 num;
    s32 isSent;
} CoronaTex; /* 0x108 */

typedef struct {
    f32 time; /* in seconds, 0: no end */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    CoronaTex *tex;
    CoronaDesc *desc;
    CoronaColor *color;
    s32 side; /* 0x40 */
} CoronaParam; /* 0x50 */

typedef struct {
    CoronaPart *first;
    CoronaPart *last;
    CoronaParam param; /* 0x10 */
    s32 flags; /* 0x60 */
    u8 kind;
    s32 num;
    CoronaSet set; /* 0x6C */
    f32 age; /* 0x10C */
    f32 end;
    f32 mid;
    f32 time; /* 0x118 */
    f32 wait;
    f32 delay; /* 0x120 */
    f32 rest;
    VuMtx mtx; /* 0x130 */
    VuMtx turn;
    f32 pitch; /* 0x1B0 */
    f32 yaw;
    s32 unk1B8;
    s32 frameNum;
    f32 colSize; /* 0x1C0 */
    f32 rowSize;
    TexEntry image; /* 0x1C8 */
    TexEntry clut;
    u64 tex0; /* 0x1E8 */
} CoronaWork; /* 0x1F0 */

typedef struct {
    CoronaPart *part;
    s32 cur;
    s32 num;
} CoronaMain; /* 0xC */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} CoronaPacket; /* 0x90 */

void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

CoronaPart *CoronaPart_Add(CoronaWork *work);
void CoronaPart_Remove(CoronaWork *work, CoronaPart *part);
void CoronaPart_RemoveAll(CoronaWork *work);
void Corona_UseTex(CoronaWork *work, CoronaTex *tex, s32 image, s32 clut);
void Corona_SetEnd(CoronaWork *work, CoronaParam *param);
void Corona_Blend(f32 *out, f32 *in, f32 a, f32 b, f32 rate, s32 num);
void Corona_UpdateSet(CoronaWork *work, CoronaParam *param);
s32 Corona_AddRing(CoronaWork *work, CoronaParam *param, f32 num);
void Corona_Start(CoronaWork *work, CoronaParam *param);
void Corona_UpdateParts(CoronaWork *work, CoronaParam *param);
void Corona_Step(CoronaWork *work, CoronaParam *param);
void Corona_DrawStrips(CoronaWork *work, CoronaParam *param, CoronaDesc *desc);
void Corona_DrawFlat(CoronaWork *work, CoronaParam *param, CoronaDesc *desc);
s32 Corona_IsOff(s32 x, s32 y, s32 z);
void Corona_DrawSprite(CoronaWork *work, CoronaPart *part, f32 width, f32 height, EmitVec color, u64 tex0);
void Corona_DrawSquares(CoronaWork *work, CoronaParam *param);
void Corona_DrawSprites(CoronaWork *work, CoronaParam *param);
void Corona_SendTex(CoronaWork *work, CoronaParam *param);
void Corona_Init(EftTask *task, void *param);
void Corona_Term(EftTask *task);
void Corona_Update(EftTask *task);
void Corona_PostUpdate(EftTask *task);
void Corona_Reset(EftTask *task);
void Corona_Draw(EftTask *task);
void CoronaMain_Init(EftTask *task, void *param);
void CoronaMain_Term(EftTask *task);
void CoronaMain_Update(EftTask *task);
void CoronaMain_Reset(EftTask *task);
EftTask *Corona_Create(CoronaParam *param);
s32 Corona_Stop(EftTask *task);
s32 Corona_End(EftTask *task);
s32 Corona_IsReady(EftTask *task);
s32 Corona_SetPos(EftTask *task, f32 *pos);
s32 Corona_MoveTo(EftTask *task, f32 *pos);
s32 Corona_SetScale(EftTask *task, f32 size);
s32 Corona_SetDir(EftTask *task, f32 *dir);
s32 Corona_SetDelay(EftTask *task, f32 delay);
s32 Corona_SetRest(EftTask *task, f32 rest);
s32 Corona_SetTex(EftTask *task, CoronaTex *tex, s32 image, s32 clut);
s32 Corona_SetOneView(EftTask *task);
s32 Corona_SetKind(EftTask *task, s32 kind);

EftClass gCoronaMainClass = { CoronaMain_Update, CoronaMain_Init, CoronaMain_Term, NULL, CoronaMain_Reset };
EftClass gCoronaClass = { Corona_Update, Corona_Init, Corona_Term, Corona_PostUpdate, Corona_Reset, Corona_Draw };

CoronaMain *gCorona = NULL;
EftGroup *gCoronaGroup = NULL;

CoronaPart *CoronaPart_Add(CoronaWork *work) {
    CoronaPart *part = NULL;
    s32 idx = gCorona->cur;
    s32 i;

    for (i = 0; i < CORONA_PART_MAX; i++) {
        if (gCorona->part[idx].flags == 0) {
            part = &gCorona->part[idx];
            part->next = NULL;
            part->prev = NULL;
            gCorona->cur = idx + 1;
            if (gCorona->cur >= CORONA_PART_MAX) {
                gCorona->cur = 0;
            }
            gCorona->num++;
            break;
        }
        idx++;
        if (idx >= CORONA_PART_MAX) {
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

void CoronaPart_Remove(CoronaWork *work, CoronaPart *part) {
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
    gCorona->num--;
}

void CoronaPart_RemoveAll(CoronaWork *work) {
    CoronaPart *part;
    CoronaPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        part->flags = 0;
        gCorona->num--;
    }
    work->first = NULL;
    work->last = NULL;
}

void Corona_UseTex(CoronaWork *work, CoronaTex *tex, s32 image, s32 clut) {
    work->image = ((TexEntry *)tex)[image];
    work->clut = ((TexEntry *)tex)[clut];
}

void Corona_SetEnd(CoronaWork *work, CoronaParam *param) {
    CoronaTime *time = &param->desc->time;

    work->end = time->time * 30.0f;
    work->mid = work->end * time->mid;
}

/* Scales `num` values by a factor between two. */
void Corona_Blend(f32 *out, f32 *in, f32 a, f32 b, f32 rate, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        f32 y = in[i] * b;
        f32 x = in[i] * a;

        out[i] = x + (y - x) * rate;
    }
}

void Corona_UpdateSet(CoronaWork *work, CoronaParam *param) {
    CoronaDesc *desc = param->desc;
    CoronaSet *set = &desc->set;
    CoronaKey *a;
    CoronaKey *b;
    f32 rate;

    if (work->age >= work->end) {
        work->set = *set;
        return;
    }
    if (work->age < work->mid) {
        rate = work->age / work->mid;
        a = &desc->key[0];
        b = &desc->key[1];
    } else {
        f32 end = work->end - work->mid;
        f32 age = work->age - work->mid;

        a = &desc->key[1];
        b = &desc->key[2];
        rate = age / end;
    }
    Corona_Blend(&work->set.num, &set->num, a->num, b->num, rate, 3);
    Corona_Blend(&work->set.radius, &set->radius, a->radius, b->radius, rate, 2);
    Corona_Blend(&work->set.life, &set->life, a->life, b->life, rate, 3);
    Corona_Blend(&work->set.speed.from, &set->speed.from, a->speed, b->speed, rate, 6);
    Corona_Blend(&work->set.width.from, &set->width.from, a->width, b->width, rate, 6);
    Corona_Blend(&work->set.length.from, &set->length.from, a->length, b->length, rate, 6);
    Corona_Blend(&work->set.pulse, &set->pulse, a->pulse, b->pulse, rate, 2);
    work->set.pulseTime = set->pulseTime;
    Corona_Blend(&work->set.bend, &set->bend, a->bend, b->bend, rate, 1);
    Corona_Blend(&work->set.tilt, &set->tilt, a->tilt, b->tilt, rate, 2);
    Corona_Blend(&work->set.angleStep, &set->angleStep, a->angleStep, b->angleStep, rate, 2);
    Corona_Blend(&work->set.roll.from, &set->roll.from, a->roll, b->roll, rate, 6);
    work->age += 1.0f;
}

s32 Corona_AddRing(CoronaWork *work, CoronaParam *param, f32 num) {
    CoronaDesc *desc = param->desc;
    f32 *radius = &work->set.radius;
    f32 *life = &work->set.life;
    CoronaRange *speed = &work->set.speed;
    CoronaRange *width = &work->set.width;
    CoronaRange *length = &work->set.length;
    f32 *pulse = &work->set.pulse;
    f32 *bend = &work->set.bend;
    f32 *tilt = &work->set.tilt;
    f32 *angleStep = &work->set.angleStep;
    CoronaRange *roll = &work->set.roll;
    CoronaColor *color = param->color;
    f32 angle = 0.0f;
    f32 step = TWO_PI / num;
    s32 left;
    VuMtx m;
    VuVec out;
    CoronaPart *part;
    f32 value;

    for (left = num; left > 0; left--) {
        part = CoronaPart_Add(work);
        if (part == NULL) {
            return 0;
        }
        part->flags |= PART_ON;
        part->life = (life[0] + life[1] * RAND()) * 30.0f;
        part->age = 0.0f;
        part->lateFrom = part->life * life[2];
        part->fadeFrom = part->life - desc->fadeOut;
        part->pulse = 0.0f;
        part->pulseMax = pulse[2] * 30.0f;
        if (desc->pulsesRandom == 1) {
            part->pulse = part->pulseMax * RAND();
        }
        part->pulseGain = pulse[1] - pulse[0];
        part->layer = desc->layer;
        switch (desc->frameKind) {
        case 0:
            part->frame = 0;
            break;
        case 1:
            part->frame = rand() % work->frameNum;
            break;
        }
        if (!(work->flags & CORONA_FRAMES)) {
            part->uv[0] = 0.0f;
            part->uv[1] = 1.0f;
            part->uv[2] = 0.0f;
            part->uv[3] = 1.0f;
        }
        part->radius = radius[0] + radius[1] * RAND();
        part->radius *= param->size;
        Vec4_Set(part->from, 0.0f, -part->radius, 0.0f, 1.0f);
        Vec4_Set(part->move, 0.0f, 0.0f, 0.0f, 1.0f);
        part->angle = angle + step * RAND();
        WRAP_ANGLE(part->angle);
        part->angleStep = angleStep[0] + angleStep[1] * RAND();
        WRAP_ANGLE(part->angleStep);
        Mtx_RotateZ(m, work->mtx, part->angle);
        Mtx_MulVec4(part->from, m, part->from);
        if (!desc->facesView) {
            Mtx_MulVec4(part->from, work->turn, part->from);
        }
        angle += step;
        WRAP_ANGLE(angle);
        Vec4_Set(part->way, 0.0f, 0.0f, 1.0f, 1.0f);
        part->tilt = tilt[0] + tilt[1] * RAND();
        WRAP_ANGLE(part->tilt);
        Mtx_RotateX(m, work->mtx, part->tilt);
        Mtx_RotateZ(m, m, part->angle);
        Mtx_MulVec4(part->way, m, part->way);
        Mtx_MulVec4(part->way, work->turn, part->way);
        Vec4_Set(part->bend, 0.0f, 0.0f, 0.0f, 1.0f);
        Vec3_Cross(part->side, part->from, part->way);
        Vec3_Normalize(part->side, part->side);
        Vec3_Normalize(out, part->from);
        Vec3_Sub(part->bendStep, param->dir, out);
        part->bendStep[3] = 1.0f;
        Vec3_Normalize(part->bendStep, part->bendStep);
        Vec3_Scale(part->bendStep, part->bendStep, bend[0]);
        if (desc->colorKind == 3) {
            s32 idx = rand() % 5;

            part->color[0] = color->mixRange[idx].x * RAND();
            part->color[1] = color->mixRange[idx].y * RAND();
            part->color[2] = color->mixRange[idx].z * RAND();
            Vec3_Add(part->color, part->color, &color->mix[idx].x);
            part->color[3] = 0.0f;
            part->colorStep[0] = 0.0f;
            part->colorStep[1] = 0.0f;
            part->colorStep[2] = 0.0f;
            value = color->mix[idx].w + color->mixRange[idx].w * RAND();
            part->colorStep[3] = value / desc->fadeIn;
        } else {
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
        }
        part->speed = speed->from + speed->fromRange * RAND();
        part->width = width->from + width->fromRange * RAND();
        part->length = length->from + length->fromRange * RAND();
        part->roll = roll->from + roll->fromRange * RAND();
        part->rollStep = roll->to + roll->toRange * RAND();
        if (part->flags & PART_TURNS_BACK) {
            part->rollStep = -part->rollStep;
        }
        part->speed *= param->size;
        part->width *= param->size;
        part->length *= param->size;
        STEP_TO(part->speedStep, speed->to + speed->toRange * RAND(), part->speed, part->lateFrom);
        STEP_TO(part->widthStep, width->to + width->toRange * RAND(), part->width, part->lateFrom);
        STEP_TO(part->lengthStep, length->to + length->toRange * RAND(), part->length, part->lateFrom);
        Vec4_Scale(part->colorStep, part->colorStep, 1.0f);
        work->num++;
    }
    return 1;
}

void Corona_Start(CoronaWork *work, CoronaParam *param) {
    CoronaDesc *desc = param->desc;

    work->flags |= CORONA_READY;
    if (param->time <= 0.0f) {
        work->flags |= CORONA_ENDLESS;
    } else {
        work->time = param->time * 30.0f;
    }
    if (desc->facesView == 1) {
        Vec4_Set(param->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    }
    Mtx_StoreIdentity(work->mtx);
    work->pitch = asinf(-param->dir[1]);
    work->yaw = atan2f(param->dir[0], param->dir[2]);
    Mtx_RotateX(work->turn, work->mtx, work->pitch);
    Mtx_RotateY(work->turn, work->turn, work->yaw);
    Corona_SetEnd(work, param);
    work->frameNum = desc->cols * desc->rows;
    if (work->frameNum >= 2) {
        work->flags |= CORONA_FRAMES;
        work->colSize = 1.0f / desc->cols;
        work->rowSize = 1.0f / desc->rows;
    }
    Corona_UseTex(work, param->tex, param->texIdx, param->texIdx);
}

void Corona_UpdateParts(CoronaWork *work, CoronaParam *param) {
    CoronaDesc *desc = param->desc;
    CoronaRange *speed = &work->set.speed;
    CoronaRange *width = &work->set.width;
    CoronaRange *length = &work->set.length;
    f32 *bend = &work->set.bend;
    f32 *pulse = &work->set.pulse;
    CoronaRange *roll = &work->set.roll;
    CoronaPart **link;
    CoronaPart *part;
    VuMtx m;
    VuVec out;
    f32 left;
    f32 scale;
    f32 value;

    link = &work->first;
    while (*link != NULL) {
        part = *link;
        if (part->age < part->life) {
            Vec3_Add(part->dir, part->way, part->bend);
            Vec3_Normalize(part->dir, part->dir);
            Vec3_ScaleAdd(part->move, part->dir, part->speed, part->move);
            Vec3_Add(part->rel, part->from, part->move);
            Vec3_Add(part->pos, part->rel, param->pos);
            Vec3_Add(part->bend, part->bend, part->bendStep);
            if (part->angleStep > 0.0f || part->angleStep < 0.0f) {
                part->angle += part->angleStep;
                WRAP_ANGLE(part->angle);
                Vec4_Set(part->from, 0.0f, -part->radius, 0.0f, 1.0f);
                Mtx_RotateZ(m, work->mtx, part->angle);
                Mtx_MulVec4(part->from, m, part->from);
                Mtx_MulVec4(part->from, work->turn, part->from);
                Vec4_Set(part->way, 0.0f, 0.0f, 1.0f, 1.0f);
                Mtx_RotateX(m, work->mtx, part->tilt);
                Mtx_RotateZ(m, m, part->angle);
                Mtx_MulVec4(part->way, m, part->way);
                Mtx_MulVec4(part->way, work->turn, part->way);
                Vec4_Set(part->bend, 0.0f, 0.0f, 0.0f, 1.0f);
                Vec3_Cross(part->side, part->from, part->way);
                Vec3_Normalize(part->side, part->side);
                Vec3_Normalize(out, part->from);
                Vec3_Sub(part->bendStep, param->dir, out);
                part->bendStep[3] = 1.0f;
                Vec3_Normalize(part->bendStep, part->bendStep);
                Vec3_Scale(part->bendStep, part->bendStep, bend[0]);
            }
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
                STEP_TO(part->speedStep, speed->last + speed->lastRange * RAND(), part->speed, left);
                STEP_TO(part->widthStep, width->last + width->lastRange * RAND(), part->width, left);
                STEP_TO(part->lengthStep, length->last + length->lastRange * RAND(), part->length, left);
                part->rollStep = roll->last + roll->lastRange * RAND();
                if (part->flags & PART_TURNS_BACK) {
                    part->rollStep = -part->rollStep;
                }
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
            part->roll += part->rollStep;
            WRAP_ANGLE(part->roll);
            scale = pulse[0] + part->pulseGain * (part->pulse / part->pulseMax);
            part->curWidth = part->width * scale;
            part->curLength = part->length * scale;
            Vec4_Copy(part->curDir, part->dir);
            Vec4_Copy(part->curSide, part->side);
            if (!(part->flags & PART_SHRINKS)) {
                part->pulse += 1.0f;
                if (part->pulse >= part->pulseMax) {
                    part->pulse = part->pulseMax;
                    part->flags |= PART_SHRINKS;
                }
            } else {
                part->pulse -= 1.0f;
                if (part->pulse <= 0.0f) {
                    part->pulse = 0.0f;
                    part->flags &= ~PART_SHRINKS;
                }
            }
            if (work->flags & CORONA_FRAMES) {
                part->uv[0] = part->frame % desc->cols * work->colSize;
                part->uv[1] = part->uv[0] + work->colSize;
                part->uv[2] = part->frame / desc->cols * work->rowSize;
                part->uv[3] = part->uv[2] + work->rowSize;
                part->frameTime += RAND();
                if (part->frameTime >= desc->frameTime) {
                    part->frameTime -= desc->frameTime;
                    part->frame += 1.0f;
                    if (part->frame >= work->frameNum) {
                        part->frame = 0;
                    }
                }
            }
            part->age += 1.0f;
            link = &part->next;
        } else {
            CoronaPart_Remove(work, part);
            part->flags = 0;
            work->num--;
            link = &part->next;
        }
    }
}

void Corona_Step(CoronaWork *work, CoronaParam *param) {
    f32 *num = &work->set.num;

    if ((work->flags & CORONA_STOPS) && work->rest <= 0.0f) {
        if (work->num <= 0) {
            work->flags |= CORONA_OVER;
        }
    } else if (work->delay <= 0.0f) {
        Corona_UpdateSet(work, param);
        if (!(work->wait <= 0.0f)) {
            work->wait -= 1.0f;
        } else {
            Corona_AddRing(work, param, num[0]);
            work->wait = num[1] + num[2] * RAND();
        }
    } else {
        work->delay -= 1.0f;
    }
    if ((work->flags & CORONA_STOPS) && work->rest > 0.0f) {
        work->rest -= 1.0f;
    }
    Corona_UpdateParts(work, param);
    if (!(work->flags & CORONA_ENDLESS) && work->delay <= 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->flags |= CORONA_STOPS;
        }
    }
}

void Corona_DrawStrips(CoronaWork *work, CoronaParam *param, CoronaDesc *desc) {
    s32 isOff;
    VuVec quad[4];
    VuVec eye;
    VuVec side;
    CoronaVec st[4];
    CoronaVec stq[4];
    VuVec half;
    VuVec along;
    CoronaPos pos[4];
    s32 color[4];
    s32 corner[4][2] = { { 0, 2 }, { 1, 2 }, { 0, 3 }, { 1, 3 } };
    CoronaPart **link;
    CoronaPart *part;
    CoronaPacket *packet;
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
        Vec3_Sub(side, part->pos, eye);
        Vec3_Cross(side, part->curDir, side);
        Vec3_Normalize(side, side);
        Vec3_Scale(half, side, part->curWidth);
        Vec3_Add(quad[0], part->pos, half);
        Vec3_Sub(quad[1], part->pos, half);
        if (!desc->isCentered) {
            Vec3_Scale(along, part->curDir, part->length);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
        } else {
            Vec3_Scale(along, part->curDir, part->length * 0.5f);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
            Vec3_Sub(quad[0], quad[0], along);
            Vec3_Sub(quad[1], quad[1], along);
        }
        isOff = !Vu0Cur_ProjectPoints((s32 *)pos, quad, 4, 1);
        if (isOff) {
            continue;
        }
        packet = (CoronaPacket *)gPacketCur;
        gPacketCur += sizeof(CoronaPacket);
        if (packet == NULL) {
            break;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = 0xE400000000008001;
        packet->gifRegs = 0x42142142142160;
        for (i = 0; i < 4; i++) {
            st[i].x = part->uv[corner[i][0]];
            st[i].y = part->uv[corner[i][1]];
            inv = 1.0f / pos[i].w;
            Vec3_Scale(&stq[i].x, &st[i].x, inv);
        }
        Vec4_ToInt(color, part->color);
        z = (pos[0].z + pos[2].z + (pos[3].z + pos[1].z)) >> 10;
        if (work->flags & CORONA_ONE_VIEW) {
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
        packet->tex0 = work->tex0;
        Packet_Add(packet, z, part->layer);
    }
}

void Corona_DrawFlat(CoronaWork *work, CoronaParam *param, CoronaDesc *desc) {
    s32 isOff;
    VuVec quad[4];
    CoronaVec st[4];
    CoronaVec stq[4];
    VuVec half;
    VuVec along;
    CoronaPos pos[4];
    s32 color[4];
    s32 corner[4][2] = { { 0, 2 }, { 1, 2 }, { 0, 3 }, { 1, 3 } };
    CoronaPart **link;
    CoronaPart *part;
    CoronaPacket *packet;
    f32 inv;
    s32 z;
    s32 i;

    for (i = 0; i < 4; i++) {
        st[i].x = i % 2;
        st[i].y = i / 2;
        st[i].z = 1.0f;
        st[i].w = 0.0f;
        Vec4_Set(quad[i], 0.0f, 0.0f, 0.0f, 1.0f);
    }
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Vec3_Scale(half, part->curSide, part->curWidth);
        Vec3_Add(quad[0], part->pos, half);
        Vec3_Sub(quad[1], part->pos, half);
        if (!desc->isCentered) {
            Vec3_Scale(along, part->curDir, part->length);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
        } else {
            Vec3_Scale(along, part->curDir, part->length * 0.5f);
            Vec3_Add(quad[2], quad[0], along);
            Vec3_Add(quad[3], quad[1], along);
            Vec3_Sub(quad[0], quad[0], along);
            Vec3_Sub(quad[1], quad[1], along);
        }
        isOff = !Vu0Cur_ProjectPoints((s32 *)pos, quad, 4, 1);
        if (isOff) {
            continue;
        }
        packet = (CoronaPacket *)gPacketCur;
        gPacketCur += sizeof(CoronaPacket);
        if (packet == NULL) {
            break;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = 0xE400000000008001;
        packet->gifRegs = 0x42142142142160;
        for (i = 0; i < 4; i++) {
            st[i].x = part->uv[corner[i][0]];
            st[i].y = part->uv[corner[i][1]];
            inv = 1.0f / pos[i].w;
            Vec3_Scale(&stq[i].x, &st[i].x, inv);
        }
        Vec4_ToInt(color, part->color);
        z = (pos[0].z + pos[2].z + (pos[3].z + pos[1].z)) >> 10;
        if (work->flags & CORONA_ONE_VIEW) {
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
        packet->tex0 = work->tex0;
        Packet_Add(packet, z, part->layer);
    }
}

s32 Corona_IsOff(s32 x, s32 y, s32 z) {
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

static __inline__ void Corona_AddSprite(s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, s32 z,
                                        f32 *color, f32 s0, f32 t0, f32 s1, f32 t1, u64 tex0, s32 order,
                                        CoronaPart *part) {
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
 * `zoom` is inferred as well: a constant that is made a whole number at run time gives the registers of `part` and `ax`.
 */
void Corona_DrawSprite(CoronaWork *work, CoronaPart *part, f32 width, f32 height, EmitVec color, u64 tex0) {
    VuMtx m;
    VuVec aspect = { 1.0f, 1.16666667f, 1.0f, 1.0f };
    f32 viewScale = gCamera->scale;
    VuVec pos;
    VuVec a;
    VuVec b;
    s32 at[4];
    s32 cornerA[4];
    s32 cornerB[4];
    f32 roll;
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
    f32 zoom = 1.0f;
    u32 one;
    s32 moveX = 0;
    s32 moveY = 0;

    pos[0] = part->pos[0];
    pos[1] = part->pos[1];
    pos[2] = part->pos[2];
    pos[3] = 1.0f;
    func_00312F18(at, gCamera->toScreen, pos, 1);
    order = at[2] >> 8;
    one = zoom * 4096.0f;
    w = width * 32.0f;
    h = height * 32.0f;
    scale = viewScale * one / at[3];
    w = w * scale >> 12;
    h = h * scale >> 12;
    if (w < 2 || h < 2) {
        return;
    }
    roll = part->roll;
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
    sceVu0RotMatrixZ(m, m, roll);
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
    if (Corona_IsOff(x - ax, y - ay, z)) {
        return;
    }
    bx = cornerB[0];
    by = cornerB[1];
    if (Corona_IsOff(x + bx, y + by, z)) {
        return;
    }
    if (Corona_IsOff(x - bx, y - by, z)) {
        return;
    }
    if (Corona_IsOff(x + ax, y + ay, z)) {
        return;
    }
    if (work->flags & CORONA_ONE_VIEW) {
        z = SPRITE_Z_FRONT;
        at[2] = z;
    }
    Corona_AddSprite((x - ax) + (moveX << 4), (y - ay) + (moveY << 4), (x + bx) + (moveX << 4),
                     (y + by) + (moveY << 4), (x - bx) + (moveX << 4), (y - by) + (moveY << 4),
                     (x + ax) + (moveX << 4), (y + ay) + (moveY << 4), z, &color.x, part->uv[0],
                     part->uv[2], part->uv[1], part->uv[3], tex0, order, part);
}

void Corona_DrawSquares(CoronaWork *work, CoronaParam *param) {
    CoronaPart *part;
    CoronaPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Corona_DrawSprite(work, part, part->curLength, part->curLength, *(EmitVec *)part->color, work->tex0);
    }
}

void Corona_DrawSprites(CoronaWork *work, CoronaParam *param) {
    CoronaPart *part;
    CoronaPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Corona_DrawSprite(work, part, part->curWidth, part->curLength, *(EmitVec *)part->color, work->tex0);
    }
}

void Corona_SendTex(CoronaWork *work, CoronaParam *param) {
    s32 mask = 1 << param->texIdx;

    if (!(param->tex->isSent & mask)) {
        work->tex0 = EftTex_AddImage(&work->image, 1, 0);
        work->tex0 |= EftTex_AddClut(&work->clut) << 37;
        param->tex->entry[param->texIdx].tex0 = work->tex0;
        param->tex->isSent |= 1 << param->texIdx;
    } else {
        work->tex0 = param->tex->entry[param->texIdx].tex0;
    }
}

void Corona_Init(EftTask *task, void *param) {
    CoronaWork *work = task->work;

    memset(work, 0, sizeof(CoronaWork));
    work->param = *(CoronaParam *)param;
    Corona_Start(work, &work->param);
}

void Corona_Term(EftTask *task) {
    CoronaWork *work = task->work;

    work->flags = 0;
    CoronaPart_RemoveAll(work);
}

void Corona_Update(EftTask *task) {
    CoronaWork *work = task->work;
    CoronaParam *param = &work->param;

    if (!BtlScene_IsEffectStopped(param->side, work->kind)) {
        Corona_Step(work, param);
    }
    if (work->flags & CORONA_OVER) {
        EftTask_End(task);
    } else {
        Corona_SendTex(work, param);
    }
}

void Corona_PostUpdate(EftTask *task) {
}

void Corona_Reset(EftTask *task) {
    EftTask_End(task);
}

void Corona_Draw(EftTask *task) {
    CoronaWork *work = task->work;
    CoronaParam *param = &work->param;
    CoronaDesc *desc = param->desc;
    CoronaPart *part;
    CoronaPart **link;
    VuVec dir;

    if (BtlScene_IsEffectHidden(param->side, work->kind)) {
        return;
    }
    if ((work->flags & CORONA_ONE_VIEW) && !BtlScene_IsCharInView(param->side)) {
        return;
    }
    if (desc->facesView == 1) {
        Vec4_Sub(dir, gCamera->pos, param->pos);
        dir[3] = 1.0f;
        Vec3_Normalize(dir, dir);
        work->pitch = asinf(-dir[1]);
        work->yaw = atan2f(dir[0], dir[2]);
        Mtx_RotateX(work->turn, work->mtx, work->pitch);
        Mtx_RotateY(work->turn, work->turn, work->yaw);
        for (link = &work->first; *link != NULL; link = &part->next) {
            part = *link;
            Vec3_Add(part->pos, part->from, part->move);
            Mtx_MulVec4(part->pos, work->turn, part->pos);
            Vec3_Add(part->pos, part->pos, param->pos);
            Mtx_MulVec4(part->curDir, work->turn, part->dir);
            Mtx_MulVec4(part->curSide, work->turn, part->side);
        }
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(gCamera->toScreen);
    switch (desc->shape) {
    case 1:
        Corona_DrawSquares(work, param);
        break;
    case 2:
        Corona_DrawSprites(work, param);
        break;
    case 0:
        Corona_DrawStrips(work, param, desc);
        break;
    case 3:
        Corona_DrawFlat(work, param, desc);
        break;
    }
    Vu0Cur_Pop();
}

void CoronaMain_Init(EftTask *task, void *param) {
    gCorona = EftHeap_Alloc(EftHeap_GetCur(), sizeof(CoronaMain));
    memset(gCorona, 0, sizeof(CoronaMain));
    gCorona->part = EftHeap_Alloc(EftHeap_GetCur(), sizeof(CoronaPart) * CORONA_PART_MAX);
    memset(gCorona->part, 0, sizeof(CoronaPart) * CORONA_PART_MAX);
    gCoronaGroup = EftTask_MakeGroup(task, CORONA_MAX, sizeof(CoronaWork));
}

void CoronaMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gCorona->part);
    EftHeap_Free(EftHeap_GetCur(), gCorona);
    gCorona = NULL;
}

void CoronaMain_Update(EftTask *task) {
}

void CoronaMain_Reset(EftTask *task) {
}

EftTask *Corona_Create(CoronaParam *param) {
    CoronaParam copy = *param;

    return EftTask_Add(gCoronaGroup, &gCoronaClass, &copy);
}

s32 Corona_Stop(EftTask *task) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    work->flags |= CORONA_STOPS;
    return 1;
}

s32 Corona_End(EftTask *task) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    work->flags |= CORONA_OVER;
    return 1;
}

/* 0: it has ended. */
s32 Corona_IsReady(EftTask *task) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    return 1;
}

s32 Corona_SetPos(EftTask *task, f32 *pos) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

/* Without leaving the parts behind. */
s32 Corona_MoveTo(EftTask *task, f32 *pos) {
    CoronaWork *work;
    CoronaPart *part;
    CoronaPart **link;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Vec3_Add(part->pos, part->rel, work->param.pos);
    }
    return 1;
}

s32 Corona_SetScale(EftTask *task, f32 size) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    work->param.size = size;
    return 1;
}

s32 Corona_SetDir(EftTask *task, f32 *dir) {
    CoronaWork *work;
    CoronaParam *param;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    param = &work->param;
    if (param->desc->facesView == 1) {
        Vec4_Set(param->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    } else {
        Vec4_Copy(param->dir, dir);
    }
    work->pitch = asinf(-param->dir[1]);
    work->yaw = atan2f(param->dir[0], param->dir[2]);
    Mtx_RotateX(work->turn, work->mtx, work->pitch);
    Mtx_RotateY(work->turn, work->turn, work->yaw);
    return 1;
}

s32 Corona_SetDelay(EftTask *task, f32 delay) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    work->delay = delay;
    return 1;
}

/* How long it goes on after it was stopped. */
s32 Corona_SetRest(EftTask *task, f32 rest) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    work->rest = rest;
    return 1;
}

s32 Corona_SetTex(EftTask *task, CoronaTex *tex, s32 image, s32 clut) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    Corona_UseTex(work, tex, image, clut);
    return 1;
}

/* Only on the half of the screen of its fighter, in front. */
s32 Corona_SetOneView(EftTask *task) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    work->flags |= CORONA_ONE_VIEW;
    return 1;
}

s32 Corona_SetKind(EftTask *task, s32 kind) {
    CoronaWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Corona_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & CORONA_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}
