#include "common.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Register writes, lines and rectangles as packets. `ctx`: 0 or 1, which of the two sets of settings of the graphics
 * chip. `list`, `layer`: where the packet goes.
 */

#define PRIM_ONE 1.0f
#define PRIM_PI 3.1415926f
#define PRIM_TWO_PI 6.2831853f
#define PRIM_X(x) (0x7000 + ((x) << 4))
#define PRIM_Y(y) (0x7200 + ((y) << 4))
#define PRIM_Z 0xFFFFFF
#define PRIM_GIF(num) (((u64)(num) << 60) | 0x400000000008001)
#define PRIM_GIF_AD(num) (0x1000000000008000 | (num))

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} PrimPos;

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
} PrimColor;

typedef struct {
    u16 u;
    u16 v;
    u32 pad;
    PrimPos pos;
} PrimUvVtx; /* 0x10 */

typedef struct {
    f32 s;
    f32 t;
    PrimPos pos;
} PrimStVtx; /* 0x10 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    u64 prim; /* 0x20 */
    PrimColor color;
    PrimPos pos[2]; /* 0x30 */
} PrimLine; /* 0x40 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    u64 prim; /* 0x20 */
    PrimColor colorA;
    PrimPos posA; /* 0x30 */
    PrimColor colorB;
    PrimPos posB; /* 0x40 */
    u64 pad;
} PrimLine2; /* 0x50 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    PrimColor color; /* 0x30 */
    PrimUvVtx vtx[2];
    u64 pad;
} PrimRect; /* 0x60 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    PrimColor color; /* 0x30 */
    PrimStVtx vtx[4];
    u64 pad;
} PrimQuad; /* 0x80 */

/* TEX1 of the graphics chip, but `l` has one bit at 15 instead of two at 19, as in the original. */
typedef struct {
    u64 lcm : 1;
    u64 pad1 : 1;
    u64 mxl : 3;
    u64 mmag : 1; /* 5 */
    u64 mmin : 3;
    u64 mtba : 1; /* 9 */
    u64 pad10 : 5;
    u64 l : 1;
    u64 pad16 : 16;
    u64 k : 12; /* 32 */
    u64 pad44 : 20;
} PrimTex1;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    union {
        u64 value; /* 0x20 */
        PrimTex1 tex1;
    } u;
    u64 reg;
} PrimReg; /* 0x30 */

typedef struct {
    u8 unk0[0x100];
    VuMtx toScreen;
    u8 unk140[0xE4];
    f32 dist; /* 0x224: from the eye to the screen */
} PrimCamera;

extern PacketLink *D_00387ADC;
extern PacketLink (*gPacketList)[2];
extern PrimCamera *D_00387A34;

s32 func_001F2A18(s32 x, s32 y, s32 z); /* 1: off the screen */
void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312730(f32 *out, s32 *in); /* and back */
void func_00312EC0(IVec4 *out, VuMtx mtx, VuVec *in, s32 num, s32 mode); /* sceVu0RotTransPersN (guess) */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

VuVec gPrimAspect = { 1.0f, 1.16666663f, 1.0f, 1.0f };

#define PRIM_ADD(link, packet) \
    (link)->next->next = (PacketLink *)(packet); \
    (link)->next = (PacketLink *)(packet)

static __inline__ u64 Prim_GetKind(s32 kind, s8 isBlended, s8 ctx) {
    return kind | (((s64)isBlended << 6) | ((s64)ctx << 9));
}

static __inline__ void Prim_AddList(void *packet, s32 list, s32 layer) {
    PacketLink *link = &gPacketList[list][layer];

    PRIM_ADD(link, packet);
}

static __inline__ void Prim_AddFirst(void *packet) {
    PacketLink *link = D_00387ADC;

    PRIM_ADD(link, packet);
}

void Prim_SetFilter(s32 isSmooth, s32 list, s8 ctx, s32 layer) {
    PrimReg *cur = (PrimReg *)gPacketCur;
    PrimReg *packet = cur++;

    gPacketCur = (u8 *)cur;
    packet->tag = PACKET_TAG(2);
    packet->gifTag = PRIM_GIF_AD(1);
    packet->gifRegs = 0xE;
    packet->reg = GS_TEX1_1 + ctx;
    packet->u.value = (u64)(isSmooth & 1) << 5;
    Prim_AddList(packet, list, layer);
}

void Prim_SetTex0(s8 ctx, u64 *tex0) {
    PrimReg *cur = (PrimReg *)gPacketCur;
    PrimReg *packet = cur++;

    gPacketCur = (u8 *)cur;
    if (packet != NULL) {
        packet->reg = GS_TEX0_1 + ctx;
        packet->tag = PACKET_TAG(2);
        packet->gifTag = PRIM_GIF_AD(1);
        packet->gifRegs = 0xE;
        packet->u.value = *tex0;
        Prim_AddFirst(packet);
    }
}

void Prim_SetTex0Fields(u64 tbp, u64 tbw, u64 psm, u64 tw, u64 th, u64 tcc, u64 tfx, u64 cbp, u64 cpsm, u64 csm,
                        u64 csa, u64 cld, u64 ctx) {
    PrimReg *cur = (PrimReg *)gPacketCur;
    PrimReg *packet = cur++;

    gPacketCur = (u8 *)cur;
    if (packet != NULL) {
        packet->tag = PACKET_TAG(2);
        packet->gifTag = PRIM_GIF_AD(1);
        packet->gifRegs = 0xE;
        packet->u.value = tbp | (tbw << 14) | (psm << 20) | (tw << 26) | (th << 30) | (tcc << 34) | (tfx << 35) |
                          (cbp << 37) | (cpsm << 51) | (csm << 55) | (csa << 56) | (cld << 61);
        packet->reg = GS_TEX0_1 + (s8)ctx;
        Prim_AddFirst(packet);
    }
}

void Prim_SetTex1Fields(u32 lcm, u32 mxl, u32 mmag, u32 mmin, u32 mtba, u32 l, u32 k, s32 ctx) {
    PrimReg *cur = (PrimReg *)gPacketCur;
    PrimReg *packet = cur++;

    gPacketCur = (u8 *)cur;
    if (packet != NULL) {
        packet->tag = PACKET_TAG(2);
        packet->gifTag = PRIM_GIF_AD(1);
        packet->gifRegs = 0xE;
        packet->reg = GS_TEX1_1 + (s8)ctx;
        packet->u.tex1.lcm = lcm;
        packet->u.tex1.mxl = mxl;
        packet->u.tex1.mmag = mmag;
        packet->u.tex1.mmin = mmin;
        packet->u.tex1.mtba = mtba;
        packet->u.tex1.l = l;
        packet->u.tex1.k = k;
        Prim_AddFirst(packet);
    }
}

typedef struct {
    u64 value;
    u64 reg;
} PrimRegValue;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    PrimRegValue reg[4]; /* 0x20 */
} PrimReg4; /* 0x60 */

#define BLEND_NORMAL 0
#define BLEND_ADD 1
#define BLEND_SUB 2

#define TEXA_NORMAL 0x7F0000807F

/* How what follows is mixed with the picture. */
void Prim_SetBlend(s32 ctx, u32 mode) {
    PrimReg4 *packet = (PrimReg4 *)gPacketCur;

    gPacketCur += sizeof(PrimReg4);
    ctx = ctx != 0;
    if (packet != NULL) {
        packet->tag = PACKET_TAG(5);
        packet->gifTag = PRIM_GIF_AD(4);
        packet->gifRegs = 0xE;
        packet->reg[0].reg = GS_ALPHA_1 + ctx;
        packet->reg[1].reg = 0x49;
        packet->reg[2].reg = 0x3B;
        packet->reg[3].reg = GS_FBA_1 + ctx;
        switch (mode) {
        case BLEND_NORMAL:
            packet->reg[0].value = 0x44;
            break;
        case BLEND_ADD:
            packet->reg[0].value = 0x48;
            break;
        case BLEND_SUB:
            packet->reg[0].value = 0x42;
            break;
        }
        packet->reg[1].value = 0;
        packet->reg[2].value = TEXA_NORMAL;
        packet->reg[3].value = 0;
        Prim_AddFirst(packet);
    }
}

/* The registers of `layer` and `list * 2` are exchanged, all else is equal. */
#ifdef NON_MATCHING
void Prim_SetBlendList(s32 list, s32 ctx, s32 layer, u32 mode) {
    s32 idx = list * 2;
    PrimReg4 *packet = (PrimReg4 *)gPacketCur;

    gPacketCur += sizeof(PrimReg4);
    ctx = ctx != 0;
    if (packet != NULL) {
        packet->reg[0].reg = GS_ALPHA_1 + ctx;
        packet->reg[3].reg = GS_FBA_1 + ctx;
        packet->tag = PACKET_TAG(5);
        packet->gifTag = PRIM_GIF_AD(4);
        packet->gifRegs = 0xE;
        packet->reg[1].reg = 0x49;
        packet->reg[2].reg = 0x3B;
        switch (mode) {
        case BLEND_NORMAL:
            packet->reg[0].value = 0x44;
            break;
        case BLEND_ADD:
            packet->reg[0].value = 0x48;
            break;
        case BLEND_SUB:
            packet->reg[0].value = 0x42;
            break;
        }
        packet->reg[1].value = 0;
        packet->reg[2].value = TEXA_NORMAL;
        packet->reg[3].value = 0;
        {
            PacketLink *link = (PacketLink *)((layer + idx) * 8 + (u32)gPacketList);

            PRIM_ADD(link, packet);
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/eft_prim", Prim_SetBlendList);
#endif

#define PRIM_SET_COLOR(color, red, green, blue, alpha) \
    (color).r = (red); \
    (color).g = (green); \
    (color).b = (blue); \
    (color).a = (alpha); \
    (color).q = PRIM_ONE

#define PRIM_SET_POS(pos, valueX, valueY, valueZ) \
    (pos).x = (valueX); \
    (pos).y = (valueY); \
    (pos).z = (valueZ); \
    (pos).f = 0xFF

/* A line on the screen; mixed when its alpha is below 0x80. */
void Prim_DrawLine(u8 r, u8 g, u8 b, u8 a, s32 x0, s32 y0, s32 x1, s32 y1, s32 list, s32 unused, s32 ctx, s32 layer) {
    PrimLine *cur = (PrimLine *)gPacketCur;
    PrimLine *packet = cur++;
    u8 isOpaque = a & 0x80;

    gPacketCur = (u8 *)cur;
    if (packet != NULL) {
        packet->prim = Prim_GetKind(1, !isOpaque, ctx);
        packet->tag = PACKET_TAG(3);
        packet->gifTag = PRIM_GIF(4);
        packet->gifRegs = 0x4410;
        PRIM_SET_COLOR(packet->color, r, g, b, a);
        PRIM_SET_POS(packet->pos[0], PRIM_X(x0), PRIM_Y(y0), PRIM_Z);
        PRIM_SET_POS(packet->pos[1], PRIM_X(x1), PRIM_Y(y1), PRIM_Z);
        Prim_AddList(packet, list, layer);
    }
}

/* A picture on the screen; the texture coordinates count pixels. */
void Prim_DrawRect(u8 r, u8 g, u8 b, u8 a, s32 x, s32 y, s32 list, s32 width, s32 height, s32 u, s32 v, s32 texWidth,
                   s32 texHeight, s32 ctx, s32 layer, TexEntry *tex) {
    PrimRect *cur = (PrimRect *)gPacketCur;
    PrimRect *packet = cur++;

    gPacketCur = (u8 *)cur;
    packet->prim = Prim_GetKind(0x116, 1, ctx);
    packet->tag = PACKET_TAG(5);
    packet->gifTag = PRIM_GIF(8);
    packet->gifRegs = (u64)0xF4343160 + ((s8)ctx << 4);
    PRIM_SET_COLOR(packet->color, r, g, b, a);
    packet->vtx[0].u = u << 4;
    packet->vtx[0].v = v << 4;
    packet->vtx[1].u = (u + texWidth) << 4;
    packet->vtx[1].v = (v + texHeight) << 4;
    PRIM_SET_POS(packet->vtx[0].pos, PRIM_X(x), PRIM_Y(y), PRIM_Z);
    PRIM_SET_POS(packet->vtx[1].pos, PRIM_X(x + width), PRIM_Y(y + height), PRIM_Z);
    packet->tex0 = tex->tex0;
    Prim_AddList(packet, list, layer);
}

/* `flip`: 1: left and right, 2: top and bottom, 3: both. */
void Prim_DrawRectFlip(u8 r, u8 g, u8 b, u8 a, s32 x, s32 y, s32 list, s32 width, s32 height, s32 u, s32 v,
                       s32 texWidth, s32 texHeight, s32 ctx, s32 layer, TexEntry *tex, u32 flip) {
    PrimRect *cur;
    PrimRect *packet;
    s32 x0 = 0;
    s32 x1 = 0;
    s32 y0 = 0;
    s32 y1 = 0;

    switch (flip) {
    case 0:
        x0 = x;
        y0 = y;
        x1 = x0 + width;
        y1 = y0 + height;
        break;
    case 1:
        x0 = x + width;
        y0 = y;
        x1 = x;
        y1 = y0 + height;
        break;
    case 2:
        x0 = x;
        y0 = y + height;
        x1 = x0 + width;
        y1 = y;
        break;
    case 3:
        x0 = x + width;
        x1 = x;
        y0 = y + height;
        y1 = y;
        break;
    }
    cur = (PrimRect *)gPacketCur;
    packet = cur++;
    gPacketCur = (u8 *)cur;
    packet->tex0 = tex->tex0;
    packet->prim = Prim_GetKind(0x116, 1, ctx);
    packet->tag = PACKET_TAG(5);
    packet->gifTag = PRIM_GIF(8);
    packet->gifRegs = (u64)0xF4343160 + ((s8)ctx << 4);
    PRIM_SET_COLOR(packet->color, r, g, b, a);
    packet->vtx[0].u = u << 4;
    packet->vtx[0].v = v << 4;
    packet->vtx[1].u = (u + texWidth) << 4;
    packet->vtx[1].v = (v + texHeight) << 4;
    PRIM_SET_POS(packet->vtx[0].pos, PRIM_X(x0), PRIM_Y(y0), PRIM_Z);
    PRIM_SET_POS(packet->vtx[1].pos, PRIM_X(x1), PRIM_Y(y1), PRIM_Z);
    Prim_AddList(packet, list, layer);
}

/* Around its middle; the unit of `scale` is 1 / 4096. */
void Prim_DrawRectScaled(u8 r, u8 g, u8 b, u8 a, s32 x, s32 y, s32 list, u32 width, u32 height, s32 u, s32 v,
                         s32 texWidth, s32 texHeight, s32 ctx, s32 layer, TexEntry *tex, u32 scale) {
    PrimRect *cur = (PrimRect *)gPacketCur;
    PrimRect *packet = cur++;

    gPacketCur = (u8 *)cur;
    width = width * scale >> 13;
    height = height * scale >> 13;
    packet->tex0 = tex->tex0;
    packet->prim = Prim_GetKind(0x116, 1, ctx);
    packet->tag = PACKET_TAG(5);
    packet->gifTag = PRIM_GIF(8);
    packet->gifRegs = (u64)0xF4343160 + ((s8)ctx << 4);
    PRIM_SET_COLOR(packet->color, r, g, b, a);
    packet->vtx[0].u = u << 4;
    packet->vtx[0].v = v << 4;
    packet->vtx[1].u = (u + texWidth) << 4;
    packet->vtx[1].v = (v + texHeight) << 4;
    PRIM_SET_POS(packet->vtx[0].pos, PRIM_X(x - width), PRIM_Y(y - height), PRIM_Z);
    PRIM_SET_POS(packet->vtx[1].pos, PRIM_X(x + width), PRIM_Y(y + height), PRIM_Z);
    Prim_AddList(packet, list, layer);
}

/* Around its middle, turned; `width` and `height` are halves (guess). */
void Prim_DrawRectTurned(u8 r, u8 g, u8 b, u8 a, s32 x, s32 y, s32 list, s32 width, s32 height, s32 unused, f32 s,
                         f32 t, f32 texWidth, f32 texHeight, f32 scale, f32 angle, s32 ctx, s32 layer, TexEntry *tex) {
    IVec4 cornerA;
    IVec4 cornerB;
    VuVec vecA;
    VuVec vecB;
    VuMtx turn;
    PrimQuad *cur;
    PrimQuad *packet;
    f32 sEnd;
    f32 tEnd;

    if (angle > PRIM_PI) {
        angle -= PRIM_TWO_PI;
    } else if (angle < -PRIM_PI) {
        angle += PRIM_TWO_PI;
    }
    sEnd = s + texWidth;
    tEnd = t + texHeight;
    cornerA[0] = width;
    cornerA[1] = height;
    cornerA[2] = 0;
    cornerA[3] = 1;
    cornerB[0] = -width;
    cornerB[1] = height;
    cornerB[2] = 0;
    cornerB[3] = 1;
    func_00312730(vecA, cornerA);
    func_00312730(vecB, cornerB);
    sceVu0UnitMatrix(turn);
    sceVu0RotMatrixZ(turn, turn, angle);
    sceVu0ScaleVector(vecA, vecA, scale);
    sceVu0ScaleVector(vecB, vecB, scale);
    sceVu0ApplyMatrix(vecA, turn, vecA);
    sceVu0ApplyMatrix(vecB, turn, vecB);
    func_00312668(vecA, vecA, gPrimAspect);
    func_00312668(vecB, vecB, gPrimAspect);
    func_00312710(cornerA, vecA);
    func_00312710(cornerB, vecB);
    cur = (PrimQuad *)gPacketCur;
    packet = cur++;
    gPacketCur = (u8 *)cur;
    packet->tex0 = tex->tex0;
    packet->prim = Prim_GetKind(0x14, 1, ctx);
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PRIM_GIF(12);
    packet->gifRegs = 0xF42424242160 + ((s8)ctx << 4);
    PRIM_SET_COLOR(packet->color, r, g, b, a);
    packet->vtx[0].s = s;
    packet->vtx[0].t = t;
    packet->vtx[1].s = s;
    packet->vtx[1].t = tEnd;
    packet->vtx[2].s = sEnd;
    packet->vtx[2].t = t;
    packet->vtx[3].s = sEnd;
    packet->vtx[3].t = tEnd;
    PRIM_SET_POS(packet->vtx[0].pos, PRIM_X(x - cornerA[0]), PRIM_Y(y - cornerA[1]), PRIM_Z);
    PRIM_SET_POS(packet->vtx[1].pos, PRIM_X(x + cornerB[0]), PRIM_Y(y + cornerB[1]), PRIM_Z);
    PRIM_SET_POS(packet->vtx[2].pos, PRIM_X(x - cornerB[0]), PRIM_Y(y - cornerB[1]), PRIM_Z);
    PRIM_SET_POS(packet->vtx[3].pos, PRIM_X(x + cornerA[0]), PRIM_Y(y + cornerA[1]), PRIM_Z);
    Prim_AddList(packet, list, layer);
}

/* A line in the scene, with a colour for each end. */
void Prim_DrawSceneLine(u8 r0, u8 g0, u8 b0, u8 a0, u8 r1, u8 g1, u8 b1, u8 a1, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1,
                        f32 z1, s32 unused, s32 ctx, s32 layer) {
    VuVec pos[2];
    IVec4 screen[2];
    PrimLine2 *packet;
    s32 z;

    pos[0][0] = x0;
    pos[0][1] = y0;
    pos[0][2] = z0;
    pos[0][3] = 1.0f;
    pos[1][0] = x1;
    pos[1][1] = y1;
    pos[1][2] = z1;
    pos[1][3] = 1.0f;
    func_00312EC0(screen, D_00387A34->toScreen, pos, 2, 1);
    if (func_001F2A18(screen[0][0], screen[0][1], screen[0][2])) {
        return;
    }
    if (func_001F2A18(screen[1][0], screen[1][1], screen[1][2])) {
        return;
    }
    z = (screen[0][2] + screen[1][2]) >> 9;
    if (z < 0 || z >= ORDER_NUM) {
        return;
    }
    packet = (PrimLine2 *)gPacketCur;
    gPacketCur += sizeof(PrimLine2);
    if (packet != NULL) {
        packet->prim = Prim_GetKind(9, 1, ctx);
        packet->tag = PACKET_TAG(4);
        packet->gifTag = PRIM_GIF(6);
        packet->gifRegs = 0xF41410;
        PRIM_SET_COLOR(packet->colorA, r0, g0, b0, a0);
        PRIM_SET_COLOR(packet->colorB, r1, g1, b1, a1);
        PRIM_SET_POS(packet->posA, screen[0][0], screen[0][1], screen[0][2]);
        PRIM_SET_POS(packet->posB, screen[1][0], screen[1][1], screen[1][2]);
        Packet_Add(packet, z, layer);
    }
}

/* A picture in the scene that keeps its angle to the screen. */
void Prim_DrawSceneRect(f32 x, f32 y, f32 z, s32 r, s32 g, s32 b, s32 a, u32 width, u32 height, s32 u, s32 v,
                        s32 texWidth, s32 texHeight, s32 ctx, s32 layer, TexEntry *tex) {
    IVec4 screen;
    VuVec pos;
    PrimRect *packet;
    f32 dist = D_00387A34->dist;
    u32 scale;

    if (width == 0 || height == 0) {
        return;
    }
    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    pos[3] = 1.0f;
    func_00312F18(screen, D_00387A34->toScreen, pos, 1);
    scale = dist * 4096.0f / screen[3];
    width = width * scale >> 12;
    height = height * scale >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    if (func_001F2A18(screen[0] - width, screen[1] - height, screen[2])) {
        return;
    }
    if (func_001F2A18(screen[0] - width, screen[1] + height, screen[2])) {
        return;
    }
    if (func_001F2A18(screen[0] + width, screen[1] + height, screen[2])) {
        return;
    }
    if (func_001F2A18(screen[0] + width, screen[1] - height, screen[2])) {
        return;
    }
    packet = (PrimRect *)gPacketCur;
    gPacketCur += sizeof(PrimRect);
    packet->tex0 = tex->tex0;
    packet->prim = Prim_GetKind(0x116, 1, ctx);
    packet->tag = PACKET_TAG(5);
    packet->gifTag = PRIM_GIF(8);
    packet->gifRegs = (u64)0xF4343160 + ((s8)ctx << 4);
    PRIM_SET_COLOR(packet->color, r, g, b, a);
    packet->vtx[0].u = u << 4;
    packet->vtx[0].v = v << 4;
    packet->vtx[1].u = (u + texWidth) << 4;
    packet->vtx[1].v = (v + texHeight) << 4;
    PRIM_SET_POS(packet->vtx[0].pos, screen[0] - width, screen[1] - height, screen[2]);
    PRIM_SET_POS(packet->vtx[1].pos, screen[0] + width, screen[1] + height, screen[2]);
    Packet_Add(packet, screen[2] >> 8, layer);
}
