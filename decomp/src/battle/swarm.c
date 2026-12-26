#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/lib.h"

/*
 * Swarms: many small parts that fly away from a place, or gather at it, spread around a direction. How many there are
 * and how they look goes from one set of numbers to another. Used by the shots, the charging and the bodies of fighters.
 */

#define SWARM_MAX 40
#define SWARM_PART_MAX 700
#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define SPRITE_MAX 0xFFEF
#define SPRITE_Z_FRONT 0xFFFFFF

/* SwarmPart.flags */
#define PART_ON 0x1
#define PART_FULL 0x2 /* the colour is there */
#define PART_FADES 0x4
#define PART_LATE 0x8 /* goes to its last sizes */
#define PART_SHRINKS 0x10
#define PART_TURNS_BACK 0x20
#define PART_STAYS 0x40 /* does not follow the swarm any more */

/* SwarmWork.flags */
#define SWARM_READY 0x1
#define SWARM_STOPS 0x2
#define SWARM_OVER 0x4
#define SWARM_ENDLESS 0x8
#define SWARM_HAS_MID 0x10
#define SWARM_ONE_VIEW 0x20
#define SWARM_FRAMES 0x40
#define SWARM_LEAVES 0x80 /* the parts stay behind */
#define SWARM_UNK100 0x100
#define SWARM_CLIPS 0x200 /* cut at the borders of the view */

#define WRAP_ANGLE(x) \
    if ((x) > PI) { \
        (x) -= TWO_PI; \
    } else if ((x) < -PI) { \
        (x) += TWO_PI; \
    }

/* The same, with the borders themselves. */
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

typedef struct SwarmPart {
    s32 flags;
    u8 frame;
    u8 layer;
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
    f32 roll;
    f32 rollStep;
    f32 frameTime;
    VuVec move; /* 0x50: how far it flew */
    VuVec from; /* 0x60: where it began */
    VuVec rel; /* 0x70: against the swarm; where the swarm was when it stays */
    VuVec pos;
    VuVec dir; /* 0x90 */
    VuVec color;
    VuVec colorStep; /* 0xB0 */
    VuVec bend;
    f32 uv[4]; /* 0xD0: left, right, top, bottom */
    VuMtx mtx; /* 0xE0 */
    struct SwarmPart *next; /* 0x120 */
    struct SwarmPart *prev;
} SwarmPart; /* 0x130 */

typedef struct {
    f32 from;
    f32 fromRange;
    f32 to;
    f32 toRange;
    f32 last;
    f32 lastRange;
} SwarmRange; /* 0x18 */

/* What it begins with. */
typedef struct {
    f32 time; /* in seconds: until the numbers of SwarmDesc itself hold */
    u8 num;
    u8 numRange;
    SwarmRange speed; /* 0x8 */
    SwarmRange width; /* 0x20 */
    SwarmRange length; /* 0x38 */
} SwarmStart; /* 0x50 */

typedef struct {
    u8 unk0;
    u8 gathers;
    u8 isUpright;
    u8 shape;
    u8 colorKind; /* 0x4 */
    u8 isCentered;
    u8 fromKind;
    u8 turnsRandom;
    u8 layer; /* 0x8 */
    u8 num; /* parts at once */
    u8 numRange;
    u8 bendKind;
    SwarmStart start; /* 0xC */
    f32 wait; /* 0x5C */
    f32 spin; /* 0x60 */
    f32 spinRange;
    f32 life; /* 0x68: in seconds */
    f32 lifeRange;
    f32 late; /* 0x70 */
    SwarmRange speed; /* 0x74 */
    SwarmRange width; /* 0x8C */
    SwarmRange length; /* 0xA4 */
    f32 pulse; /* 0xBC */
    f32 pulseTo; /* 0xC0 */
    f32 pulseTime;
    f32 fadeIn; /* in pictures */
    f32 fadeOut;
    f32 bend; /* 0xD0 */
    f32 rise;
    f32 spread; /* 0xD8 */
    f32 spreadRange;
    f32 reach[4]; /* 0xE0: from, range, more from, more range */
    f32 lift; /* 0xF0 */
    f32 pitch;
    f32 pitchRange;
    f32 pitchStep;
    f32 pitchStepRange; /* 0x100 */
    f32 yaw;
    f32 yawRange;
    f32 yawStep;
    f32 yawStepRange; /* 0x110 */
    f32 turn;
    f32 turnRange;
    f32 turnStep;
    f32 turnStepRange; /* 0x120 */
    f32 gap;
    f32 gapRange;
    f32 roll;
    f32 rollRange; /* 0x130 */
    f32 rollStep;
    f32 rollStepRange;
    f32 rollLast;
    f32 rollLastRange; /* 0x140 */
    f32 startSpread;
    f32 startSpreadRange;
    f32 mid; /* 0x14C: where between the start and the end the middle is, 0 to 1 */
    f32 midShare; /* 0x150: how much of the change is done there */
    f32 stretch;
    u8 pulsesRandom; /* 0x158 */
    u8 unk159[3];
    s16 cols; /* 0x15C */
    s16 rows;
    f32 frameTime; /* 0x160 */
} SwarmDesc; /* 0x164 */

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} SwarmVec;

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} SwarmPos;

typedef struct {
    u8 unk0[0x10];
    SwarmVec from;
    SwarmVec fromRange;
    SwarmVec to; /* 0x30 */
    SwarmVec toRange;
} SwarmColor; /* 0x50 */

typedef struct {
    TexEntry entry[16];
    s32 num;
    s32 isSent;
} SwarmTex; /* 0x108 */

typedef struct {
    f32 time; /* in seconds, 0: no end */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    SwarmTex *tex;
    SwarmDesc *desc;
    SwarmColor *color;
    s32 side; /* 0x40 */
} SwarmParam; /* 0x50 */

typedef struct {
    SwarmPart *first;
    SwarmPart *last;
    SwarmParam param; /* 0x10 */
    s32 flags; /* 0x60 */
    u8 kind;
    s32 num;
    s32 frameNum;
    f32 colSize; /* 0x70 */
    f32 rowSize;
    f32 end;
    f32 age;
    f32 mid; /* 0x80 */
    f32 addNumStep; /* the changes until the end */
    f32 addNumRangeStep;
    f32 addNum;
    f32 addNumRange; /* 0x90 */
    SwarmRange speedStep;
    SwarmRange speed; /* 0xAC */
    SwarmRange widthStep;
    SwarmRange width; /* 0xDC */
    SwarmRange lengthStep;
    SwarmRange length; /* 0x10C */
    f32 spreadStep;
    f32 spreadRangeStep;
    f32 spread; /* 0x12C */
    f32 spreadRange;
    f32 time;
    f32 wait;
    f32 delay;
    f32 rest; /* 0x140 */
    VuVec target; /* 0x150 */
    VuVec targetDir;
    VuMtx targetTurn; /* 0x170 */
    VuVec angle; /* 0x1B0 */
    VuVec angleStep;
    VuMtx mtx; /* 0x1D0 */
    VuMtx turn; /* 0x210 */
    f32 pitch; /* 0x250 */
    f32 yaw;
    f32 spin;
    TexEntry image; /* 0x260 */
    TexEntry clut;
    u64 tex0; /* 0x280 */
} SwarmWork; /* 0x290 */

typedef struct {
    SwarmPart *part;
    s32 cur;
    s32 num;
} SwarmMain; /* 0xC */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} SwarmPacket; /* 0x90 */

void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

SwarmPart *SwarmPart_Add(SwarmWork *work);
void SwarmPart_Remove(SwarmWork *work, SwarmPart *part);
void SwarmPart_RemoveAll(SwarmWork *work);
void Swarm_UseTex(SwarmWork *work, SwarmTex *tex, s32 image, s32 clut);
void Swarm_SetEnd(SwarmWork *work, SwarmParam *param);
void SwarmRange_AddScaled(SwarmRange *out, SwarmRange *add, f32 rate);
void SwarmRange_Scale(SwarmRange *out, f32 rate);
void SwarmRange_Blend(SwarmRange *out, SwarmRange *from, SwarmRange *change, f32 rate);
void Swarm_UpdateSet(SwarmWork *work, SwarmParam *param);
s32 Swarm_AddParts(SwarmWork *work, SwarmParam *param, s32 num);
void Swarm_Start(SwarmWork *work, SwarmParam *param);
void Swarm_UpdateParts(SwarmWork *work, SwarmParam *param);
void Swarm_Emit(SwarmWork *work, SwarmParam *param);
void Swarm_Step(SwarmWork *work, SwarmParam *param);
void Swarm_DrawStrips(SwarmWork *work, SwarmParam *param, SwarmDesc *desc);
void Swarm_DrawClipped(SwarmWork *work, SwarmParam *param, SwarmDesc *desc);
s32 Swarm_IsOff(s32 x, s32 y, s32 z);
void Swarm_DrawSprite(SwarmWork *work, SwarmPart *part, f32 width, f32 height, EmitVec color, u64 tex0);
void Swarm_DrawSquares(SwarmWork *work, SwarmParam *param);
void Swarm_DrawSprites(SwarmWork *work, SwarmParam *param);
void Swarm_SendTex(SwarmWork *work, SwarmParam *param);
void Swarm_Init(EftTask *task, void *param);
void Swarm_Term(EftTask *task);
void Swarm_Update(EftTask *task);
void Swarm_PostUpdate(EftTask *task);
void Swarm_Reset(EftTask *task);
void Swarm_Draw(EftTask *task);
void SwarmMain_Init(EftTask *task, void *param);
void SwarmMain_Term(EftTask *task);
void SwarmMain_Update(EftTask *task);
void SwarmMain_Reset(EftTask *task);
EftTask *Swarm_Create(SwarmParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_End(EftTask *task);
s32 Swarm_IsReady(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_MoveTo(EftTask *task, f32 *pos);
s32 Swarm_SetTarget(EftTask *task, f32 *pos);
s32 Swarm_SetDir(EftTask *task, f32 *dir);
s32 Swarm_SetScale(EftTask *task, f32 size);
s32 Swarm_SetDelay(EftTask *task, f32 delay);
s32 Swarm_SetRest(EftTask *task, f32 rest);
s32 Swarm_SetTex(EftTask *task, SwarmTex *tex, s32 image, s32 clut);
s32 Swarm_SetOneView(EftTask *task);
s32 Swarm_SetLeaves(EftTask *task, u8 isOn);
s32 Swarm_SetUnk100(EftTask *task, u8 isOn);
s32 Swarm_SetKind(EftTask *task, s32 kind);
s32 Swarm_SetClips(EftTask *task, u8 isOn);

EftClass gSwarmMainClass = { SwarmMain_Update, SwarmMain_Init, SwarmMain_Term, NULL, SwarmMain_Reset };
EftClass gSwarmClass = { Swarm_Update, Swarm_Init, Swarm_Term, Swarm_PostUpdate, Swarm_Reset, Swarm_Draw };

SwarmMain *gSwarm = NULL;
EftGroup *gSwarmGroup = NULL;

SwarmPart *SwarmPart_Add(SwarmWork *work) {
    SwarmPart *part = NULL;
    s32 idx = gSwarm->cur;
    s32 i;

    for (i = 0; i < SWARM_PART_MAX; i++) {
        if (gSwarm->part[idx].flags == 0) {
            part = &gSwarm->part[idx];
            part->next = NULL;
            part->prev = NULL;
            gSwarm->cur = idx + 1;
            if (gSwarm->cur >= SWARM_PART_MAX) {
                gSwarm->cur = 0;
            }
            gSwarm->num++;
            break;
        }
        idx++;
        if (idx >= SWARM_PART_MAX) {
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

void SwarmPart_Remove(SwarmWork *work, SwarmPart *part) {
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
    gSwarm->num--;
}

void SwarmPart_RemoveAll(SwarmWork *work) {
    SwarmPart *part;
    SwarmPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        part->flags = 0;
        gSwarm->num--;
    }
    work->first = NULL;
    work->last = NULL;
}

void Swarm_UseTex(SwarmWork *work, SwarmTex *tex, s32 image, s32 clut) {
    work->image = ((TexEntry *)tex)[image];
    work->clut = ((TexEntry *)tex)[clut];
    work->param.texIdx = clut;
}

/* `out` = `a` - `b` */
#define RANGE_SUB(out, a, b) \
    (out).from = (a)->from - (b)->from; \
    (out).fromRange = (a)->fromRange - (b)->fromRange; \
    (out).to = (a)->to - (b)->to; \
    (out).toRange = (a)->toRange - (b)->toRange; \
    (out).last = (a)->last - (b)->last; \
    (out).lastRange = (a)->lastRange - (b)->lastRange

void Swarm_SetEnd(SwarmWork *work, SwarmParam *param) {
    SwarmDesc *desc = param->desc;
    SwarmRange *startSpeed = &desc->start.speed;
    SwarmRange *startWidth = &desc->start.width;
    SwarmRange *startLength = &desc->start.length;
    SwarmRange *speed = &desc->speed;
    SwarmRange *width = &desc->width;
    SwarmRange *length = &desc->length;

    work->end = desc->start.time * 30.0f;
    work->age = 0.0f;
    if (work->age < desc->mid) {
        work->mid = work->end * desc->mid;
        work->flags |= SWARM_HAS_MID;
    }
    if ((gBattle->flags & BATTLE_FLAG_SPLIT) && work->kind == 0) {
        s32 num = desc->num >> 1;
        s32 numRange = desc->numRange >> 1;
        s32 start = desc->start.num >> 1;
        s32 startRange = desc->start.numRange >> 1;

        if (num < 1) {
            num = 1;
        }
        if (start < 1) {
            start = 1;
        }
        work->addNumStep = num - start;
        work->addNumRangeStep = numRange - startRange;
    } else {
        work->addNumStep = desc->num - desc->start.num;
        work->addNumRangeStep = desc->num - desc->start.numRange; /* not desc->numRange */
    }
    RANGE_SUB(work->speedStep, speed, startSpeed);
    RANGE_SUB(work->widthStep, width, startWidth);
    RANGE_SUB(work->lengthStep, length, startLength);
    work->spreadStep = desc->spread - desc->startSpread;
    work->spreadRangeStep = desc->spreadRange - desc->startSpreadRange;
}

void SwarmRange_AddScaled(SwarmRange *out, SwarmRange *add, f32 rate) {
    out->from += add->from * rate;
    out->fromRange += add->fromRange * rate;
    out->to += add->to * rate;
    out->toRange += add->toRange * rate;
    out->last += add->last * rate;
    out->lastRange += add->lastRange * rate;
}

void SwarmRange_Scale(SwarmRange *out, f32 rate) {
    out->from *= rate;
    out->fromRange *= rate;
    out->to *= rate;
    out->toRange *= rate;
    out->last *= rate;
    out->lastRange *= rate;
}

void SwarmRange_Blend(SwarmRange *out, SwarmRange *from, SwarmRange *change, f32 rate) {
    out->from = from->from + change->from * rate;
    out->fromRange = from->fromRange + change->fromRange * rate;
    out->to = from->to + change->to * rate;
    out->toRange = from->toRange + change->toRange * rate;
    out->last = from->last + change->last * rate;
    out->lastRange = from->lastRange + change->lastRange * rate;
}

void Swarm_UpdateSet(SwarmWork *work, SwarmParam *param) {
    SwarmDesc *desc = param->desc;
    SwarmStart *start = &desc->start;

    if (work->age < work->end) {
        f32 num = start->num;
        f32 numRange = start->numRange;
        SwarmRange speed = start->speed;
        SwarmRange width = start->width;
        SwarmRange length = start->length;
        f32 spread = desc->startSpread;
        f32 spreadRange = desc->startSpreadRange;
        f32 numStep = work->addNumStep;
        f32 numRangeStep = work->addNumRangeStep;
        SwarmRange speedStep = work->speedStep;
        SwarmRange widthStep = work->widthStep;
        SwarmRange lengthStep = work->lengthStep;
        f32 spreadStep = work->spreadStep;
        f32 spreadRangeStep = work->spreadRangeStep;
        f32 rate;
        f32 share;

        if (work->flags & SWARM_HAS_MID) {
            if (work->age < work->mid) {
                rate = work->age / work->mid;
                share = desc->midShare;
            } else {
                f32 done = desc->midShare;

                rate = (work->age - work->mid) / (work->end - work->mid);
                share = 1.0f - done;
                num += numStep * done;
                numRange += numRangeStep * done;
                SwarmRange_AddScaled(&speed, &speedStep, done);
                SwarmRange_AddScaled(&width, &widthStep, done);
                SwarmRange_AddScaled(&length, &lengthStep, done);
                spread += spreadStep * done;
                spreadRange += spreadRangeStep * done;
            }
            numStep *= share;
            numRangeStep *= share;
            SwarmRange_Scale(&speedStep, share);
            SwarmRange_Scale(&widthStep, share);
            SwarmRange_Scale(&lengthStep, share);
            spreadStep *= share;
            spreadRangeStep *= share;
        } else {
            rate = work->age / work->end;
        }
        work->addNum = num + numStep * rate;
        work->addNumRange = numRange + numRangeStep * rate;
        SwarmRange_Blend(&work->speed, &speed, &speedStep, rate);
        SwarmRange_Blend(&work->width, &width, &widthStep, rate);
        SwarmRange_Blend(&work->length, &length, &lengthStep, rate);
        work->spread = spread + spreadStep * rate;
        work->spreadRange = spreadRange + spreadRangeStep * rate;
        work->age += 1.0f;
    } else {
        SwarmRange *speed = &desc->speed;
        SwarmRange *width = &desc->width;
        SwarmRange *length = &desc->length;

        if ((gBattle->flags & BATTLE_FLAG_SPLIT) && work->kind == 0) {
            work->addNum = desc->num >> 1;
            if (work->addNum < 1.0f) {
                work->addNum = 1.0f;
            }
            work->addNumRange = desc->numRange >> 1;
        } else {
            work->addNum = desc->num;
            work->addNumRange = desc->numRange;
        }
        work->speed = *speed;
        work->width = *width;
        work->length = *length;
        work->spread = desc->spread;
        work->spreadRange = desc->spreadRange;
    }
}

s32 Swarm_AddParts(SwarmWork *work, SwarmParam *param, s32 num) {
    SwarmDesc *desc = param->desc;
    SwarmColor *color = param->color;
    f32 *reach = desc->reach;
    s32 left;
    VuMtx m;
    VuVec out;
    SwarmPart *part;
    f32 value;

    for (left = num; left > 0; left--) {
        part = SwarmPart_Add(work);
        if (part == NULL) {
            return 0;
        }
        part->flags |= PART_ON;
        if (desc->turnsRandom == 1 && !(rand() & 1)) {
            part->flags |= PART_TURNS_BACK;
        }
        part->life = (desc->life + desc->lifeRange * RAND()) * 30.0f;
        part->age = 0.0f;
        part->lateFrom = part->life * desc->late;
        part->fadeFrom = part->life - desc->fadeOut;
        part->pulse = 0.0f;
        part->pulseMax = desc->pulseTime * 30.0f;
        if (desc->pulsesRandom == 1) {
            part->pulse = part->pulseMax * RAND();
        }
        part->pulseGain = desc->pulseTo - desc->pulse;
        part->layer = desc->layer;
        if (desc->isUpright == 1) {
            Vec4_Set(part->dir, 0.0f, desc->rise, 0.0f, 1.0f);
            Vec3_Normalize(part->dir, part->dir);
        } else {
            value = (work->spread - work->spreadRange) * 0.5f * RAND();
            value += work->spreadRange * 0.5f;
            Vec4_Set(part->dir, 0.0f, 0.0f, 1.0f, 1.0f);
            Mtx_RotateX(part->mtx, work->mtx, value);
            Mtx_RotateZ(part->mtx, part->mtx, work->spin);
            Mtx_MulVec4(part->dir, part->mtx, part->dir);
            part->dir[0] *= 1.0f + desc->stretch;
            Vec3_Normalize(part->dir, part->dir);
            Mtx_MulVec4(part->dir, work->turn, part->dir);
        }
        value = desc->gap + desc->gapRange * RAND();
        value *= param->size;
        Vec3_Scale(part->move, part->dir, value);
        part->move[3] = 1.0f;
        Vec4_Set(part->from, 0.0f, 0.0f, 0.0f, 1.0f);
        value = (reach[0] + reach[1] * RAND()) * RAND();
        value += (reach[2] + reach[3] * RAND()) * RAND();
        value *= param->size;
        switch (desc->fromKind) {
        case 0:
            Vec4_Set(part->from, 0.0f, 0.0f, value, 1.0f);
            Mtx_RotateX(m, work->mtx, work->angle[0]);
            Mtx_RotateY(m, m, work->angle[1]);
            Mtx_MulVec4(part->from, m, part->from);
            break;
        case 1:
            Vec4_Set(part->from, 0.0f, 0.0f, value, 1.0f);
            Mtx_RotateY(m, work->mtx, work->angle[1]);
            Mtx_MulVec4(part->from, m, part->from);
            break;
        case 2:
            Vec4_Set(part->from, 0.0f, value, 0.0f, 1.0f);
            Mtx_RotateY(m, work->mtx, work->angle[2]);
            Mtx_MulVec4(part->from, m, part->from);
            Mtx_MulVec4(part->from, work->turn, part->from);
            Vec3_ScaleAdd(part->from, param->dir, desc->lift * RAND(), part->from);
            break;
        case 3:
            Vec4_Set(part->from, 0.0f, value, 0.0f, 1.0f);
            Mtx_RotateY(m, work->mtx, work->angle[2]);
            Mtx_MulVec4(part->from, m, part->from);
            Mtx_MulVec4(part->from, work->targetTurn, part->from);
            Vec3_ScaleAdd(part->from, work->targetDir, desc->lift * RAND(), part->from);
            break;
        }
        switch (desc->bendKind) {
        case 0:
            Vec3_Sub(part->bend, param->dir, part->dir);
            part->bend[3] = 1.0f;
            Vec3_Normalize(part->bend, part->bend);
            Vec3_Scale(part->bend, part->bend, desc->bend);
            break;
        case 1:
            Vec3_Normalize(out, part->from);
            Vec3_Sub(part->bend, param->dir, out);
            part->bend[3] = 1.0f;
            Vec3_Normalize(part->bend, part->bend);
            Vec3_Scale(part->bend, part->bend, desc->bend);
            break;
        case 2:
            Vec3_Normalize(out, part->from);
            Vec3_Add(out, out, part->dir);
            Vec3_Normalize(out, out);
            Vec3_Sub(part->bend, param->dir, out);
            part->bend[3] = 1.0f;
            Vec3_Normalize(part->bend, part->bend);
            Vec3_Scale(part->bend, part->bend, desc->bend);
            break;
        }
        part->bend[1] += desc->rise;
        Vec4_Set(part->uv, 0.0f, 1.0f, 0.0f, 1.0f);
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
        part->speed = work->speed.from + work->speed.fromRange * RAND();
        part->width = work->width.from + work->width.fromRange * RAND();
        part->length = work->length.from + work->length.fromRange * RAND();
        part->roll = desc->roll + desc->rollRange * RAND();
        part->rollStep = desc->rollStep + desc->rollStepRange * RAND();
        if (part->flags & PART_TURNS_BACK) {
            part->rollStep = -part->rollStep;
        }
        part->speed *= param->size;
        part->width *= param->size;
        part->length *= param->size;
        STEP_TO(part->speedStep, work->speed.to + work->speed.toRange * RAND(), part->speed, part->lateFrom);
        STEP_TO(part->widthStep, work->width.to + work->width.toRange * RAND(), part->width, part->lateFrom);
        STEP_TO(part->lengthStep, work->length.to + work->length.toRange * RAND(), part->length, part->lateFrom);
        Vec4_Scale(part->colorStep, part->colorStep, 1.0f);
        if (desc->gathers == 1) {
            /* Lets it begin where its flight would end, and turns it round. */
            VuVec dir;
            VuVec add;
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
        work->spin += desc->spin + desc->spinRange * RAND();
        WRAP_ANGLE_AT(work->spin);
        Vec4_Add(work->angle, work->angle, work->angleStep);
        WRAP_ANGLE_AT(work->angle[0]);
        WRAP_ANGLE_AT(work->angle[1]);
        WRAP_ANGLE_AT(work->angle[2]);
        work->num++;
    }
    return 1;
}

void Swarm_Start(SwarmWork *work, SwarmParam *param) {
    SwarmDesc *desc = param->desc;

    work->flags |= SWARM_READY;
    if (param->time <= 0.0f) {
        work->flags |= SWARM_ENDLESS;
    } else {
        work->time = param->time * 30.0f;
    }
    Swarm_SetEnd(work, param);
    Vec4_Copy(work->target, param->pos);
    Mtx_StoreIdentity(work->mtx);
    work->pitch = asinf(-param->dir[1]);
    work->yaw = atan2f(param->dir[0], param->dir[2]);
    Mtx_RotateX(work->turn, work->mtx, work->pitch);
    Mtx_RotateY(work->turn, work->turn, work->yaw);
    work->spin = desc->spin + desc->spinRange * RAND();
    WRAP_ANGLE_AT(work->spin);
    work->angle[0] = desc->pitch + desc->pitchRange * RAND();
    WRAP_ANGLE_AT(work->angle[0]);
    work->angleStep[0] = desc->pitchStep + desc->pitchStepRange * RAND();
    work->angle[1] = desc->yaw + desc->yawRange * RAND();
    WRAP_ANGLE_AT(work->angle[1]);
    work->angleStep[1] = desc->yawStep + desc->yawStepRange * RAND();
    work->angle[2] = desc->turn + desc->turnRange * RAND();
    WRAP_ANGLE_AT(work->angle[2]);
    work->angleStep[2] = desc->turnStep + desc->turnStepRange * RAND();
    work->frameNum = desc->cols * desc->rows;
    if (work->frameNum >= 2) {
        work->flags |= SWARM_FRAMES;
        work->colSize = 1.0f / desc->cols;
        work->rowSize = 1.0f / desc->rows;
    } else {
        work->rowSize = work->colSize = 1.0f;
    }
    Swarm_UseTex(work, param->tex, param->texIdx, param->texIdx);
}

void Swarm_UpdateParts(SwarmWork *work, SwarmParam *param) {
    VuVec unused;
    SwarmDesc *desc = param->desc;
    SwarmPart **link;
    SwarmPart *part;
    f32 left;
    f32 scale;
    f32 value;

    Vec3_Set(unused, 0.0f, -0.5f, 0.5f);
    link = &work->first;
    while (*link != NULL) {
        part = *link;
        if (part->age < part->life) {
            Vec3_ScaleAdd(part->move, part->dir, part->speed, part->move);
            if (!(part->flags & PART_STAYS)) {
                Vec3_Add(part->rel, part->move, part->from);
                Vec3_Add(part->pos, part->rel, param->pos);
            } else {
                Vec3_Add(part->pos, part->move, part->from);
                Vec3_Add(part->pos, part->pos, part->rel);
            }
            Vec3_Add(part->dir, part->dir, part->bend);
            Vec3_Normalize(part->dir, part->dir);
            if ((work->flags & SWARM_LEAVES) && !(part->flags & PART_STAYS)) {
                Vec4_Copy(part->rel, param->pos);
                part->flags |= PART_STAYS;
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
                STEP_TO(part->speedStep, work->speed.last + work->speed.lastRange * RAND(), part->speed, left);
                STEP_TO(part->widthStep, work->width.last + work->width.lastRange * RAND(), part->width, left);
                STEP_TO(part->lengthStep, work->length.last + work->length.lastRange * RAND(), part->length, left);
                part->rollStep = desc->rollLast + desc->rollLastRange * RAND();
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
            scale = desc->pulse + part->pulseGain * (part->pulse / part->pulseMax);
            part->curWidth = part->width * scale;
            part->curLength = part->length * scale;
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
            if (work->flags & SWARM_FRAMES) {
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
            SwarmPart_Remove(work, part);
            part->flags = 0;
            work->num--;
            link = &part->next;
        }
    }
}

void Swarm_Emit(SwarmWork *work, SwarmParam *param) {
    SwarmDesc *desc = param->desc;
    s32 num = 0;
    s32 isOk;
    s32 left;

    while (work->wait <= 0.0f) {
        isOk = 0;
        left = SWARM_PART_MAX - gSwarm->num;
        if (left > 0) {
            num = work->addNum;
            if (work->addNumRange > 0.0f) {
                num += work->addNumRange * RAND();
            }
            if (num > left) {
                num = left;
            }
            isOk = 1;
        }
        if (isOk) {
            Swarm_AddParts(work, param, num);
        }
        work->wait += desc->wait;
        if (!isOk) {
            break;
        }
    }
}

void Swarm_Step(SwarmWork *work, SwarmParam *param) {
    if ((work->flags & SWARM_STOPS) && work->rest <= 0.0f) {
        if (work->num <= 0) {
            work->flags |= SWARM_OVER;
        }
    } else if (work->delay <= 0.0f) {
        Swarm_UpdateSet(work, param);
        if (!(work->wait <= 0.0f)) {
            work->wait -= 1.0f;
        } else {
            Swarm_Emit(work, param);
        }
    } else {
        work->delay -= 1.0f;
    }
    if ((work->flags & SWARM_STOPS) && work->rest > 0.0f) {
        work->rest -= 1.0f;
    }
    Swarm_UpdateParts(work, param);
    if (!(work->flags & SWARM_ENDLESS) && work->delay <= 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->flags |= SWARM_STOPS;
        }
    }
}

void Swarm_DrawStrips(SwarmWork *work, SwarmParam *param, SwarmDesc *desc) {
    s32 isOff;
    VuVec quad[4];
    VuVec eye;
    VuVec side;
    SwarmVec st[4];
    SwarmVec stq[4];
    VuVec half;
    VuVec along;
    SwarmPos pos[4];
    s32 color[4];
    SwarmPart **link;
    SwarmPart *part;
    SwarmPacket *packet;
    f32 inv;
    s32 z;
    s32 i;

    Vec4_Copy(eye, gCamera->pos);
    for (i = 0; i < 4; i++) {
        st[i].z = 1.0f;
        st[i].w = 0.0f;
        Vec4_Set(quad[i], 0.0f, 0.0f, 0.0f, 1.0f);
    }
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Vec3_Sub(side, part->pos, eye);
        Vec3_Cross(side, part->dir, side);
        Vec3_Normalize(side, side);
        Vec3_Scale(half, side, part->curWidth);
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
        packet = (SwarmPacket *)gPacketCur;
        gPacketCur += sizeof(SwarmPacket);
        if (packet == NULL) {
            break;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = 0xE400000000008001;
        packet->gifRegs = 0x42142142142160;
        for (i = 0; i < 4; i++) {
            inv = 1.0f / pos[i].w;
            st[i].x = i % 2 * work->colSize + part->uv[0];
            st[i].y = i / 2 * work->rowSize + part->uv[2];
            Vec3_Scale(&stq[i].x, &st[i].x, inv);
        }
        Vec4_ToInt(color, part->color);
        z = (pos[0].z + pos[2].z + (pos[3].z + pos[1].z)) >> 10;
        if (work->flags & SWARM_ONE_VIEW) {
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

void Swarm_DrawClipped(SwarmWork *work, SwarmParam *param, SwarmDesc *desc) {
    VuVec quad[4];
    VuVec eye;
    VuVec side;
    SwarmVec st[4];
    VuVec half;
    VuVec along;
    IVec4 screen[POLY_MAX];
    VuVec stq[POLY_MAX];
    VuVec color[4];
    ClipVtx vtx[POLY_MAX];
    VuVec *plane = ViewClip_GetPlanes();
    SwarmPart **link;
    SwarmPart *part;
    s32 num;
    s32 i;

    Vec4_Copy(eye, gCamera->pos);
    for (i = 0; i < 4; i++) {
        st[i].z = 1.0f;
        st[i].w = 1.0f;
        Vec4_Set(quad[i], 0.0f, 0.0f, 0.0f, 1.0f);
    }
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Vec3_Sub(side, part->pos, eye);
        Vec3_Cross(side, part->dir, side);
        Vec3_Normalize(side, side);
        Vec3_Scale(half, side, part->curWidth);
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
        for (i = 0; i < 4; i++) {
            st[i].x = i % 2 * work->colSize + part->uv[0];
            st[i].y = i / 2 * work->rowSize + part->uv[2];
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
                                 stq[0], stq[i - 1], stq[i], 0, 0, part->layer, screen[0][2] >> 8, work->tex0);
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
                                 stq[0], stq[i - 1], stq[i], 0, 0, part->layer, screen[0][2] >> 8, work->tex0);
            }
        }
    }
}

s32 Swarm_IsOff(s32 x, s32 y, s32 z) {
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

static __inline__ void Swarm_AddSprite(s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, s32 z,
                                       f32 *color, f32 s0, f32 t0, f32 s1, f32 t1, u64 tex0, s32 order,
                                       SwarmPart *part) {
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
void Swarm_DrawSprite(SwarmWork *work, SwarmPart *part, f32 width, f32 height, EmitVec color, u64 tex0) {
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
    if (Swarm_IsOff(x - ax, y - ay, z)) {
        return;
    }
    bx = cornerB[0];
    by = cornerB[1];
    if (Swarm_IsOff(x + bx, y + by, z)) {
        return;
    }
    if (Swarm_IsOff(x - bx, y - by, z)) {
        return;
    }
    if (Swarm_IsOff(x + ax, y + ay, z)) {
        return;
    }
    if (work->flags & SWARM_ONE_VIEW) {
        z = SPRITE_Z_FRONT;
        at[2] = z;
    }
    Swarm_AddSprite((x - ax) + (moveX << 4), (y - ay) + (moveY << 4), (x + bx) + (moveX << 4),
                    (y + by) + (moveY << 4), (x - bx) + (moveX << 4), (y - by) + (moveY << 4),
                    (x + ax) + (moveX << 4), (y + ay) + (moveY << 4), z, &color.x, part->uv[0],
                    part->uv[2], part->uv[1], part->uv[3], tex0, order, part);
}

void Swarm_DrawSquares(SwarmWork *work, SwarmParam *param) {
    SwarmPart *part;
    SwarmPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Swarm_DrawSprite(work, part, part->curLength, part->curLength, *(EmitVec *)part->color, work->tex0);
    }
}

void Swarm_DrawSprites(SwarmWork *work, SwarmParam *param) {
    SwarmPart *part;
    SwarmPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Swarm_DrawSprite(work, part, part->curWidth, part->curLength, *(EmitVec *)part->color, work->tex0);
    }
}

void Swarm_SendTex(SwarmWork *work, SwarmParam *param) {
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

void Swarm_Init(EftTask *task, void *param) {
    SwarmWork *work = task->work;

    memset(work, 0, sizeof(SwarmWork));
    work->param = *(SwarmParam *)param;
    Swarm_Start(work, param);
}

void Swarm_Term(EftTask *task) {
    SwarmWork *work = task->work;

    work->flags = 0;
    SwarmPart_RemoveAll(work);
}

void Swarm_Update(EftTask *task) {
    SwarmWork *work = task->work;
    SwarmParam *param = &work->param;

    if (!BtlScene_IsEffectStopped(param->side, work->kind)) {
        Swarm_Step(work, param);
    }
    if (work->flags & SWARM_OVER) {
        EftTask_End(task);
    } else {
        Swarm_SendTex(work, param);
    }
}

void Swarm_PostUpdate(EftTask *task) {
}

void Swarm_Reset(EftTask *task) {
    EftTask_End(task);
}

void Swarm_Draw(EftTask *task) {
    SwarmWork *work = task->work;
    SwarmParam *param = &work->param;
    SwarmDesc *desc = param->desc;

    if (BtlScene_IsEffectHidden(param->side, work->kind)) {
        return;
    }
    if ((work->flags & SWARM_ONE_VIEW) && !BtlScene_IsCharInView(param->side)) {
        return;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(gCamera->toScreen);
    switch (desc->shape) {
    case 1:
        Swarm_DrawSquares(work, param);
        break;
    case 2:
        Swarm_DrawSprites(work, param);
        break;
    case 0:
        if (work->flags & SWARM_CLIPS) {
            Swarm_DrawClipped(work, param, desc);
        } else {
            Swarm_DrawStrips(work, param, desc);
        }
        break;
    }
    Vu0Cur_Pop();
}

void SwarmMain_Init(EftTask *task, void *param) {
    gSwarm = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SwarmMain));
    memset(gSwarm, 0, sizeof(SwarmMain));
    gSwarm->part = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SwarmPart) * SWARM_PART_MAX);
    memset(gSwarm->part, 0, sizeof(SwarmPart) * SWARM_PART_MAX);
    gSwarmGroup = EftTask_MakeGroup(task, SWARM_MAX, sizeof(SwarmWork));
}

void SwarmMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSwarm->part);
    EftHeap_Free(EftHeap_GetCur(), gSwarm);
    gSwarm = NULL;
}

void SwarmMain_Update(EftTask *task) {
}

void SwarmMain_Reset(EftTask *task) {
}

EftTask *Swarm_Create(SwarmParam *param) {
    SwarmParam copy = *param;

    return EftTask_Add(gSwarmGroup, &gSwarmClass, &copy);
}

s32 Swarm_Stop(EftTask *task) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    work->flags |= SWARM_STOPS;
    return 1;
}

s32 Swarm_End(EftTask *task) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    work->flags |= SWARM_OVER;
    return 1;
}

/* 0: it has ended. */
s32 Swarm_IsReady(EftTask *task) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    return 1;
}

s32 Swarm_SetPos(EftTask *task, f32 *pos) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

/* Without leaving the parts behind. */
s32 Swarm_MoveTo(EftTask *task, f32 *pos) {
    SwarmWork *work;
    SwarmPart *part;
    SwarmPart **link;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        Vec3_Add(part->pos, part->rel, work->param.pos);
    }
    return 1;
}

/* The parts begin along the line to this place. */
s32 Swarm_SetTarget(EftTask *task, f32 *pos) {
    SwarmWork *work;
    f32 pitch;
    f32 yaw;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    Vec3_Copy(work->target, pos);
    Vec3_Sub(work->targetDir, work->target, work->param.pos);
    Vec3_Normalize(work->targetDir, work->targetDir);
    pitch = asinf(-work->targetDir[1]);
    yaw = atan2f(work->targetDir[0], work->targetDir[2]);
    Mtx_RotateX(work->targetTurn, work->mtx, pitch);
    Mtx_RotateY(work->targetTurn, work->targetTurn, yaw);
    return 1;
}

s32 Swarm_SetDir(EftTask *task, f32 *dir) {
    SwarmWork *work;
    SwarmParam *param;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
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

s32 Swarm_SetScale(EftTask *task, f32 size) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    work->param.size = size;
    return 1;
}

s32 Swarm_SetDelay(EftTask *task, f32 delay) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    work->delay = delay;
    return 1;
}

/* How long it goes on after it was stopped. */
s32 Swarm_SetRest(EftTask *task, f32 rest) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    work->rest = rest;
    return 1;
}

s32 Swarm_SetTex(EftTask *task, SwarmTex *tex, s32 image, s32 clut) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    Swarm_UseTex(work, tex, image, clut);
    return 1;
}

/* Only on the half of the screen of its fighter, in front. */
s32 Swarm_SetOneView(EftTask *task) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    work->flags |= SWARM_ONE_VIEW;
    return 1;
}

s32 Swarm_SetLeaves(EftTask *task, u8 isOn) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    if (isOn) {
        work->flags |= SWARM_LEAVES;
    } else {
        work->flags &= ~SWARM_LEAVES;
    }
    return 1;
}

s32 Swarm_SetUnk100(EftTask *task, u8 isOn) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    if (isOn) {
        work->flags |= SWARM_UNK100;
    } else {
        work->flags &= ~SWARM_UNK100;
    }
    return 1;
}

s32 Swarm_SetKind(EftTask *task, s32 kind) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}

s32 Swarm_SetClips(EftTask *task, u8 isOn) {
    SwarmWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Swarm_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & SWARM_READY)) {
        return 0;
    }
    if (isOn) {
        work->flags |= SWARM_CLIPS;
    } else {
        work->flags &= ~SWARM_CLIPS;
    }
    return 1;
}
