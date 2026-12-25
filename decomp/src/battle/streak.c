#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Streaks: narrow pictures that fly out of a point around a direction, in two rows with values of their own; or, as the
 * other kind, a glow at the point. Used by the shots, ShotFx_Update3.
 */

#define STREAK_MAX 40
#define STREAK_PART_MAX 100
#define ROW_NUM 2
#define RAND_RANGE 2147483600.0f
#define RAND() ((f32)rand() / RAND_RANGE)
#define SPRITE_MAX 0xFFEF
#define SCREEN_MAX 0xFFF0

/* StreakDesc.kind */
#define KIND_GLOW 0
#define KIND_STREAK 1

/* StreakPart.flags */
#define PART_ON 0x1
#define PART_FULL 0x4 /* the colour is there */
#define PART_FADES 0x8
#define PART_LATE 0x10 /* goes to its last sizes */
#define PART_MIRRORED 0x20

/* StreakWork.flags */
#define STREAK_READY 0x1
#define STREAK_STOPS 0x2
#define STREAK_OVER 0x4

/* A base and a range. */
typedef struct {
    f32 base;
    f32 range;
} StreakValue;

typedef struct {
    u8 num; /* how many at once */
    u8 numB; /* instead of it, if not 0 */
    f32 interval; /* 0x4 */
    f32 turn; /* 0x8: from one to the next around the direction */
    f32 turnRange;
    f32 life; /* 0x10: in seconds */
    f32 lifeRange;
    f32 midAt; /* 0x18: 0 to 1 */
    f32 offset;
    f32 dist; /* 0x20 */
    f32 distRange;
    StreakValue speed[3]; /* 0x28: at the start, in between, at the end */
    StreakValue width[3]; /* 0x40 */
    StreakValue length[3]; /* 0x58 */
    f32 fadeIn; /* 0x70 */
    f32 fadeOut;
    f32 tiltMax; /* 0x78: between two opposite ones */
    f32 tiltMin;
} StreakRow; /* 0x80 */

typedef struct {
    u8 unk0;
    u8 kind;
    StreakRow row[ROW_NUM]; /* 0x4 */
} StreakDesc; /* 0x104 */

typedef struct {
    VuVec quad[ROW_NUM][4];
    VuVec st[4]; /* 0x80 */
    VuVec stMirrored[4]; /* 0xC0 */
} StreakShape; /* 0x100 */

typedef struct StreakPart {
    s32 flags;
    u8 unk4;
    u8 row;
    u8 layer;
    f32 age; /* 0x8 */
    f32 life;
    f32 midAt; /* 0x10 */
    f32 fadeAt;
    f32 length;
    f32 width;
    f32 lengthStep; /* 0x20 */
    f32 widthStep;
    s32 unk28[2];
    f32 speed; /* 0x30 */
    f32 speedStep;
    VuVec pos; /* 0x40 */
    VuVec world;
    VuVec dir; /* 0x60 */
    VuVec side;
    VuVec color; /* 0x80 */
    VuVec colorStep;
    EmitCorner quad[4]; /* 0xA0 */
    VuMtx mtx; /* 0xE0 */
    struct StreakPart *next; /* 0x120 */
    struct StreakPart *prev;
} StreakPart; /* 0x130 */

typedef struct {
    s32 side;
    f32 scale;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    EmitTexSet *tex;
    StreakDesc *desc;
    EmitColor *color; /* for each row */
} StreakParam; /* 0x40 */

typedef struct {
    TexEntry image;
    TexEntry clut;
} StreakTex;

typedef struct {
    StreakPart *first;
    StreakPart *last;
    StreakParam param; /* 0x10 */
    s32 flags; /* 0x50 */
    u8 kind;
    s32 num;
    f32 wait[ROW_NUM]; /* 0x5C */
    f32 delay; /* 0x64 */
    f32 rest;
    f32 angle[ROW_NUM]; /* 0x6C */
    VuMtx mtx; /* 0x80 */
    VuMtx dirMtx; /* 0xC0 */
    s32 texNum; /* 0x100 */
    StreakTex tex[ROW_NUM]; /* 0x108 */
    u64 tex0[ROW_NUM]; /* 0x148 */
} StreakWork; /* 0x160 */

typedef struct {
    StreakPart *part;
    s32 cur;
    StreakShape *shape;
} StreakSet; /* 0xC */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketQuad; /* 0x90 */

#define PACKET_GIF_QUAD 0xE400000000008001
#define PACKET_QUAD_REGS 0x42142142142160 /* PRIM, TEX0, then RGBAQ, ST, XYZF2 of each corner */
#define PROJECT_POINT ((s32 (*)(s32 *, f32 *, s32))Vu0Cur_ProjectPoint) /* called with one more argument */

f32 atan2f(f32 y, f32 x);
void sceVu0UnitMatrix(VuMtx out);
void sceVu0RotMatrixZ(VuMtx out, VuMtx in, f32 angle);
void sceVu0ApplyMatrix(f32 *out, VuMtx mtx, f32 *in);
void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

StreakPart *StreakPart_Add(StreakWork *work);
void Streak_Clear(StreakWork *work);
void Streak_SetImage(StreakWork *work, s32 idx, EmitTexSet *tex, s32 image, s32 clut);
s32 Streak_AddGlow(StreakRow *row, EmitColor *color, StreakWork *work, StreakParam *param);
void Streak_MoveGlows(StreakDesc *desc, StreakWork *work, StreakParam *param);
s32 Streak_IsOff(s32 x, s32 y, s32 z);
void Streak_DrawGlows(StreakWork *work, StreakParam *param);
s32 Streak_AddStreak(StreakRow *row, EmitColor *color, StreakWork *work, StreakParam *param, f32 angle, s32 idx);
void Streak_MoveStreaks(StreakDesc *desc, StreakWork *work, StreakParam *param);
void Streak_MakeMtx(VuMtx out, f32 *dir, f32 *side, f32 *pos);
void Streak_DrawStreaks(StreakWork *work, StreakParam *param);
s32 Streak_Begin(StreakWork *work, StreakParam *param);
void Streak_AddParts(StreakDesc *desc, StreakWork *work, StreakParam *param, s32 idx);
void Streak_Step(StreakDesc *desc, StreakWork *work, StreakParam *param);
void Streak_SendTex(StreakWork *work, StreakParam *param);
void Streak_Init(EftTask *task, void *param);
void Streak_Term(EftTask *task);
void Streak_Update(EftTask *task);
void Streak_PostUpdate(EftTask *task);
void Streak_Reset(EftTask *task);
void Streak_Draw(EftTask *task);
void StreakSet_Init(EftTask *task, void *param);
void StreakSet_Term(EftTask *task);
void StreakSet_Update(EftTask *task);
void StreakSet_Reset(EftTask *task);

EftClass gStreakSetClass = { StreakSet_Update, StreakSet_Init, StreakSet_Term, NULL, StreakSet_Reset };
EftClass gStreakClass = { Streak_Update, Streak_Init, Streak_Term, Streak_PostUpdate, Streak_Reset, Streak_Draw };

StreakShape gStreakShape = {
    {
        { { -0.5f, 0.0f, 0.0f, 1.0f }, { 0.5f, 0.0f, 0.0f, 1.0f }, { -0.35f, 0.0f, 1.0f, 1.0f }, { 0.35f, 0.0f, 1.0f, 1.0f } },
        { { -0.5f, 0.0f, 0.0f, 1.0f }, { 0.5f, 0.0f, 0.0f, 1.0f }, { -0.43f, 0.0f, 1.0f, 1.0f }, { 0.43f, 0.0f, 1.0f, 1.0f } },
    },
    { { 0.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 1.0f, 0.0f } },
    { { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f } },
};

StreakSet *gStreak = NULL;
EftGroup *gStreakGroup = NULL;

StreakPart *StreakPart_Add(StreakWork *work) {
    StreakPart *part = NULL;
    s32 idx = gStreak->cur;
    s32 i;

    for (i = 0; i < STREAK_PART_MAX; i++) {
        if (gStreak->part[idx].flags == 0) {
            part = &gStreak->part[idx];
            part->next = NULL;
            part->prev = NULL;
            gStreak->cur = idx + 1;
            if (gStreak->cur >= STREAK_PART_MAX) {
                gStreak->cur = 0;
            }
            break;
        }
        idx++;
        if (idx >= STREAK_PART_MAX) {
            idx = 0;
        }
    }
    if (part != NULL) {
        if (work->first == NULL) {
            work->first = part;
        }
        if (work->last == NULL) {
            work->last = part;
        } else {
            part->prev = work->last;
            work->last->next = part;
            work->last = part;
        }
    }
    return part;
}

void Streak_Clear(StreakWork *work) {
    StreakPart **link;
    StreakPart *part;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        part->flags = 0;
    }
    work->first = NULL;
    work->last = NULL;
}

void Streak_SetImage(StreakWork *work, s32 idx, EmitTexSet *tex, s32 image, s32 clut) {
    TexEntry *imageOut = (TexEntry *)((idx << 5) + (u32)work + 0x108); /* work->tex[idx].image */
    TexEntry *clutOut = (TexEntry *)((idx << 5) + (u32)work + 0x118);

    *imageOut = *(TexEntry *)((image << 4) + (u32)tex->entry);
    *clutOut = *(TexEntry *)((clut << 4) + (u32)tex->entry);
    work->param.texIdx = clut;
}

s32 Streak_AddGlow(StreakRow *row, EmitColor *color, StreakWork *work, StreakParam *param) {
    StreakPart *part = StreakPart_Add(work);
    f32 value;

    if (part == NULL) {
        return 0;
    }
    part->flags |= PART_ON;
    part->life = (row->life + row->lifeRange * RAND()) * 30.0f;
    part->age = 0.0f;
    part->midAt = part->life * row->midAt;
    part->fadeAt = part->life - row->fadeOut;
    part->layer = 1;
    Vec4_Set(part->pos, 0.0f, 0.0f, 0.0f, 1.0f);
    part->color[0] = color->fromRange[0] * RAND();
    part->color[1] = color->fromRange[1] * RAND();
    part->color[2] = color->fromRange[2] * RAND();
    Vec3_Add(part->color, part->color, color->from);
    part->color[3] = 0.0f;
    part->colorStep[0] = color->toRange[0] * RAND();
    part->colorStep[1] = color->toRange[1] * RAND();
    part->colorStep[2] = color->toRange[2] * RAND();
    Vec3_Add(part->colorStep, part->colorStep, color->to);
    Vec3_Sub(part->colorStep, part->colorStep, color->from);
    Vec3_Scale(part->colorStep, part->colorStep, 1.0f / part->life);
    value = color->from[3] + color->fromRange[3] * RAND();
    part->colorStep[3] = value / row->fadeIn;
    value = row->width[0].base + row->width[0].range * RAND();
    part->width = param->scale * value;
    part->width *= param->scale;
    value = row->width[1].base + row->width[1].range * RAND();
    value *= param->scale;
    part->widthStep = (value - part->width) / part->midAt;
    Vec4_Scale(part->colorStep, part->colorStep, 1.0f);
    return 1;
}

static __inline__ void Streak_Remove(StreakWork *work, StreakPart *part) {
    StreakPart **next = &part->next;

    if (part->prev != NULL) {
        part->prev->next = *next;
    } else {
        work->first = *next;
    }
    if (part->next != NULL) {
        part->next->prev = part->prev;
    } else {
        work->last = part->prev;
    }
}

void Streak_MoveGlows(StreakDesc *desc, StreakWork *work, StreakParam *param) {
    StreakPart *part;
    StreakPart **link;
    StreakRow *row;
    f32 left;
    f32 value;

    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->age < part->life) {
            row = &desc->row[part->row];
            if (!(part->flags & PART_FULL) && part->age >= row->fadeIn) {
                part->flags |= PART_FULL;
                part->colorStep[3] = 0.0f;
            }
            if (!(part->flags & PART_FADES) && part->age >= part->fadeAt) {
                part->flags |= PART_FADES;
                left = part->life - part->age;
                part->colorStep[3] = -part->color[3] / left;
            }
            if (!(part->flags & PART_LATE) && part->age >= part->midAt) {
                left = part->life - part->age;
                part->widthStep =
                    ((row->width[2].base + row->width[2].range * RAND()) * param->scale - part->width) / left;
                part->flags |= PART_LATE;
            }
            Vec4_Add(part->color, part->color, part->colorStep);
            Vec4_Clamp(part->color, part->color, 0.0f, 255.0f);
            part->width += part->widthStep;
            if (part->width < 0.0f) {
                part->width = 0.0f;
            }
            part->age += 1.0f;
        } else {
            part->flags = 0;
            Streak_Remove(work, part);
            work->num--;
        }
    }
}

s32 Streak_IsOff(s32 x, s32 y, s32 z) {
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

/* Registers, and a few constants that are taken out of the loop; like Corona_DrawSprite. */
#ifdef NON_MATCHING
static __inline__ PacketSprite *Streak_AddSprite(s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, s32 z,
                                                 StreakPart *part, f32 s0, f32 t0, f32 s1, f32 t1) {
    PacketSprite *packet = (PacketSprite *)gPacketCur;

    gPacketCur += sizeof(PacketSprite);
    if (packet == NULL) {
        return NULL;
    }
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = PACKET_SPRITE_REGS;
    packet->r = part->color[0];
    packet->g = part->color[1];
    packet->b = part->color[2];
    packet->a = part->color[3];
    packet->q = 1.0f;
    packet->vtx[0].x = x0;
    packet->vtx[0].y = y0;
    packet->vtx[0].z = z << 8;
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = x1;
    packet->vtx[1].y = y1;
    packet->vtx[1].z = z << 8;
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = x2;
    packet->vtx[2].y = y2;
    packet->vtx[2].z = z << 8;
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = x3;
    packet->vtx[3].y = y3;
    packet->vtx[3].z = z << 8;
    packet->vtx[3].f = 0xFF;
    packet->vtx[0].s = s0;
    packet->vtx[0].t = t0;
    packet->vtx[1].s = s0;
    packet->vtx[1].t = t1;
    packet->vtx[2].s = s1;
    packet->vtx[2].t = t0;
    packet->vtx[3].s = s1;
    packet->vtx[3].t = t1;
    return packet;
}

void Streak_DrawGlows(StreakWork *work, StreakParam *param) {
    VuMtx m;
    VuVec aspect = { 1.0f, 1.16666667f, 1.0f, 1.0f };
    VuVec pos;
    VuVec a;
    VuVec b;
    EmitPos at;
    EmitPos cornerA;
    EmitPos cornerB;
    f32 viewScale = D_00387A34->scale;
    StreakPart *part;
    PacketSprite *packet;
    s32 order;
    s32 isOn;
    u32 w;
    u32 h;
    u32 scale;

    func_00312F18(&at.x, D_00387A34->toScreen, param->pos, 1);
    order = at.z >> 8;
    for (part = work->first; part != NULL; part = part->next) {
        Vec3_Add(part->world, part->pos, param->pos);
        part->world[3] = 1.0f;
        isOn = 1;
        Vec3_Copy(pos, part->world);
        pos[3] = 1.0f;
        func_00312F18(&at.x, D_00387A34->toScreen, pos, 1);
        w = part->width * 32.0f;
        h = part->width * 32.0f;
        scale = 4096.0f * viewScale / at.w;
        w = w * scale >> 12;
        h = h * scale >> 12;
        if (w < 2 || h < 2) {
            isOn = 0;
        }
        if (isOn) {
            cornerA.x = w;
            cornerA.y = h;
            cornerA.z = 0;
            cornerA.w = 1;
            cornerB.x = -w;
            cornerB.y = h;
            cornerB.z = 0;
            cornerB.w = 1;
            func_00312730(a, &cornerA.x);
            func_00312730(b, &cornerB.x);
            sceVu0UnitMatrix(m);
            sceVu0RotMatrixZ(m, m, 0.0f);
            sceVu0ApplyMatrix(a, m, a);
            sceVu0ApplyMatrix(b, m, b);
            func_00312668(a, a, aspect);
            func_00312668(b, b, aspect);
            func_00312710(&cornerA.x, a);
            func_00312710(&cornerB.x, b);
            if (Streak_IsOff(at.x - cornerA.x, at.y - cornerA.y, at.z)) {
                isOn = 0;
            } else if (Streak_IsOff(at.x + cornerB.x, at.y + cornerB.y, at.z)) {
                isOn = 0;
            } else if (Streak_IsOff(at.x - cornerB.x, at.y - cornerB.y, at.z)) {
                isOn = 0;
            } else if (Streak_IsOff(at.x + cornerA.x, at.y + cornerA.y, at.z)) {
                isOn = 0;
            }
            if (isOn) {
                packet = Streak_AddSprite(at.x - cornerA.x, at.y - cornerA.y, at.x + cornerB.x, at.y + cornerB.y,
                                          at.x - cornerB.x, at.y - cornerB.y, at.x + cornerA.x, at.y + cornerA.y,
                                          at.z >> 8, part, 0.0f, 0.0f, 1.0f, 1.0f);
                if (packet == NULL) {
                    return;
                }
                packet->tex0 = work->tex0[0];
                Packet_Add(packet, order, part->layer);
            }
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/streak", Streak_DrawGlows);
#endif

s32 Streak_AddStreak(StreakRow *row, EmitColor *color, StreakWork *work, StreakParam *param, f32 angle, s32 idx) {
    StreakPart *part = StreakPart_Add(work);
    VuVec side;
    f32 value;

    if (part == NULL) {
        return 0;
    }
    Vec4_Set(side, 1.0f, 0.0f, 0.0f, 1.0f);
    part->flags |= PART_ON;
    if (!(rand() & 1)) {
        part->flags |= PART_MIRRORED;
    }
    part->life = (row->life + row->lifeRange * RAND()) * 30.0f;
    part->age = 0.0f;
    part->midAt = part->life * row->midAt;
    part->fadeAt = part->life - row->fadeOut;
    part->row = idx;
    part->layer = 1;
    Vec4_Set(part->pos, 0.0f, 0.0f, 0.0f, 1.0f);
    value = (row->tiltMax - row->tiltMin) * 0.5f * RAND();
    value += row->tiltMin * 0.5f;
    Vec4_Set(part->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    Mtx_RotateX(part->mtx, work->mtx, value);
    Mtx_RotateZ(part->mtx, part->mtx, angle);
    Mtx_MulVec4(part->dir, part->mtx, part->dir);
    Mtx_MulVec4(part->dir, work->dirMtx, part->dir);
    Vec3_Scale(part->pos, part->dir, row->dist + row->distRange * RAND());
    part->pos[3] = 1.0f;
    if (row->offset > 0.0f) {
        VuVec offset;

        Vec4_Set(offset, 0.0f, row->offset, 0.0f, 1.0f);
        Mtx_MulVec4(offset, part->mtx, offset);
        Mtx_MulVec4(offset, work->dirMtx, offset);
        Vec3_Add(part->pos, part->pos, offset);
    }
    part->pos[3] = 1.0f;
    value = row->length[0].base + row->length[0].range * RAND();
    part->length = param->scale * value;
    value = row->width[0].base + row->width[0].range * RAND();
    part->width = param->scale * value;
    value = row->length[1].base + row->length[1].range * RAND();
    part->lengthStep = (value - part->length) / part->midAt;
    value = row->width[1].base + row->width[1].range * RAND();
    part->widthStep = (value - part->width) / part->midAt;
    Mtx_MulVec4(part->side, part->mtx, side);
    Mtx_MulVec4(part->side, work->dirMtx, part->side);
    part->color[0] = color->fromRange[0] * RAND();
    part->color[1] = color->fromRange[1] * RAND();
    part->color[2] = color->fromRange[2] * RAND();
    Vec3_Add(part->color, part->color, color->from);
    part->color[3] = 0.0f;
    part->colorStep[0] = color->toRange[0] * RAND();
    part->colorStep[1] = color->toRange[1] * RAND();
    part->colorStep[2] = color->toRange[2] * RAND();
    Vec3_Add(part->colorStep, part->colorStep, color->to);
    Vec3_Sub(part->colorStep, part->colorStep, color->from);
    Vec3_Scale(part->colorStep, part->colorStep, 1.0f / part->life);
    value = color->from[3] + color->fromRange[3] * RAND();
    part->colorStep[3] = value / row->fadeIn;
    part->speed = row->speed[0].base + row->speed[0].range * RAND();
    value = row->speed[1].base + row->speed[1].range * RAND();
    part->speedStep = (value - part->speed) / part->midAt;
    part->speed *= param->scale;
    part->speedStep *= param->scale;
    part->width *= param->scale;
    part->widthStep *= param->scale;
    part->length *= param->scale;
    part->lengthStep *= param->scale;
    Vec4_Scale(part->colorStep, part->colorStep, 1.0f);
    return 1;
}

void Streak_MoveStreaks(StreakDesc *desc, StreakWork *work, StreakParam *param) {
    VuVec *quad[ROW_NUM];
    VuVec move = { 0.0f };
    StreakPart *part;
    StreakPart **link;
    StreakRow *row;
    f32 left;
    f32 value;
    s32 i;

    quad[0] = gStreak->shape->quad[0];
    quad[1] = gStreak->shape->quad[1];
    for (link = &work->first; *link != NULL; link = &part->next) {
        part = *link;
        if (part->age < part->life) {
            row = &desc->row[part->row];
            for (i = 0; i < 4; i++) {
                part->quad[i].x = quad[part->row][i][0] * part->width;
                part->quad[i].y = 0.0f;
                part->quad[i].z = quad[part->row][i][2] * part->length;
                part->quad[i].w = 1.0f;
            }
            Vec3_Scale(move, part->dir, part->speed);
            Vec3_Add(part->pos, part->pos, move);
            Vec3_Add(part->world, part->pos, param->pos);
            part->world[3] = 1.0f;
            if (!(part->flags & PART_FULL) && part->age >= row->fadeIn) {
                part->flags |= PART_FULL;
                part->colorStep[3] = 0.0f;
            }
            if (!(part->flags & PART_FADES) && part->age >= part->fadeAt) {
                part->flags |= PART_FADES;
                left = part->life - part->age;
                part->colorStep[3] = -part->color[3] / left;
            }
            if (!(part->flags & PART_LATE) && part->age >= part->midAt) {
                left = part->life - part->age;
                value = row->speed[2].base + row->speed[2].range * RAND();
                part->speedStep = (value - part->speed) / left;
                value = row->length[2].base + row->length[2].range * RAND();
                part->lengthStep = (value - part->length) / left;
                value = row->width[2].base + row->width[2].range * RAND();
                part->widthStep = (value - part->width) / left;
                part->speedStep *= param->scale;
                part->widthStep *= param->scale;
                part->lengthStep *= param->scale;
                part->flags |= PART_LATE;
            }
            Vec4_Add(part->color, part->color, part->colorStep);
            Vec4_Clamp(part->color, part->color, 0.0f, 255.0f);
            part->speed += part->speedStep;
            part->width += part->widthStep;
            part->length += part->lengthStep;
            part->age += 1.0f;
        } else {
            part->flags = 0;
            Streak_Remove(work, part);
            work->num--;
        }
    }
}

void Streak_MakeMtx(VuMtx out, f32 *dir, f32 *side, f32 *pos) {
    VuVec x;
    VuVec y;
    VuVec z;

    Vec3_Copy(z, dir);
    z[3] = 1.0f;
    Vec3_Normalize(z, z);
    Vec3_Copy(x, side);
    x[3] = 1.0f;
    Vec3_Normalize(x, x);
    Vec3_Cross(y, z, x);
    Vec3_Normalize(y, y);
    Mtx_StoreIdentity(out);
    out[0][0] = x[0];
    out[1][0] = y[0];
    out[2][0] = z[0];
    out[0][1] = x[1];
    out[1][1] = y[1];
    out[2][1] = z[1];
    out[0][2] = x[2];
    out[1][2] = y[2];
    out[2][2] = z[2];
    out[3][0] = pos[0];
    out[3][1] = pos[1];
    out[3][2] = pos[2];
}

/* The original enters the loop over the corners in its middle, at the test of `i`. */
#ifdef NON_MATCHING
static __inline__ s32 Streak_IsPosOff(EmitPos *pos) {
    if ((u32)pos->x > SCREEN_MAX || (u32)pos->y > SCREEN_MAX || pos->z < 0) {
        return 1;
    }
    return 0;
}

void Streak_DrawStreaks(StreakWork *work, StreakParam *param) {
    VuMtx mtx;
    VuVec pos;
    EmitCorner stq[4];
    EmitPos screen[4];
    s32 color[4];
    StreakPart *part;
    PacketQuad *packet;
    s32 isOff;
    s32 z;
    s32 i;
    f32 q;

    for (part = work->first; part != NULL; part = part->next) {
        Streak_MakeMtx(mtx, part->dir, part->side, param->pos);
        isOff = 0;
        for (i = 0; i < 4 && !isOff; i++) {
            Mtx_MulVec4(pos, mtx, &part->quad[i].x);
            PROJECT_POINT(&screen[i].x, pos, 1);
            isOff = Streak_IsPosOff(&screen[i]);
            if (!isOff) {
                q = 1.0f / screen[i].w;
                if (part->flags & PART_MIRRORED) {
                    Vec3_Scale(&stq[i].x, gStreak->shape->stMirrored[i], q);
                } else {
                    Vec3_Scale(&stq[i].x, gStreak->shape->st[i], q);
                }
            }
        }
        if (isOff) {
            continue;
        }
        packet = (PacketQuad *)gPacketCur;
        gPacketCur += sizeof(PacketQuad);
        if (packet == NULL) {
            return;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = PACKET_GIF_QUAD;
        packet->gifRegs = PACKET_QUAD_REGS;
        Vec4_ToInt(color, part->color);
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
        packet->vtx[0].x = screen[0].x;
        packet->vtx[0].y = screen[0].y;
        packet->vtx[0].z = screen[0].z;
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = screen[1].x;
        packet->vtx[1].y = screen[1].y;
        packet->vtx[1].z = screen[1].z;
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = screen[2].x;
        packet->vtx[2].y = screen[2].y;
        packet->vtx[2].z = screen[2].z;
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = screen[3].x;
        packet->vtx[3].y = screen[3].y;
        packet->vtx[3].z = screen[3].z;
        packet->vtx[3].f = 0xFF;
        packet->tex0 = work->tex0[part->row];
        z = (screen[0].z + screen[3].z + (screen[2].z + screen[1].z)) >> 10;
        Packet_Add(packet, z, part->layer);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/streak", Streak_DrawStreaks);
#endif

s32 Streak_Begin(StreakWork *work, StreakParam *param) {
    StreakDesc *desc = param->desc;
    f32 angleX;
    f32 angleY;
    s32 i;

    work->flags |= STREAK_READY;
    Vec3_Normalize(param->dir, param->dir);
    Mtx_StoreIdentity(work->mtx);
    angleX = func_0030D610(param->dir[1]);
    angleY = atan2f(-param->dir[0], -param->dir[2]);
    Mtx_RotateX(work->dirMtx, work->mtx, angleX);
    Mtx_RotateY(work->dirMtx, work->dirMtx, angleY);
    work->angle[0] = 0.0f;
    work->angle[1] = 0.0f;
    if (desc->kind == KIND_GLOW) {
        work->texNum = 1;
    } else {
        work->texNum = 2;
    }
    for (i = 0; i < work->texNum; i++) {
        Streak_SetImage(work, i, param->tex, param->texIdx + i, param->texIdx + i);
    }
    return 1;
}

void Streak_AddParts(StreakDesc *desc, StreakWork *work, StreakParam *param, s32 idx) {
    StreakRow *row = &desc->row[idx];
    EmitColor *color = &param->color[idx];
    f32 num = row->num;
    f32 *angle;
    f32 *wait;
    f32 round;
    f32 range;
    s32 isAdded;

    if (row->numB != 0) {
        num = row->numB;
    }
    wait = &work->wait[idx];
    angle = &work->angle[idx];
    do {
        if (!(*wait <= 0.0f)) {
            break;
        }
        isAdded = 0;
        if (num > 0.0f) {
            range = RAND_RANGE;
            round = TWO_PI;
            do {
                switch (desc->kind) {
                case KIND_GLOW:
                    isAdded = Streak_AddGlow(desc->row, param->color, work, param);
                    break;
                case KIND_STREAK:
                    isAdded = Streak_AddStreak(row, color, work, param, *angle, idx);
                    break;
                }
                if (!isAdded) {
                    break;
                }
                work->num++;
                *angle += row->turn + row->turnRange * ((f32)rand() / range);
                if (*angle >= PI) {
                    *angle -= round;
                } else if (*angle <= -PI) {
                    *angle += round;
                }
                num -= 1.0f;
            } while (num > 0.0f);
        }
        *wait += row->interval;
    } while (isAdded);
}

void Streak_Step(StreakDesc *desc, StreakWork *work, StreakParam *param) {
    s32 rowNum = 1;
    s32 i;

    if (desc->kind == KIND_STREAK) {
        rowNum = 2;
    }
    if ((work->flags & STREAK_STOPS) && work->rest <= 0.0f) {
        if (work->num <= 0) {
            work->flags |= STREAK_OVER;
        }
    } else if (work->delay < 0.0f) {
        for (i = 0; i < rowNum; i++) {
            if (work->wait[i] <= 0.0f) {
                Streak_AddParts(desc, work, param, i);
            } else {
                work->wait[i] -= 1.0f;
            }
        }
    } else {
        work->delay -= 1.0f;
    }
    if ((work->flags & STREAK_STOPS) && work->rest > 0.0f) {
        work->rest -= 1.0f;
    }
    switch (desc->kind) {
    case KIND_GLOW:
        Streak_MoveGlows(desc, work, param);
        break;
    case KIND_STREAK:
        Streak_MoveStreaks(desc, work, param);
        break;
    }
}

/* The original loads `texIdx` and `tex` in the other order, twice. */
#ifdef NON_MATCHING
void Streak_SendTex(StreakWork *work, StreakParam *param) {
    s32 mask = 1 << param->texIdx;
    s32 i;

    if (!(param->tex->isSent & mask)) {
        for (i = 0; i < work->texNum; i++) {
            work->tex0[i] = func_001F3918(&work->tex[i].image, 1, 0);
            work->tex0[i] |= func_001F39D8(&work->tex[i].clut) << 37;
            param->tex->entry[param->texIdx + i].tex0 = work->tex0[i];
        }
        param->tex->isSent |= 1 << param->texIdx;
    } else {
        for (i = 0; i < work->texNum; i++) {
            work->tex0[i] = param->tex->entry[param->texIdx + i].tex0;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/streak", Streak_SendTex);
#endif

void Streak_Init(EftTask *task, void *param) {
    StreakWork *work = task->work;

    memset(work, 0, sizeof(StreakWork));
    work->param = *(StreakParam *)param;
    Streak_Begin(work, &work->param);
}

void Streak_Term(EftTask *task) {
    StreakWork *work = task->work;

    work->flags = 0;
    Streak_Clear(work);
}

void Streak_Update(EftTask *task) {
    StreakWork *work = task->work;
    StreakParam *param = &work->param;
    StreakDesc *desc = param->desc;

    if (!BtlScene_IsEffectStopped(param->side, work->kind)) {
        Streak_Step(desc, work, param);
    }
    if (work->flags & STREAK_OVER) {
        func_001F3638(task);
        return;
    }
    Streak_SendTex(work, param);
}

void Streak_PostUpdate(EftTask *task) {
}

void Streak_Reset(EftTask *task) {
    func_001F3638(task);
}

/* Matches; but a delay slot is filled differently as long as Streak_DrawStreaks comes from the assembly. */
#ifdef NON_MATCHING
void Streak_Draw(EftTask *task) {
    StreakWork *work = task->work;
    StreakParam *param = &work->param;
    StreakDesc *desc = param->desc;

    if (BtlScene_IsEffectHidden(param->side, work->kind)) {
        return;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(D_00387A34->toScreen);
    switch (desc->kind) {
    case KIND_GLOW:
        Streak_DrawGlows(work, param);
        break;
    case KIND_STREAK:
        Streak_DrawStreaks(work, param);
        break;
    }
    Vu0Cur_Pop();
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/streak", Streak_Draw);
#endif

void StreakSet_Init(EftTask *task, void *param) {
    gStreak = func_001EBEB8(func_001EBFD8(), sizeof(StreakSet));
    memset(gStreak, 0, sizeof(StreakSet));
    gStreak->part = func_001EBEB8(func_001EBFD8(), sizeof(StreakPart) * STREAK_PART_MAX);
    memset(gStreak->part, 0, sizeof(StreakPart) * STREAK_PART_MAX);
    gStreak->shape = &gStreakShape;
    gStreakGroup = func_001F3048(task, STREAK_MAX, sizeof(StreakWork));
}

void StreakSet_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gStreak->part);
    func_001EBF50(func_001EBFD8(), gStreak);
    gStreak = NULL;
}

void StreakSet_Update(EftTask *task) {
}

void StreakSet_Reset(EftTask *task) {
}

EftTask *Streak_Create(StreakParam *param) {
    StreakParam copy = *param;

    return func_001F3398(gStreakGroup, &gStreakClass, &copy);
}

#define STREAK_CHECK(task, work) \
    if (task == NULL) { \
        return 0; \
    } \
    work = task->work; \
    if (work == NULL) { \
        return 0; \
    } \
    if (!(work->flags & STREAK_READY)) { \
        return 0; \
    }

s32 Streak_Stop(EftTask *task) {
    StreakWork *work;

    STREAK_CHECK(task, work);
    work->flags |= STREAK_STOPS;
    return 1;
}

s32 Streak_End(EftTask *task) {
    StreakWork *work;

    STREAK_CHECK(task, work);
    work->flags |= STREAK_OVER;
    return 1;
}

s32 Streak_IsReady(EftTask *task) {
    StreakWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (work->flags & STREAK_READY) {
        return 1;
    }
    return 0;
}

s32 Streak_SetPos(EftTask *task, f32 *pos) {
    StreakWork *work;

    STREAK_CHECK(task, work);
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

s32 Streak_SetDir(EftTask *task, f32 *dir) {
    StreakWork *work;
    StreakParam *param;
    f32 angleX;
    f32 angleY;

    STREAK_CHECK(task, work);
    param = &work->param;
    Vec3_Normalize(param->dir, dir);
    angleX = func_0030D610(param->dir[1]);
    angleY = atan2f(-param->dir[0], -param->dir[2]);
    Mtx_StoreIdentity(work->dirMtx);
    Mtx_RotateX(work->dirMtx, work->dirMtx, angleX);
    Mtx_RotateY(work->dirMtx, work->dirMtx, angleY);
    return 1;
}

s32 Streak_SetScale(EftTask *task, f32 scale) {
    StreakWork *work;

    STREAK_CHECK(task, work);
    work->param.scale = scale;
    return 1;
}

s32 Streak_SetDelay(EftTask *task, f32 delay) {
    StreakWork *work;

    STREAK_CHECK(task, work);
    work->delay = delay;
    return 1;
}

s32 Streak_SetRest(EftTask *task, f32 rest) {
    StreakWork *work;

    STREAK_CHECK(task, work);
    work->rest = rest;
    return 1;
}

s32 Streak_SetTex(EftTask *task, s32 idx, EmitTexSet *tex, s32 image, s32 clut) {
    StreakWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Streak_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & STREAK_READY)) {
        return 0;
    }
    Streak_SetImage(work, idx, tex, image, clut);
    return 1;
}

s32 Streak_SetKind(EftTask *task, s32 kind) {
    StreakWork *work;

    STREAK_CHECK(task, work);
    work->kind = kind;
    return 1;
}
