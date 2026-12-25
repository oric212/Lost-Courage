#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Flashes, streaks of light that shoot out of a place, spread
 * around a direction. A flash has two kinds of parts, each with its own numbers and picture. Close to swarm.c.
 */

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} FxVec;

void func_001F3FD8(EmitTexSet *tex, void *file);

#define FLASH_PART_MAX 300
#define FLASH_LINE_NUM 2
#define FLASH_MAX 20
#define COMMON_FILE_TEX 0x20
#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define FLASH_POS_MAX 0xFFF0

/* FlashPart.flags */
#define PART_ON 0x1
#define PART_FULL 0x2 /* the colour is there */
#define PART_FADES 0x4
#define PART_MIRROR 0x8
#define PART_LATE 0x10 /* goes to its last sizes */

/* FlashWork.flags */
#define FLASH_READY 0x1
#define FLASH_STOPS 0x2
#define FLASH_OVER 0x4
#define FLASH_ENDLESS 0x8

/* The same as in swarm.c. */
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

typedef struct FlashPart {
    s32 flags;
    s32 line;
    s32 layer; /* 0x8 */
    f32 age;
    f32 life; /* 0x10 */
    f32 lateFrom; /* when it begins to go to its last sizes */
    f32 fadeFrom;
    f32 length;
    f32 width; /* 0x20 */
    f32 lengthStep;
    f32 widthStep;
    s32 unk2C;
    s32 unk30;
    f32 speed;
    f32 speedStep;
    VuVec move; /* 0x40: how far it flew */
    VuVec pos;
    VuVec dir; /* 0x60 */
    VuVec side;
    VuVec color; /* 0x80 */
    VuVec colorStep;
    VuVec bend; /* 0xA0 */
    FxVec quad[4];
    VuMtx mtx; /* 0xF0 */
    struct FlashPart *next; /* 0x130 */
    struct FlashPart *prev;
} FlashPart; /* 0x140 */

typedef struct {
    f32 from;
    f32 fromRange;
    f32 to;
    f32 toRange;
    f32 last;
    f32 lastRange;
} FlashRange; /* 0x18 */

typedef struct {
    u8 colorKind;
    u8 unk1[3];
    u8 num; /* 0x4: parts at once */
    u8 numMore; /* instead, if there */
    f32 wait; /* 0x8 */
    f32 roll;
    f32 rollRange; /* 0x10 */
    f32 life; /* in seconds */
    f32 lifeRange;
    f32 late;
    f32 lift; /* 0x20 */
    f32 gap;
    f32 gapRange;
    FlashRange speed; /* 0x2C */
    FlashRange width; /* 0x44 */
    FlashRange length; /* 0x5C */
    f32 fadeIn; /* 0x74: in pictures */
    f32 fadeOut;
    f32 spread;
    f32 spreadRange; /* 0x80 */
    f32 bend;
} FlashLine; /* 0x88 */

typedef struct {
    s32 unk0;
    FlashLine line[FLASH_LINE_NUM];
} FlashDesc; /* 0x114 */

typedef struct {
    FxVec from;
    FxVec fromRange;
    FxVec to; /* 0x20 */
    FxVec toRange;
} FlashColor; /* 0x40 */

typedef struct {
    s32 side;
    s32 texIdx;
    f32 time; /* 0x8: in seconds, 0: no end */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 image; /* 0x30: the first of two in `tex` */
    EmitTexSet *tex; /* NULL: the pictures of the set */
    FlashDesc *desc;
    FlashColor *color; /* for each kind of parts */
} FlashParam; /* 0x40 */

typedef struct {
    FlashPart *first;
    FlashPart *last;
    FlashParam param; /* 0x10 */
    s32 flags; /* 0x50 */
    u8 kind;
    s32 num;
    f32 wait[FLASH_LINE_NUM]; /* 0x5C */
    f32 delay;
    f32 rest;
    f32 time;
    f32 roll[FLASH_LINE_NUM]; /* 0x70 */
    VuMtx mtx; /* 0x80 */
    VuMtx turn; /* 0xC0 */
    VuVec unk100;
} FlashWork; /* 0x110 */

typedef struct {
    TexEntry unk0;
    TexEntry image; /* 0x10 */
    void *file; /* 0x20 */
    EmitTexSet tex; /* 0x28 */
} FlashTex; /* 0x130 */

/* The corners of a part. */
typedef struct {
    VuVec pos[FLASH_LINE_NUM][4];
    VuVec st[4]; /* 0x80 */
    VuVec stMirror[4];
} FlashShape; /* 0x100 */

typedef struct {
    FlashPart *part;
    s32 cur;
    s32 num;
    FlashTex tex[2]; /* 0x10 */
    FlashShape *shape; /* 0x270 */
} FlashSet; /* 0x278 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} FlashPacket; /* 0x90 */

typedef struct {
    s32 at[3];
    s32 w;
} FlashPos;

FlashPart *FlashPart_Add(FlashWork *work);
void FlashPart_RemoveAll(FlashWork *work);
s32 Flash_AddPart(FlashLine *line, FlashColor *color, FlashWork *work, FlashParam *param, s32 idx, f32 roll);
void Flash_Start(FlashWork *work, FlashParam *param, FlashDesc *desc);
void Flash_UpdateParts(FlashDesc *desc, FlashWork *work, FlashParam *param);
void Flash_Emit(FlashWork *work, FlashParam *param, FlashLine *line, s32 idx);
void Flash_Step(FlashDesc *desc, FlashWork *work, FlashParam *param);
void Flash_MakeMtx(VuMtx out, f32 *dir, f32 *side, f32 *pos);
void Flash_DrawParts(FlashWork *work, FlashParam *param);
void Flash_DrawAll(FlashWork *work, FlashParam *param);
void Flash_SendTex(FlashWork *work, FlashParam *param);

void FlashSet_Init(EftTask *task, void *param);
void FlashSet_Term(EftTask *task);
void FlashSet_Update(EftTask *task);
void FlashSet_Reset(EftTask *task);
void FlashFx_Init(EftTask *task, void *param);
void FlashFx_Term(EftTask *task);
void FlashFx_Update(EftTask *task);
void FlashFx_PostUpdate(EftTask *task);
void FlashFx_Reset(EftTask *task);
void FlashFx_Draw(EftTask *task);

EftClass gFlashSetClass = { FlashSet_Update, FlashSet_Init, FlashSet_Term, NULL, FlashSet_Reset };
EftClass gFlashClass = {
    FlashFx_Update, FlashFx_Init, FlashFx_Term, FlashFx_PostUpdate, FlashFx_Reset, FlashFx_Draw,
};
FlashShape gFlashShape = {
    {
        { { -0.5f, 0.0f, 0.0f, 1.0f }, { 0.5f, 0.0f, 0.0f, 1.0f }, { -0.35f, 0.0f, 1.0f, 1.0f }, { 0.35f, 0.0f, 1.0f, 1.0f } },
        { { -0.5f, 0.0f, 0.0f, 1.0f }, { 0.5f, 0.0f, 0.0f, 1.0f }, { -0.43f, 0.0f, 1.0f, 1.0f }, { 0.43f, 0.0f, 1.0f, 1.0f } },
    },
    { { 0.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 1.0f, 0.0f } },
    { { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f } },
};

FlashSet *gFlash = NULL;
EftGroup *gFlashGroup = NULL;

FlashPart *FlashPart_Add(FlashWork *work) {
    FlashPart *part = NULL;
    s32 idx = gFlash->cur;
    s32 i;

    for (i = 0; i < FLASH_PART_MAX; i++) {
        if (gFlash->part[idx].flags == 0) {
            part = &gFlash->part[idx];
            part->next = NULL;
            part->prev = NULL;
            gFlash->cur = idx + 1;
            if (gFlash->cur >= FLASH_PART_MAX) {
                gFlash->cur = 0;
            }
            break;
        }
        idx++;
        if (idx >= FLASH_PART_MAX) {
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

void FlashPart_RemoveAll(FlashWork *work) {
    FlashPart *part;
    FlashPart **link;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        part->flags = 0;
    }
    work->first = NULL;
    work->last = NULL;
}

/* Not matching yet: the saved registers of `line`, `part` and the direction are exchanged. */
#ifdef NON_MATCHING
s32 Flash_AddPart(FlashLine *line, FlashColor *color, FlashWork *work, FlashParam *param, s32 idx, f32 roll) {
    VuVec axis;
    FlashPart *part;
    f32 value;

    part = FlashPart_Add(work);
    if (part == NULL) {
        return 0;
    }
    Vec4_Set(axis, 1.0f, 0.0f, 0.0f, 1.0f);
    part->flags |= PART_ON;
    if (!(rand() & 1)) {
        part->flags |= PART_MIRROR;
    }
    part->life = (line->life + line->lifeRange * RAND()) * 30.0f;
    part->age = 0.0f;
    part->lateFrom = part->life * line->late;
    part->fadeFrom = part->life - line->fadeOut;
    part->layer = 1;
    part->line = idx;
    Vec4_Set(part->move, 0.0f, 0.0f, 0.0f, 1.0f);
    value = (line->spread - line->spreadRange) * 0.5f * RAND();
    value += line->spreadRange * 0.5f;
    Vec4_Set(part->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    Mtx_RotateX(part->mtx, work->mtx, value);
    Mtx_RotateZ(part->mtx, part->mtx, roll);
    Mtx_MulVec4(part->dir, part->mtx, part->dir);
    Mtx_MulVec4(part->dir, work->turn, part->dir);
    value = line->gap + line->gapRange * RAND();
    Vec3_Scale(part->move, part->dir, value * param->size);
    part->move[3] = 1.0f;
    if (line->lift > 0.0f) {
        VuVec out;

        Vec4_Set(out, 0.0f, line->lift, 0.0f, 1.0f);
        line->lift *= param->size; /* grows with every part */
        Mtx_MulVec4(out, part->mtx, out);
        Mtx_MulVec4(out, work->turn, out);
        Vec3_Add(part->move, part->move, out);
        part->move[3] = 1.0f;
    }
    Vec3_Sub(part->bend, param->dir, part->dir);
    part->bend[3] = 1.0f;
    Vec3_Normalize(part->bend, part->bend);
    Vec3_Scale(part->bend, part->bend, line->bend);
    Mtx_MulVec4(part->side, part->mtx, axis);
    Mtx_MulVec4(part->side, work->turn, part->side);
    part->color[0] = color->fromRange.x * RAND();
    part->color[1] = color->fromRange.y * RAND();
    part->color[2] = color->fromRange.z * RAND();
    Vec3_Add(part->color, part->color, &color->from.x);
    part->color[3] = 0.0f;
    part->colorStep[0] = 0.0f;
    part->colorStep[1] = 0.0f;
    part->colorStep[2] = 0.0f;
    value = color->from.w + color->fromRange.w * RAND();
    part->colorStep[3] = value / line->fadeIn;
    if (line->colorKind == 0 || (line->colorKind == 1 && !(rand() & 1))) {
        part->colorStep[0] = color->toRange.x * RAND();
        part->colorStep[1] = color->toRange.y * RAND();
        part->colorStep[2] = color->toRange.z * RAND();
        Vec3_Add(part->colorStep, part->colorStep, &color->to.x);
        Vec3_Sub(part->colorStep, part->colorStep, &color->from.x);
        Vec3_Scale(part->colorStep, part->colorStep, 1.0f / part->life);
    }
    part->speed = line->speed.from + line->speed.fromRange * RAND();
    value = line->length.from + line->length.fromRange * RAND();
    part->length = param->size * value;
    value = line->width.from + line->width.fromRange * RAND();
    part->width = param->size * value;
    part->speed *= param->size;
    part->width *= param->size;
    part->length *= param->size;
    STEP_TO(part->speedStep, line->speed.to + line->speed.toRange * RAND(), part->speed, part->lateFrom);
    STEP_TO(part->lengthStep, line->length.to + line->length.toRange * RAND(), part->length, part->lateFrom);
    STEP_TO(part->widthStep, line->width.to + line->width.toRange * RAND(), part->width, part->lateFrom);
    Vec4_Scale(part->colorStep, part->colorStep, 1.0f);
    return 1;
}
#else
__asm__(".section .lit4\n"
        ".globl D_003851A8\nD_003851A8: .word 0x4EFFFFFF\n"
        ".globl D_003851AC\nD_003851AC: .word 0x4EFFFFFF\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/flash", Flash_AddPart);
#endif

void Flash_Start(FlashWork *work, FlashParam *param, FlashDesc *desc) {
    f32 yaw = 0.0f;
    f32 pitch;

    work->flags |= FLASH_READY;
    if (param->time <= 0.0f) {
        work->flags |= FLASH_ENDLESS;
    } else {
        work->time = param->time * 30.0f;
    }
    Vec3_Normalize(param->dir, param->dir);
    Mtx_StoreIdentity(work->mtx);
    pitch = func_0030D610(-param->dir[1]);
    yaw = atan2f(param->dir[0], param->dir[2]);
    Mtx_RotateX(work->turn, work->mtx, pitch);
    Mtx_RotateY(work->turn, work->turn, yaw);
    work->roll[0] = 0.0f;
    work->roll[1] = 0.0f;
}

void Flash_UpdateParts(FlashDesc *desc, FlashWork *work, FlashParam *param) {
    VuVec *shape[FLASH_LINE_NUM];
    FlashPart **link;
    FlashPart *part;
    FlashLine *line;
    f32 left;
    f32 value;
    s32 i;

    shape[0] = gFlash->shape->pos[0];
    shape[1] = gFlash->shape->pos[1];
    for (link = &work->first; *link != NULL;) {
        part = *link;
        if (part->age < part->life) {
            line = &desc->line[part->line];
            for (i = 0; i < 4; i++) {
                part->quad[i].x = shape[part->line][i][0] * part->width;
                part->quad[i].y = 0.0f;
                part->quad[i].z = shape[part->line][i][2] * part->length;
                part->quad[i].w = 1.0f;
            }
            Vec3_ScaleAdd(part->move, part->dir, part->speed, part->move);
            Vec3_Add(part->pos, part->move, param->pos);
            part->pos[3] = 1.0f;
            Vec3_Add(part->dir, part->dir, part->bend);
            Vec3_Normalize(part->dir, part->dir);
            if (!(part->flags & PART_FULL) && part->age >= line->fadeIn) {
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
                STEP_TO(part->speedStep, line->speed.last + line->speed.lastRange * RAND(), part->speed, left);
                STEP_TO(part->lengthStep, line->length.last + line->length.lastRange * RAND(), part->length, left);
                STEP_TO(part->widthStep, line->width.last + line->width.lastRange * RAND(), part->width, left);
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
            part->age += 1.0f;
            link = &part->next;
        } else {
            link = &part->next;
            part->flags = 0;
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
            work->num--;
        }
    }
}

/* Not matching yet: the original stores the wrapped angle in both arms, here they share the store. */
#ifdef NON_MATCHING
void Flash_Emit(FlashWork *work, FlashParam *param, FlashLine *line, s32 idx) {
    FlashColor *color = &param->color[idx];
    f32 num = line->num;
    s32 isOk;
    f32 *wait;
    f32 *roll;

    if (line->numMore != 0) {
        num = line->numMore;
    }
    wait = &work->wait[idx];
    roll = &work->roll[idx];
    do {
        if (!(*wait <= 0.0f)) {
            break;
        }
        isOk = 0;
        while (num > 0.0f) {
            if (Flash_AddPart(line, color, work, param, idx, *roll)) {
                work->num++;
                *roll += line->roll + line->rollRange * RAND();
                WRAP_ANGLE_AT(*roll);
                isOk = 1;
                num -= 1.0f;
            } else {
                isOk = 0;
                break;
            }
        }
        *wait += line->wait;
    } while (isOk);
}
#else
__asm__(".section .lit4\n"
        ".globl D_003851B4\nD_003851B4: .word 0x4EFFFFFF\n"
        ".globl D_003851B8\nD_003851B8: .word 0x40490FDA\n"
        ".globl D_003851BC\nD_003851BC: .word 0x40C90FDA\n"
        ".globl D_003851C0\nD_003851C0: .word 0xC0490FDA\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/flash", Flash_Emit);
#endif

void Flash_Step(FlashDesc *desc, FlashWork *work, FlashParam *param) {
    s32 i;

    if ((work->flags & FLASH_STOPS) && work->rest <= 0.0f) {
        if (work->num <= 0) {
            work->flags |= FLASH_OVER;
        }
    } else if (work->delay <= 0.0f) {
        for (i = 0; i < FLASH_LINE_NUM; i++) {
            if (work->wait[i] <= 0.0f) {
                Flash_Emit(work, param, &desc->line[i], i);
            } else {
                work->wait[i] -= 1.0f;
            }
        }
    } else {
        work->delay -= 1.0f;
    }
    if ((work->flags & FLASH_STOPS) && work->rest > 0.0f) {
        work->rest -= 1.0f;
    }
    Flash_UpdateParts(desc, work, param);
    if (!(work->flags & FLASH_ENDLESS) && work->delay <= 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->flags |= FLASH_STOPS;
        }
    }
}

/* Lies along `dir`, but leans towards the camera, so that a flat part never stands on its edge. */
void Flash_MakeMtx(VuMtx out, f32 *dir, f32 *side, f32 *pos) {
    VuVec axisX;
    VuVec axisY;
    VuVec axisZ;
    VuVec eye;
    VuVec to;
    f32 dot;
    f32 dotSide;
    f32 rate = 0.0f;

    eye[0] = (*(VuMtx *)D_00387A34)[0][2];
    eye[1] = (*(VuMtx *)D_00387A34)[1][2];
    eye[2] = (*(VuMtx *)D_00387A34)[2][2];
    eye[3] = 1.0f;
    dot = Vec3_Dot(eye, dir);
    if (dot < 0.0f) {
        rate = -dot * 0.4f;
        Vec3_Scale(to, eye, -1.0f);
    } else {
        rate = dot * 0.4f;
        Vec3_Copy(to, eye);
    }
    to[3] = 1.0f;
    Vec3_Sub(to, dir, to);
    Vec3_Normalize(to, to);
    Vec3_Scale(to, to, rate);
    Vec3_Add(axisZ, dir, to);
    axisZ[3] = 1.0f;
    Vec3_Normalize(axisZ, axisZ);
    dotSide = Vec3_Dot(eye, side);
    if (dot < 0.0f) {
        rate = -dotSide * 0.6f;
        Vec3_Scale(to, eye, -1.0f);
    } else {
        rate = dotSide * 0.6f;
        Vec3_Copy(to, eye);
    }
    to[3] = 1.0f;
    Vec3_Sub(to, side, to);
    Vec3_Normalize(to, to);
    Vec3_Scale(to, to, rate);
    Vec3_Add(axisX, side, to);
    axisX[3] = 1.0f;
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisY, axisZ, axisX);
    Vec3_Normalize(axisY, axisY);
    Mtx_StoreIdentity(out);
    out[0][0] = axisX[0];
    out[1][0] = axisY[0];
    out[2][0] = axisZ[0];
    out[0][1] = axisX[1];
    out[1][1] = axisY[1];
    out[2][1] = axisZ[1];
    out[0][2] = axisX[2];
    out[1][2] = axisY[2];
    out[2][2] = axisZ[2];
    out[3][0] = pos[0];
    out[3][1] = pos[1];
    out[3][2] = pos[2];
}

void Flash_DrawParts(FlashWork *work, FlashParam *param) {
    VuMtx mtx;
    VuVec pos;
    VuVec stq[4];
    FlashPos screen[4];
    IVec4 color;
    u64 tex0[FLASH_LINE_NUM];
    FlashPart **link;
    FlashPart *part;
    FlashPacket *packet;
    f32 inv;
    s32 isOff;
    s32 z;
    s32 i;

    if (param->tex == NULL) {
        tex0[0] = gFlash->tex[0].tex.entry[param->texIdx].tex0;
        tex0[1] = gFlash->tex[1].tex.entry[0].tex0;
    } else {
        tex0[0] = param->tex->entry[param->image].tex0;
        tex0[1] = param->tex->entry[param->image + 1].tex0;
    }
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->flags == 0) {
            continue;
        }
        Flash_MakeMtx(mtx, part->dir, part->side, part->pos);
        isOff = 0;
        for (i = 0; i < 4; i++) {
            Mtx_MulVec4(pos, mtx, &part->quad[i].x);
            Vu0Cur_ProjectPoint(screen[i].at, pos, 1);
            if ((u32)screen[i].at[0] > FLASH_POS_MAX) {
                isOff = 1;
                break;
            }
            if ((u32)screen[i].at[1] > FLASH_POS_MAX) {
                isOff = 1;
                break;
            }
            if (screen[i].at[2] < 0) {
                isOff = 1;
                break;
            }
            inv = 1.0f / screen[i].w;
            if (part->flags & PART_MIRROR) {
                Vec3_Scale(stq[i], gFlash->shape->stMirror[i], inv);
            } else {
                Vec3_Scale(stq[i], gFlash->shape->st[i], inv);
            }
        }
        if (isOff) {
            continue;
        }
        packet = (FlashPacket *)gPacketCur;
        gPacketCur += sizeof(FlashPacket);
        if (packet == NULL) {
            break;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = 0xE400000000008001;
        packet->gifRegs = 0x42142142142160;
        Vec4_ToInt(color, part->color);
        packet->vtx[0].r = color[0];
        packet->vtx[0].g = color[1];
        packet->vtx[0].b = color[2];
        packet->vtx[0].a = color[3];
        packet->vtx[0].q = stq[0][2];
        packet->vtx[1].r = color[0];
        packet->vtx[1].g = color[1];
        packet->vtx[1].b = color[2];
        packet->vtx[1].a = color[3];
        packet->vtx[1].q = stq[1][2];
        packet->vtx[2].r = color[0];
        packet->vtx[2].g = color[1];
        packet->vtx[2].b = color[2];
        packet->vtx[2].a = color[3];
        packet->vtx[2].q = stq[2][2];
        packet->vtx[3].r = color[0];
        packet->vtx[3].g = color[1];
        packet->vtx[3].b = color[2];
        packet->vtx[3].a = color[3];
        packet->vtx[3].q = stq[3][2];
        packet->vtx[0].s = stq[0][0];
        packet->vtx[0].t = stq[0][1];
        packet->vtx[1].s = stq[1][0];
        packet->vtx[1].t = stq[1][1];
        packet->vtx[2].s = stq[2][0];
        packet->vtx[2].t = stq[2][1];
        packet->vtx[3].s = stq[3][0];
        packet->vtx[3].t = stq[3][1];
        packet->vtx[0].x = screen[0].at[0];
        packet->vtx[0].y = screen[0].at[1];
        packet->vtx[0].z = screen[0].at[2];
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = screen[1].at[0];
        packet->vtx[1].y = screen[1].at[1];
        packet->vtx[1].z = screen[1].at[2];
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = screen[2].at[0];
        packet->vtx[2].y = screen[2].at[1];
        packet->vtx[2].z = screen[2].at[2];
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = screen[3].at[0];
        packet->vtx[3].y = screen[3].at[1];
        packet->vtx[3].z = screen[3].at[2];
        packet->vtx[3].f = 0xFF;
        packet->tex0 = tex0[part->line];
        z = (screen[0].at[2] + screen[2].at[2] + (screen[3].at[2] + screen[1].at[2])) >> 10;
        Packet_Add(packet, z, part->layer);
    }
}

void Flash_DrawAll(FlashWork *work, FlashParam *param) {
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(D_00387A34->toScreen);
    Flash_DrawParts(work, param);
    Vu0Cur_Pop();
}

void Flash_SendTex(FlashWork *work, FlashParam *param) {
    s32 i;

    if (param->tex == NULL) {
        FlashTex *tex = &gFlash->tex[0];
        EmitTexSet *set = &tex->tex;

        if (set->isSent == 0) {
            tex->image.tex0 = func_001F3918(set->entry, 1, 0);
            set->entry[param->texIdx].tex0 = tex->image.tex0 | (func_001F39D8(&set->entry[param->texIdx]) << 37);
            set->isSent |= 1 << param->texIdx;
        } else {
            s32 bit = 1;

            if (!(set->isSent & (bit << param->texIdx))) {
                set->entry[param->texIdx].tex0 = tex->image.tex0 | (func_001F39D8(&set->entry[param->texIdx]) << 37);
                set->isSent |= bit << param->texIdx;
            }
        }
        set = &gFlash->tex[1].tex;
        if (set->isSent == 0) {
            for (i = 0; i < set->num; i++) {
                set->entry[i].tex0 = func_001F3830(&set->entry[i], 1, 0);
            }
            set->isSent = 1;
        }
    } else {
        s32 bit = 1;

        if (!(param->tex->isSent & (bit << param->image))) {
            param->tex->entry[param->image].tex0 = func_001F3830(&param->tex->entry[param->image], 1, 0);
            param->tex->entry[param->image + 1].tex0 = func_001F3830(&param->tex->entry[param->image + 1], 1, 0);
            param->tex->isSent = bit << param->image;
        }
    }
}

void FlashFx_Init(EftTask *task, void *param) {
    FlashWork *work = task->work;
    FlashParam *start = param;
    FlashDesc *desc = start->desc;

    memset(work, 0, sizeof(FlashWork));
    work->param = *start;
    work->param.texIdx = 0;
    Flash_Start(work, start, desc);
    gFlash->num++;
}

void FlashFx_Term(EftTask *task) {
    FlashWork *work = task->work;

    work->flags = 0;
    FlashPart_RemoveAll(work);
    gFlash->num--;
}

void FlashFx_Update(EftTask *task) {
    FlashWork *work = task->work;
    FlashParam *param = &work->param;
    FlashDesc *desc = param->desc;

    if (!BtlScene_IsEffectStopped(param->side, work->kind) && (work->flags & FLASH_READY)) {
        Flash_Step(desc, work, param);
    }
    if (work->flags & FLASH_OVER) {
        func_001F3638(task);
    } else {
        Flash_SendTex(work, param);
    }
}

void FlashFx_PostUpdate(EftTask *task) {
}

void FlashFx_Reset(EftTask *task) {
    func_001F3638(task);
}

void FlashFx_Draw(EftTask *task) {
    FlashWork *work = task->work;
    FlashParam *param = &work->param;

    if (BtlScene_IsEffectHidden(param->side, work->kind)) {
        return;
    }
    if (work->flags & FLASH_READY) {
        Flash_DrawAll(work, param);
    }
}

void FlashSet_Init(EftTask *task, void *param) {
    FlashTex *tex;
    s32 i;

    gFlash = EftHeap_Alloc(EftHeap_GetCur(), sizeof(FlashSet));
    memset(gFlash, 0, sizeof(FlashSet));
    gFlash->part = EftHeap_Alloc(EftHeap_GetCur(), sizeof(FlashPart) * FLASH_PART_MAX);
    memset(gFlash->part, 0, sizeof(FlashPart) * FLASH_PART_MAX);
    tex = &gFlash->tex[0];
    tex->file = BtlScene_GetCommonEntry(COMMON_FILE_TEX);
    tex = &gFlash->tex[1];
    tex->file = BtlScene_GetCommonEntry(COMMON_FILE_TEX + 1);
    for (i = 0; i < FLASH_LINE_NUM; i++) {
        func_001F3FD8(&gFlash->tex[i].tex, gFlash->tex[i].file);
    }
    gFlash->shape = &gFlashShape;
    gFlashGroup = func_001F3048(task, FLASH_MAX, sizeof(FlashWork));
}

void FlashSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gFlash->part);
    EftHeap_Free(EftHeap_GetCur(), gFlash);
    gFlash = NULL;
}

void FlashSet_Update(EftTask *task) {
    s32 i;

    if (gFlash->num > 0) {
        for (i = 0; i < FLASH_LINE_NUM; i++) {
            gFlash->tex[i].tex.isSent = 0;
        }
    }
}

void FlashSet_Reset(EftTask *task) {
}

EftTask *Flash_Create(FlashParam *param) {
    FlashParam copy = *param;

    return func_001F3398(gFlashGroup, &gFlashClass, &copy);
}

s32 Flash_Stop(EftTask *task) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & FLASH_READY)) {
        return 0;
    }
    work->flags |= FLASH_STOPS;
    return 1;
}

s32 Flash_End(EftTask *task) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & FLASH_READY)) {
        return 0;
    }
    work->flags |= FLASH_OVER;
    return 1;
}

/* 0: it has ended. */
s32 Flash_IsReady(EftTask *task) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlashFx_Update) {
        return 0;
    }
    work = task->work;
    return (work->flags & FLASH_READY) && work->flags;
}

s32 Flash_SetPos(EftTask *task, f32 *pos) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlashFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FLASH_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

s32 Flash_SetSize(EftTask *task, f32 size) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlashFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FLASH_READY)) {
        return 0;
    }
    work->param.size = size;
    return 1;
}

s32 Flash_SetDelay(EftTask *task, f32 delay) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlashFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FLASH_READY)) {
        return 0;
    }
    work->delay = delay;
    return 1;
}

s32 Flash_SetRest(EftTask *task, f32 rest) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlashFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FLASH_READY)) {
        return 0;
    }
    work->rest = rest;
    return 1;
}

s32 Flash_SetKind(EftTask *task, s32 kind) {
    FlashWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != FlashFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FLASH_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}
