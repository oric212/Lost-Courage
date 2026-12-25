#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Glows. One picture that fades in, pulses, turns and fades out, on the screen or
 * standing in the world along a direction. Used by the blasts, the charging, the limbs and the shots.
 */

#define FRAMES 30.0f /* pictures in a second */
#define RAND_RANGE 2147483600.0f
#define GLOW_MAX 20
#define SPRITE_MAX 0xFFEF
#define SPRITE_Z_FRONT 0xFFFFFF

/* GlowWork.flags */
#define GLOW_READY 0x1
#define GLOW_STOPS 0x2
#define GLOW_OVER 0x4
#define GLOW_ENDLESS 0x8
#define GLOW_ONE_VIEW 0x10
#define GLOW_FULL 0x20 /* the colour is there */
#define GLOW_FADES 0x40
#define GLOW_SHRINKS 0x80
#define GLOW_FRAMES 0x100

/* GlowDesc.shape */
enum { GLOW_SPRITE, GLOW_STANDS };

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} GlowVec;

typedef struct {
    u8 layer;
    u8 shape;
    f32 rollStep; /* 0x4 */
    f32 width;
    f32 height;
    f32 scaleFrom; /* 0x10 */
    f32 scaleTo;
    f32 pulseTime; /* 0x18: in seconds */
    f32 fadeIn;    /* in pictures */
    f32 fadeOut;   /* 0x20 */
    s32 cols;      /* of the frames in the picture */
    s32 rows;
    f32 frameTime;
} GlowDesc; /* 0x30 */

typedef struct {
    s32 side;
    s32 texIdx;
    f32 time; /* in seconds, 0: no end */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    EmitTexSet *tex; /* 0x30 */
    GlowDesc *desc;
    f32 *color;
} GlowParam; /* 0x40 */

typedef struct {
    GlowParam param;
    s32 flags; /* 0x40 */
    u8 kind;
    u8 frame;
    s32 frameNum;
    f32 colSize; /* 0x4C */
    f32 rowSize; /* 0x50 */
    f32 frameTime;
    f32 end;
    f32 delay;
    f32 rest; /* 0x60 */
    f32 width;
    f32 height;
    f32 roll;
    f32 alphaStep; /* 0x70 */
    f32 pulse;     /* goes up and down */
    f32 pulseMax;
    f32 pulseGain;
    VuVec color; /* 0x80 */
    f32 uv[4];   /* 0x90: left, right, top, bottom */
    TexEntry image; /* 0xA0 */
    TexEntry clut;
    u64 tex0; /* 0xC0 */
} GlowWork; /* 0xD0 */

typedef struct {
    s32 num;
} GlowMain;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} GlowPacket; /* 0x90 */

void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

void GlowMain_Update(EftTask *task);
void GlowMain_Init(EftTask *task, void *param);
void GlowMain_Term(EftTask *task);
void GlowMain_Reset(EftTask *task);
void Glow_Update(EftTask *task);
void Glow_Init(EftTask *task, void *param);
void Glow_Term(EftTask *task);
void Glow_PostUpdate(EftTask *task);
void Glow_Reset(EftTask *task);
void Glow_Draw(EftTask *task);
void Glow_DrawSprite(EftTask *task, EmitVec color, f32 width, f32 height, u64 tex0);

EftClass gGlowMainClass = { GlowMain_Update, GlowMain_Init, GlowMain_Term, NULL, GlowMain_Reset, NULL };
EftClass gGlowClass = { Glow_Update, Glow_Init, Glow_Term, Glow_PostUpdate, Glow_Reset, Glow_Draw };

GlowMain *gGlow = NULL;
EftGroup *gGlowGroup = NULL;

void Glow_UseTex(GlowWork *work, EmitTexSet *tex, s32 image, s32 clut) {
    work->image = ((TexEntry *)tex)[image];
    work->clut = ((TexEntry *)tex)[clut];
    work->param.texIdx = clut;
}

void Glow_SendTex(GlowWork *work, GlowParam *param) {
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

void Glow_Step(GlowWork *work) {
    GlowDesc *desc = work->param.desc;
    f32 *color = work->param.color;
    f32 scale;

    if (work->delay <= 0.0f) {
        if (!(work->flags & GLOW_FULL)) {
            work->color[3] += work->alphaStep;
            if (work->color[3] >= color[3]) {
                work->color[3] = color[3];
                work->flags |= GLOW_FULL;
            }
        }
        if ((work->flags & GLOW_STOPS) && work->rest <= 0.0f) {
            if (!(work->flags & GLOW_FADES)) {
                work->alphaStep = -work->color[3] / desc->fadeOut;
                work->flags |= GLOW_FADES;
            }
            work->color[3] += work->alphaStep;
        }
        work->roll += desc->rollStep;
        if (work->roll >= PI) {
            work->roll -= TWO_PI;
        } else if (work->roll <= -PI) {
            work->roll += TWO_PI;
        }
        scale = desc->scaleFrom + work->pulseGain * (work->pulse / work->pulseMax);
        work->width = desc->width * scale * work->param.size;
        work->height = desc->height * scale * work->param.size;
        if (!(work->flags & GLOW_SHRINKS)) {
            work->pulse += 1.0f;
            if (work->pulse >= work->pulseMax) {
                work->pulse = work->pulseMax;
                work->flags |= GLOW_SHRINKS;
            }
        } else {
            work->pulse -= 1.0f;
            if (work->pulse <= 0.0f) {
                work->pulse = 0.0f;
                work->flags &= ~GLOW_SHRINKS;
            }
        }
        if (work->flags & GLOW_FRAMES) {
            work->uv[0] = (work->frame % desc->cols) * work->colSize;
            work->uv[1] = work->uv[0] + work->colSize;
            work->uv[2] = (work->frame / desc->cols) * work->rowSize;
            work->uv[3] = work->uv[2] + work->rowSize;
            work->frameTime += rand() / RAND_RANGE;
            if (work->frameTime >= desc->frameTime) {
                work->frameTime -= desc->frameTime;
                work->frame += 1.0f;
                if (work->frame >= work->frameNum) {
                    work->frame = 0;
                }
            }
        }
    } else {
        work->delay -= 1.0f;
    }
    if (work->flags & GLOW_STOPS) {
        if (work->rest > 0.0f) {
            work->rest -= 1.0f;
        }
        if (work->color[3] <= 0.0f) {
            work->flags |= GLOW_OVER;
        }
    }
    if (!(work->flags & GLOW_ENDLESS) && work->delay <= 0.0f) {
        work->end -= 1.0f;
        if (work->end <= 0.0f) {
            work->flags |= GLOW_STOPS;
        }
    }
}

s32 Glow_IsOff(s32 x, s32 y, s32 z) {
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

static __inline__ void Glow_AddSprite(s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, s32 z,
                                      f32 *color, f32 s0, f32 t0, f32 s1, f32 t1, u64 tex0, s32 order,
                                      GlowDesc *desc) {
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
    Packet_Add(packet, order, desc->layer);
}

/*
 * `moveX` and `moveY` are inferred: only a 0 that is shifted, and so known to the compiler late, leaves the copies of
 * the corners that the original has. Emit_DrawSprite moves its picture by two values of that kind.
 */
void Glow_DrawSprite(EftTask *task, EmitVec color, f32 width, f32 height, u64 tex0) {
    VuMtx m;
    GlowWork *work = task->work;
    GlowDesc *desc = work->param.desc;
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
    s32 one = 0x1000;
    s32 moveX = 0;
    s32 moveY = 0;

    pos[0] = work->param.pos[0];
    pos[1] = work->param.pos[1];
    pos[2] = work->param.pos[2];
    pos[3] = 1.0f;
    func_00312F18(at, gCamera->toScreen, pos, 1);
    order = at[2] >> 8;
    w = width;
    h = height;
    scale = viewScale * one / at[3];
    w = w * scale >> 12;
    h = h * scale >> 12;
    if (w < 2 || h < 2) {
        return;
    }
    roll = work->roll;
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
    if (Glow_IsOff(x - ax, y - ay, z)) {
        return;
    }
    bx = cornerB[0];
    by = cornerB[1];
    if (Glow_IsOff(x + bx, y + by, z)) {
        return;
    }
    if (Glow_IsOff(x - bx, y - by, z)) {
        return;
    }
    if (Glow_IsOff(x + ax, y + ay, z)) {
        return;
    }
    if (work->flags & GLOW_ONE_VIEW) {
        z = SPRITE_Z_FRONT;
        at[2] = z;
    }
    Glow_AddSprite((x - ax) + (moveX << 4), (y - ay) + (moveY << 4), (x + bx) + (moveX << 4),
                   (y + by) + (moveY << 4), (x - bx) + (moveX << 4), (y - by) + (moveY << 4),
                   (x + ax) + (moveX << 4), (y + ay) + (moveY << 4), z, &color.x, work->uv[0],
                   work->uv[2], work->uv[1], work->uv[3], tex0, order, desc);
}

#define SET_VTX_COLOR(i) \
    { \
        packet->vtx[i].r = color[0]; \
        packet->vtx[i].g = color[1]; \
        packet->vtx[i].b = color[2]; \
        packet->vtx[i].a = color[3]; \
        packet->vtx[i].q = stq[i][2]; \
    }

#define SET_VTX_ST(i) \
    { \
        packet->vtx[i].s = stq[i][0]; \
        packet->vtx[i].t = stq[i][1]; \
    }

#define SET_VTX_POS(i) \
    { \
        packet->vtx[i].x = screen[i].x; \
        packet->vtx[i].y = screen[i].y; \
        packet->vtx[i].z = screen[i].z; \
        packet->vtx[i].f = 0xFF; \
    }

/* Stands in the world along its direction, turned to the camera around it. */
void Glow_DrawStanding(EftTask *task) {
    VuVec pos[4];
    GlowVec st[4];
    VuVec stq[4];
    VuVec eye;
    VuVec side;
    VuVec half;
    VuVec up;
    EmitPos screen[4];
    s32 color[4];
    GlowWork *work = task->work;
    GlowDesc *desc = work->param.desc;
    GlowPacket *packet;
    s32 isOff;
    s32 order;
    s32 i;

    Vec4_Copy(eye, gCamera->pos);
    Vec3_Sub(side, work->param.pos, eye);
    Vec3_Cross(side, work->param.dir, side);
    Vec3_Normalize(side, side);
    Vec3_Scale(half, side, work->width);
    Vec3_Add(pos[0], work->param.pos, half);
    Vec3_Sub(pos[1], work->param.pos, half);
    Vec3_Scale(up, work->param.dir, work->height);
    Vec3_Add(pos[2], pos[0], up);
    Vec3_Add(pos[3], pos[1], up);
    isOff = !Vu0Cur_ProjectPoints((s32 *)screen, pos, 4, 1);
    if (isOff) {
        return;
    }
    packet = (GlowPacket *)gPacketCur;
    gPacketCur += sizeof(GlowPacket);
    if (packet == NULL) {
        return;
    }
    packet->prim = 0x5C;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = 0xE400000000008001;
    packet->gifRegs = 0x42142142142160;
    for (i = 0; i < 4; i++) {
        f32 scale = 1.0f / screen[i].w;

        st[i].x = (i % 2) * work->colSize + work->uv[0];
        st[i].y = (i / 2) * work->rowSize + work->uv[2];
        st[i].z = 1.0f;
        st[i].w = 0.0f;
        Vec3_Scale(stq[i], &st[i].x, scale);
    }
    if (work->flags & GLOW_ONE_VIEW) {
        for (i = 0; i < 4; i++) {
            screen[i].z = SPRITE_Z_FRONT;
        }
    }
    order = (screen[0].z + screen[1].z + screen[2].z + screen[3].z) >> 10;
    Vec4_ToInt(color, work->color);
    SET_VTX_COLOR(0);
    SET_VTX_COLOR(1);
    SET_VTX_COLOR(2);
    SET_VTX_COLOR(3);
    SET_VTX_ST(0);
    SET_VTX_ST(1);
    SET_VTX_ST(2);
    SET_VTX_ST(3);
    SET_VTX_POS(0);
    SET_VTX_POS(1);
    SET_VTX_POS(2);
    SET_VTX_POS(3);
    packet->tex0 = work->tex0;
    Packet_Add(packet, order, desc->layer);
}

void Glow_Init(EftTask *task, void *arg) {
    GlowWork *work = task->work;
    GlowParam *param = arg;
    GlowDesc *desc = param->desc;
    f32 *color = param->color;

    memset(work, 0, sizeof(GlowWork));
    work->param = *param;
    work->flags |= GLOW_READY;
    if (param->time <= 0.0f) {
        work->flags |= GLOW_ENDLESS;
    } else {
        work->end = param->time * FRAMES;
    }
    work->width = desc->width;
    work->height = desc->height;
    work->pulse = 0.0f;
    work->pulseMax = desc->pulseTime * FRAMES;
    work->pulseGain = desc->scaleTo - desc->scaleFrom;
    Vec3_Copy(work->color, color);
    work->color[3] = 0.0f;
    work->alphaStep = color[3] / desc->fadeIn;
    Vec4_Set(work->uv, 0.0f, 1.0f, 0.0f, 1.0f);
    work->frameNum = desc->cols * desc->rows;
    if (work->frameNum > 1) {
        work->flags |= GLOW_FRAMES;
        work->colSize = 1.0f / desc->cols;
        work->rowSize = 1.0f / desc->rows;
    } else {
        work->rowSize = work->colSize = 1.0f;
    }
    Glow_UseTex(work, param->tex, param->texIdx, param->texIdx);
}

void Glow_Term(EftTask *task) {
    GlowWork *work = task->work;

    work->flags = 0;
}

void Glow_Update(EftTask *task) {
    GlowWork *work = task->work;

    if (!BtlScene_IsEffectStopped(work->param.side, work->kind)) {
        Glow_Step(work);
    }
    if (work->flags & GLOW_OVER) {
        EftTask_End(task);
    } else {
        Glow_SendTex(work, &work->param);
    }
}

void Glow_PostUpdate(EftTask *task) {
}

void Glow_Reset(EftTask *task) {
    EftTask_End(task);
}

void Glow_Draw(EftTask *task) {
    GlowWork *work = task->work;
    GlowDesc *desc = work->param.desc;

    if (BtlScene_IsEffectHidden(work->param.side, work->kind)) {
        return;
    }
    if ((work->flags & GLOW_ONE_VIEW) && !BtlScene_IsCharInView(work->param.side)) {
        return;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(gCamera->toScreen);
    switch (desc->shape) {
    case GLOW_SPRITE:
        Glow_DrawSprite(task, *(EmitVec *)work->color, work->width, work->height, work->tex0);
        break;
    case GLOW_STANDS:
        Glow_DrawStanding(task);
        break;
    }
    Vu0Cur_Pop();
}

void GlowMain_Init(EftTask *task, void *param) {
    gGlow = EftHeap_Alloc(EftHeap_GetCur(), sizeof(GlowMain));
    gGlow->num = 0;
    gGlowGroup = EftTask_MakeGroup(task, GLOW_MAX, sizeof(GlowWork));
}

void GlowMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gGlow);
    gGlow = NULL;
}

void GlowMain_Update(EftTask *task) {
}

void GlowMain_Reset(EftTask *task) {
}

EftTask *Glow_Create(GlowParam *param) {
    GlowParam copy = *param;

    return EftTask_Add(gGlowGroup, &gGlowClass, &copy);
}

s32 Glow_Stop(EftTask *task) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    work->flags |= GLOW_STOPS;
    return 1;
}

s32 Glow_End(EftTask *task) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    work->flags |= GLOW_OVER;
    return 1;
}

/* 0: it has ended. */
s32 Glow_IsReady(EftTask *task) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    return (work->flags & GLOW_READY) && work->flags;
}

s32 Glow_SetPos(EftTask *task, f32 *pos) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

s32 Glow_SetDir(EftTask *task, f32 *dir) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    Vec3_Normalize(work->param.dir, dir);
    work->param.dir[3] = 1.0f;
    return 1;
}

s32 Glow_SetSize(EftTask *task, f32 size) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    work->param.size = size;
    return 1;
}

s32 Glow_SetDelay(EftTask *task, f32 delay) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    work->delay = delay;
    return 1;
}

s32 Glow_SetRest(EftTask *task, f32 rest) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    work->rest = rest;
    return 1;
}

s32 Glow_SetTex(EftTask *task, EmitTexSet *tex, s32 image, s32 clut) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    Glow_UseTex(work, tex, image, clut);
    return 1;
}

/* Only on the half of the screen of its fighter, in front. */
s32 Glow_SetOneView(EftTask *task) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    work->flags |= GLOW_ONE_VIEW;
    return 1;
}

s32 Glow_SetKind(EftTask *task, s32 kind) {
    GlowWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Glow_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & GLOW_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}
