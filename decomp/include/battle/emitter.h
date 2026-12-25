#ifndef BATTLE_EMITTER_H
#define BATTLE_EMITTER_H

#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/vu0.h"

/* What the two kinds of emitters share (emitter.c, whirl.c). */

#define PART_MAX 150
#define EMIT_TASK_NUM 12
#define EMIT_FRAME_MAX 16
#define EMIT_TEX_MAX 16

#define PI 3.1415927f
#define TWO_PI 6.2831853f

/* Bits of a part. */
#define PART_GROWS_A 0x1
#define PART_USED 0x2
#define PART_GROWS_B 0x8
#define PART_FADES_IN 0x40
#define PART_FADES_OUT 0x80
#define PART_KEEPS_COLOR 0x100

/* Bits of an emitter. */
#define EMIT_READY 0x2
#define EMIT_STOPS 0x4 /* the rest time runs */
#define EMIT_ENDS 0x10 /* when the last part is gone */
#define EMIT_CLEAR 0x20
#define EMIT_ONE_VIEW 0x200 /* only where the fighter is in view, in front of everything */

/* Bits of the description. */
#define DESC_LINE 0x1
#define DESC_POINT 0x2
#define DESC_OUTWARD 0x8 /* the pictures look away from the point */
#define DESC_FLAT 0x10
#define DESC_LINE_QUAD 0x20
#define DESC_KEEP_COLOR 0x80
#define DESC_MAY_KEEP_COLOR 0x100
#define DESC_MIRROR 0x200
#define DESC_LAYER0 0x400
#define DESC_ANY_TURN 0x1000
#define DESC_ANY_FRAME 0x2000

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} __attribute__((aligned(16))) EmitVec;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} EmitCorner;

typedef struct {
    f32 width;
    f32 height;
} EmitSize;

typedef struct {
    VuMtx m;
} __attribute__((aligned(16))) EmitMtx;

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} EmitPos;

typedef struct {
    TexEntry entry[EMIT_TEX_MAX];
    s32 num;
    s32 isSent; /* a bit for each */
} EmitTexSet;

typedef struct {
    f32 from[4]; /* [3]: the alpha at its height */
    f32 fromRange[4];
    f32 to[4];
    f32 toRange[4];
} EmitColor; /* 0x40 */

/* Most values are a base and a range. Angles in half turns (guess). */
typedef struct {
    f32 tilt;
    f32 tiltRange;
    f32 angle; /* 0x8 */
    f32 angleRange;
    f32 around; /* 0x10 */
    f32 aroundMax;
    f32 turn; /* 0x18 */
    f32 turnRange;
    f32 yaw; /* 0x20: for each part */
    f32 pitchA;
    f32 pitchARange;
    f32 pitchB;
    f32 pitchBRange; /* 0x30 */
    f32 offsetX;
    f32 offsetY;
    f32 dist; /* 0x3C */
    f32 distRange;
    f32 distMin;
    f32 width[3]; /* 0x48: at the start, in between, at the end */
    f32 widthRange[3];
    f32 height[3]; /* 0x60 */
    f32 heightRange[3];
    f32 fadeInTo; /* 0x78: 0 to 1 */
    f32 fadeOutFrom;
    f32 growAt; /* 0x80: where the size in between is */
    f32 life;
    f32 lifeRange;
    f32 delay;
    f32 delayRange; /* 0x90 */
    f32 step; /* how many in a circle, or how far apart on a line */
    f32 shiftMin;
    f32 shiftMax;
    u8 rows; /* 0xA0: of the pictures in the file */
    u8 cols;
    u8 frameTime;
    s32 flags; /* 0xA4 */
} EmitDesc;

typedef struct EmitPart {
    VuVec pos;
    VuVec dir; /* 0x10 */
    VuVec color;
    VuVec colorStep; /* 0x30 */
    VuVec quad[4];
    f32 fadeIn; /* 0x80 */
    f32 fadeOut;
    f32 width;
    f32 height;
    f32 widthStepA; /* 0x90 */
    f32 widthStepB;
    f32 heightStepA;
    f32 heightStepB;
    f32 tilt; /* 0xA0 */
    f32 angle;
    f32 turn;
    f32 yaw;
    f32 age; /* 0xB0 */
    f32 delay;
    f32 life;
    u8 tex;
    u8 frame;
    u16 flags; /* 0xBE */
    struct EmitPart *next;
    struct EmitPart *prev;
} EmitPart; /* 0xD0 */

typedef struct {
    EmitDesc *desc;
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
} EmitParam; /* 0x60 */

typedef struct {
    f32 s;
    f32 t;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} SpriteVtx;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    SpriteVtx vtx[4];
    u64 unused;
} PacketSprite; /* 0x80 */

typedef struct {
    u8 unk0[0x100];
    VuMtx toScreen; /* 0x100 */
    u8 unk140[0xB0];
    VuVec pos; /* 0x1F0 */
    u8 unk200[0x24];
    f32 scale; /* 0x224 */
} EmitCamera;

extern EmitCamera *D_00387A34;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
u64 func_001F3918(TexEntry *entry, s32 a, s32 b);
u64 func_001F39D8(TexEntry *entry);
void func_0029D920(VuMtx mtx);
f32 func_0030D610(f32 x); /* arc sine */
void PolyVtx_DrawFixedZ(PolyVtx *poly, VuMtx mtx, TexEntry *tex, s32 layer, u32 depth);

#define PACKET_SPRITE_REGS 0xF42424242160 /* PRIM, TEX0, RGBAQ, then ST, XYZF2 of each corner */

#define COPY_VEC(out, in) \
    { \
        (out)[0] = (in)[0]; \
        (out)[1] = (in)[1]; \
        (out)[2] = (in)[2]; \
        (out)[3] = (in)[3]; \
    }

#define SET_COLOR(out, color) \
    { \
        (out)[0] = (color).x; \
        (out)[1] = (color).y; \
        (out)[2] = (color).z; \
        (out)[3] = (color).w; \
    }

#define ADD_REG(packet, regValue, regNum, z, layer) \
    { \
        void *start = gPacketCur; \
        u64 *gif; \
\
        gPacketCur += sizeof(PacketReg); \
        gif = (u64 *)start + 2; \
        packet = start; \
        packet->tag = PACKET_TAG(2); \
        gif[0] = PACKET_GIF_REG; \
        packet->gifRegs = 0xE; \
        packet->reg = regNum; \
        packet->value = regValue; \
        Packet_Add(start, z, layer); \
    }

static __inline__ void Emit_SetHead(PacketSprite *sprite, s8 ctx, u64 tex0) {
    u64 prim = ((s64)ctx << 9) | 0x40;

    sprite->tex0 = tex0;
    sprite->prim = prim | 0x14;
    sprite->tag = PACKET_TAG(7);
    sprite->gifTag = 0xC400000000008001;
    sprite->gifRegs = PACKET_SPRITE_REGS + (ctx << 4);
}

#endif
