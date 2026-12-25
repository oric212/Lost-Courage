#include "common.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Register writes, lines and rectangles as packets. `ctx`: 0 or 1, which of the two sets of settings of the graphics
 * chip. `list`, `layer`: where the packet goes. The unit of `scale` is 1 / 4096.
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
    u8 unk140[0xB0];
    VuVec pos; /* 0x1F0 */
    u8 unk200[0x24];
    f32 dist; /* 0x224: from the eye to the screen */
} PrimCamera;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} PrimCorner;

extern PacketLink *D_00387ADC;
extern PacketLink (*gPacketList)[2];
extern PrimCamera *D_00387A34;

s32 Prim_IsOffScreen(s32 x, s32 y, s32 z); /* 1: off the screen */
s32 Prim_MakeFacingMtxSce(VuMtx out, f32 *dir, f32 angle);
s32 Prim_MakeFacingMtx(VuMtx out, f32 *dir, f32 angle);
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
    if (Prim_IsOffScreen(screen[0][0], screen[0][1], screen[0][2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[1][0], screen[1][1], screen[1][2])) {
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
    if (Prim_IsOffScreen(screen[0] - width, screen[1] - height, screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] - width, screen[1] + height, screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] + width, screen[1] + height, screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] + width, screen[1] - height, screen[2])) {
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

/* All before the corners' positions. */
#define PRIM_SET_QUAD(packet, tex0Value, ctx, r, g, b, a, s0, t0, s1, t1) \
    (packet)->tex0 = (tex0Value); \
    (packet)->prim = Prim_GetKind(0x14, 1, ctx); \
    (packet)->tag = PACKET_TAG(7); \
    (packet)->gifTag = PRIM_GIF(12); \
    (packet)->gifRegs = 0xF42424242160 + ((s8)(ctx) << 4); \
    PRIM_SET_COLOR((packet)->color, r, g, b, a); \
    (packet)->vtx[0].s = (s0); \
    (packet)->vtx[0].t = (t0); \
    (packet)->vtx[1].s = (s0); \
    (packet)->vtx[1].t = (t1); \
    (packet)->vtx[2].s = (s1); \
    (packet)->vtx[2].t = (t0); \
    (packet)->vtx[3].s = (s1); \
    (packet)->vtx[3].t = (t1)

#define PRIM_WRAP_ANGLE(angle) \
    if (angle > PRIM_PI) { \
        angle -= PRIM_TWO_PI; \
    } else if (angle < -PRIM_PI) { \
        angle += PRIM_TWO_PI; \
    }

/* TEX0 with the palette `clut` places behind the picture's own. */
#define PRIM_TEX0_CLUT(tex, clut) ((tex)->tex0 + ((u64)((tex)->image->clutBlocks * (clut)) << 37))

/* A picture in the scene that looks at the camera. */
void Prim_DrawFacing(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, f32 s0, f32 t0, f32 s1, f32 t1,
                   s32 unused, u32 scale, s32 ctx, f32 angle, s32 layer, TexEntry *tex) {
    IVec4 screen[4];
    PrimCorner corner[4];
    VuVec pos;
    VuVec dir;
    VuMtx mtx;
    PrimQuad *packet;
    f32 halfW;
    f32 halfH;
    s32 i;

    PRIM_WRAP_ANGLE(angle);
    halfW = (width * scale >> 12) * 0.0625f;
    halfH = (height * scale >> 12) * 0.0625f;
    Vec4_Set(pos, x, y, z, 1.0f);
    Vec4_Sub(dir, D_00387A34->pos, pos);
    Vec3_Normalize(dir, dir);
    Prim_MakeFacingMtx(mtx, dir, angle);
    Vec4_Set(&corner[0].x, -halfW, -halfH, 0.0f, 1.0f);
    Vec4_Set(&corner[1].x, halfW, -halfH, 0.0f, 1.0f);
    Vec4_Set(&corner[2].x, -halfW, halfH, 0.0f, 1.0f);
    Vec4_Set(&corner[3].x, halfW, halfH, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(&corner[i].x, mtx, &corner[i].x);
        Vec3_Add(&corner[i].x, &corner[i].x, pos);
        corner[i].w = 1.0f;
    }
    Mtx_ProjectPoints(screen[0], D_00387A34->toScreen, (VuVec *)corner, 4, 1);
    if (Prim_IsOffScreen(screen[0][0], screen[0][1], screen[0][2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[1][0], screen[1][1], screen[1][2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[2][0], screen[2][1], screen[2][2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[3][0], screen[3][1], screen[3][2])) {
        return;
    }
    packet = (PrimQuad *)gPacketCur;
    gPacketCur += sizeof(PrimQuad);
    screen[0][2] = (screen[0][2] >> 8) << 8;
    PRIM_SET_QUAD(packet, tex->tex0, ctx, r, g, b, a, s0, t0, s1, t1);
    PRIM_SET_POS(packet->vtx[0].pos, screen[0][0], screen[0][1], screen[0][2]);
    PRIM_SET_POS(packet->vtx[1].pos, screen[2][0], screen[2][1], screen[0][2]);
    PRIM_SET_POS(packet->vtx[2].pos, screen[1][0], screen[1][1], screen[0][2]);
    PRIM_SET_POS(packet->vtx[3].pos, screen[3][0], screen[3][1], screen[0][2]);
    Packet_Add(packet, screen[0][2] >> 8, layer);
}

/* The corners around the middle on the screen, turned; leaves the function when one is off the screen. */
#define PRIM_TURN_CORNERS() \
    PRIM_WRAP_ANGLE(angle); \
    cornerA[0] = width; \
    cornerA[1] = height; \
    cornerA[2] = 0; \
    cornerA[3] = 1; \
    cornerB[0] = -width; \
    cornerB[1] = height; \
    cornerB[2] = 0; \
    cornerB[3] = 1; \
    func_00312730(vecA, cornerA); \
    func_00312730(vecB, cornerB); \
    sceVu0UnitMatrix(turn); \
    sceVu0RotMatrixZ(turn, turn, angle); \
    sceVu0ApplyMatrix(vecA, turn, vecA); \
    sceVu0ApplyMatrix(vecB, turn, vecB); \
    func_00312668(vecA, vecA, aspect); \
    func_00312668(vecB, vecB, aspect); \
    func_00312710(cornerA, vecA); \
    func_00312710(cornerB, vecB); \
    if (Prim_IsOffScreen(screen[0] - cornerA[0], screen[1] - cornerA[1], screen[2])) { \
        return; \
    } \
    if (Prim_IsOffScreen(screen[0] + cornerB[0], screen[1] + cornerB[1], screen[2])) { \
        return; \
    } \
    if (Prim_IsOffScreen(screen[0] - cornerB[0], screen[1] - cornerB[1], screen[2])) { \
        return; \
    } \
    if (Prim_IsOffScreen(screen[0] + cornerA[0], screen[1] + cornerA[1], screen[2])) { \
        return; \
    }

#define PRIM_SET_TURNED(packet) \
    PRIM_SET_POS((packet)->vtx[0].pos, screen[0] - cornerA[0], screen[1] - cornerA[1], screen[2]); \
    PRIM_SET_POS((packet)->vtx[1].pos, screen[0] + cornerB[0], screen[1] + cornerB[1], screen[2]); \
    PRIM_SET_POS((packet)->vtx[2].pos, screen[0] - cornerB[0], screen[1] - cornerB[1], screen[2]); \
    PRIM_SET_POS((packet)->vtx[3].pos, screen[0] + cornerA[0], screen[1] + cornerA[1], screen[2])

/* As above, but turned on the screen; `order`: its place in the order of depth. */
void Prim_DrawTurnedOrder(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, s32 unused, f32 s0,
                          f32 t0, f32 s1, f32 t1, u32 scale, f32 angle, s32 ctx, s32 layer, TexEntry *tex, s32 order) {
    static VuVec aspect = { 1.0f, 1.16666663f, 1.0f, 1.0f };
    IVec4 screen;
    IVec4 cornerA;
    IVec4 cornerB;
    VuVec pos;
    VuVec vecA;
    VuVec vecB;
    VuMtx turn;
    PrimQuad *packet;
    f32 dist = D_00387A34->dist;
    u32 rate;

    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    pos[3] = 1.0f;
    func_00312F18(screen, D_00387A34->toScreen, pos, 1);
    rate = scale * dist / screen[3];
    width = width * rate >> 12;
    height = height * rate >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    PRIM_TURN_CORNERS();
    packet = (PrimQuad *)gPacketCur;
    gPacketCur += sizeof(PrimQuad);
    screen[2] = (screen[2] >> 8) << 8;
    PRIM_SET_QUAD(packet, tex->tex0, ctx, r, g, b, a, s0, t0, s1, t1);
    PRIM_SET_TURNED(packet);
    Packet_Add(packet, order, layer);
}

/* Moved by `offsetX` and `offsetY` from the point around which it turns. */
void Prim_DrawTurnedOffset(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, f32 s0, f32 t0, f32 s1, f32 t1, f32 angle, s32 offsetX,
                   s32 offsetY, u32 width, u32 height, s32 unused, u32 scale, s32 ctx, s32 layer, TexEntry *tex) {
    static VuVec aspect = { 1.0f, 1.16666663f, 1.0f, 1.0f };
    IVec4 screen;
    IVec4 corner[4];
    VuVec pos;
    VuVec vec[4];
    VuMtx turn;
    PrimQuad *packet;
    f32 dist = D_00387A34->dist;
    u32 rate;
    s32 midX;
    s32 midY;
    s32 i;

    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    pos[3] = 1.0f;
    func_00312F18(screen, D_00387A34->toScreen, pos, 1);
    rate = scale * dist / screen[3];
    width = width * rate >> 12;
    height = height * rate >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    PRIM_WRAP_ANGLE(angle);
    sceVu0UnitMatrix(turn);
    sceVu0RotMatrixZ(turn, turn, angle);
    if (offsetX >= 0) {
        midX = offsetX * rate >> 12;
    } else {
        midX = -(-offsetX * rate >> 12);
    }
    if (offsetY >= 0) {
        midY = offsetY * rate >> 12;
    } else {
        midY = -(-offsetY * rate >> 12);
    }
    corner[0][0] = midX - width;
    corner[0][1] = midY - height;
    corner[0][2] = 0;
    corner[0][3] = 1;
    corner[1][0] = midX - width;
    corner[1][1] = height + midY;
    corner[1][2] = 0;
    corner[1][3] = 1;
    corner[2][0] = width + midX;
    corner[2][1] = midY - height;
    corner[2][2] = 0;
    corner[2][3] = 1;
    corner[3][0] = width + midX;
    corner[3][1] = height + midY;
    corner[3][2] = 0;
    corner[3][3] = 1;
    for (i = 0; i < 4; i++) {
        func_00312730(vec[i], corner[i]);
        sceVu0ApplyMatrix(vec[i], turn, vec[i]);
        func_00312668(vec[i], vec[i], aspect);
        func_00312710(corner[i], vec[i]);
    }
    if (Prim_IsOffScreen(screen[0] + corner[0][0], screen[1] + corner[0][1], screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] + corner[1][0], screen[1] + corner[1][1], screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] + corner[2][0], screen[1] + corner[2][1], screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] + corner[3][0], screen[1] + corner[3][1], screen[2])) {
        return;
    }
    packet = (PrimQuad *)gPacketCur;
    gPacketCur += sizeof(PrimQuad);
    screen[2] = (screen[2] >> 8) << 8;
    PRIM_SET_QUAD(packet, tex->tex0, ctx, r, g, b, a, s0, t0, s1, t1);
    PRIM_SET_POS(packet->vtx[0].pos, screen[0] + corner[0][0], screen[1] + corner[0][1], screen[2]);
    PRIM_SET_POS(packet->vtx[1].pos, screen[0] + corner[1][0], screen[1] + corner[1][1], screen[2]);
    PRIM_SET_POS(packet->vtx[2].pos, screen[0] + corner[2][0], screen[1] + corner[2][1], screen[2]);
    PRIM_SET_POS(packet->vtx[3].pos, screen[0] + corner[3][0], screen[1] + corner[3][1], screen[2]);
    Packet_Add(packet, screen[2] >> 8, layer);
}

/* Prim_DrawSceneRect with another palette of the picture. */
void Prim_DrawSceneRectClut(f32 x, f32 y, f32 z, s32 r, s32 g, s32 b, s32 a, u32 width, u32 height, s32 u, s32 v,
                            s32 texWidth, s32 texHeight, s32 ctx, s32 layer, s32 clut, TexEntry *tex) {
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
    if (Prim_IsOffScreen(screen[0] - width, screen[1] - height, screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] - width, screen[1] + height, screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] + width, screen[1] + height, screen[2])) {
        return;
    }
    if (Prim_IsOffScreen(screen[0] + width, screen[1] - height, screen[2])) {
        return;
    }
    packet = (PrimRect *)gPacketCur;
    gPacketCur += sizeof(PrimRect);
    packet->tex0 = PRIM_TEX0_CLUT(tex, clut);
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

/* Prim_DrawTurnedOrder with another palette, at the place of its own depth. */
void Prim_DrawTurnedClut(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, s32 unused, f32 s0,
                         f32 t0, f32 s1, f32 t1, u32 scale, f32 angle, s32 ctx, s32 layer, s32 clut, TexEntry *tex) {
    static VuVec aspect = { 1.0f, 1.16666663f, 1.0f, 1.0f };
    IVec4 screen;
    IVec4 cornerA;
    IVec4 cornerB;
    VuVec pos;
    VuVec vecA;
    VuVec vecB;
    VuMtx turn;
    PrimQuad *packet;
    f32 dist = D_00387A34->dist;
    u32 rate;

    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    pos[3] = 1.0f;
    func_00312F18(screen, D_00387A34->toScreen, pos, 1);
    rate = scale * dist / screen[3];
    width = width * rate >> 12;
    height = height * rate >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    PRIM_TURN_CORNERS();
    packet = (PrimQuad *)gPacketCur;
    gPacketCur += sizeof(PrimQuad);
    screen[2] = (screen[2] >> 8) << 8;
    PRIM_SET_QUAD(packet, PRIM_TEX0_CLUT(tex, clut), ctx, r, g, b, a, s0, t0, s1, t1);
    PRIM_SET_TURNED(packet);
    Packet_Add(packet, screen[2] >> 8, layer);
}

/* Prim_DrawTurnedOrder with another palette. */
void Prim_DrawTurnedClutOrder(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, s32 unused, f32 s0,
                              f32 t0, f32 s1, f32 t1, u32 scale, f32 angle, s32 ctx, s32 layer, s32 clut,
                              TexEntry *tex, s32 order) {
    static VuVec aspect = { 1.0f, 1.16666663f, 1.0f, 1.0f };
    IVec4 screen;
    IVec4 cornerA;
    IVec4 cornerB;
    VuVec pos;
    VuVec vecA;
    VuVec vecB;
    VuMtx turn;
    PrimQuad *packet;
    f32 dist = D_00387A34->dist;
    u32 rate;

    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    pos[3] = 1.0f;
    func_00312F18(screen, D_00387A34->toScreen, pos, 1);
    rate = scale * dist / screen[3];
    width = width * rate >> 12;
    height = height * rate >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    PRIM_TURN_CORNERS();
    packet = (PrimQuad *)gPacketCur;
    gPacketCur += sizeof(PrimQuad);
    screen[2] = (screen[2] >> 8) << 8;
    PRIM_SET_QUAD(packet, PRIM_TEX0_CLUT(tex, clut), ctx, r, g, b, a, s0, t0, s1, t1);
    PRIM_SET_TURNED(packet);
    Packet_Add(packet, order, layer);
}

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    PacketVtx vtx[4]; /* 0x30 */
} PrimPicture; /* 0x90 */

#define PRIM_SCREEN_MAX 0xFFF0
#define PRIM_Z_MAX 0xFFFFFF

#define PRIM_SET_VEC(vec, x, y, z, w) \
    (vec)[0] = (x); \
    (vec)[1] = (y); \
    (vec)[2] = (z); \
    (vec)[3] = (w)

#define PRIM_SET_VTX_COLOR(vtx, st) \
    (vtx).r = r; \
    (vtx).g = g; \
    (vtx).b = b; \
    (vtx).a = a; \
    (vtx).q = (st)[2]

#define PRIM_SET_VTX_ST(vtx, st) \
    (vtx).s = (st)[0]; \
    (vtx).t = (st)[1]

/*
 * A picture that looks at the camera with its true perspective. `shiftX`, `shiftY`: from the point around which it
 * turns; `dist`: moved away from the camera; `isFront`: in front of everything.
 */
void Prim_DrawPicture(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, f32 shiftX, f32 shiftY, u32 width, u32 height,
                   f32 dist, s32 unused, u32 scale, f32 left, f32 top, f32 right, f32 bottom, f32 angle, s32 ctx,
                   s32 layer, u8 isFront, TexEntry *tex) {
    IVec4 screen[4];
    IVec4 at;
    VuVec corner[4];
    VuVec st[4];
    VuVec pos;
    VuVec dir;
    VuMtx mtx;
    f32 q[4];
    PrimPicture *packet;
    f32 size;
    f32 halfW;
    f32 halfH;
    f32 midX;
    f32 midY;
    s32 i;

    PRIM_SET_VEC(pos, x, y, z, 1.0f);
    PRIM_SET_VEC(st[0], left, top, 1.0f, 0.0f);
    PRIM_SET_VEC(st[1], right, top, 1.0f, 0.0f);
    PRIM_SET_VEC(st[2], left, bottom, 1.0f, 0.0f);
    PRIM_SET_VEC(st[3], right, bottom, 1.0f, 0.0f);
    angle += PRIM_PI;
    PRIM_WRAP_ANGLE(angle);
    sceVu0SubVector(dir, D_00387A34->pos, pos);
    sceVu0Normalize(dir, dir);
    Prim_MakeFacingMtxSce(mtx, dir, angle);
    mtx[3][0] = pos[0] - dir[0] * dist;
    mtx[3][1] = pos[1] - dir[1] * dist;
    mtx[3][2] = pos[2] - dir[2] * dist;
    mtx[3][3] = pos[3];
    size = scale / 4096.0f / 16.0f;
    halfW = width * size;
    halfH = height * size;
    midX = shiftX * size;
    midY = shiftY * size;
    PRIM_SET_VEC(corner[0], midX - halfW, midY - halfH, 0.0f, 1.0f);
    PRIM_SET_VEC(corner[1], halfW + midX, midY - halfH, 0.0f, 1.0f);
    PRIM_SET_VEC(corner[2], midX - halfW, halfH + midY, 0.0f, 1.0f);
    PRIM_SET_VEC(corner[3], halfW + midX, halfH + midY, 0.0f, 1.0f);
    sceVu0ApplyMatrix(corner[0], mtx, corner[0]);
    sceVu0ApplyMatrix(corner[1], mtx, corner[1]);
    sceVu0ApplyMatrix(corner[2], mtx, corner[2]);
    sceVu0ApplyMatrix(corner[3], mtx, corner[3]);
    for (i = 0; i < 4; i++) {
        func_00312F18(screen[i], D_00387A34->toScreen, corner[i], 1);
        q[i] = 1.0f / screen[i][3];
        if ((u32)screen[i][0] > PRIM_SCREEN_MAX) {
            return;
        }
        if ((u32)screen[i][1] > PRIM_SCREEN_MAX) {
            return;
        }
        if (screen[i][2] < 0) {
            return;
        }
        if (isFront) {
            screen[i][2] = PRIM_Z_MAX;
        }
        sceVu0ScaleVector(st[i], st[i], q[i]);
    }
    func_00312F18(at, D_00387A34->toScreen, pos, 1);
    packet = (PrimPicture *)gPacketCur;
    gPacketCur += sizeof(PrimPicture);
    packet->prim = Prim_GetKind(0x1C, 1, ctx);
    packet->tag = PACKET_TAG(8);
    packet->gifTag = PRIM_GIF(14);
    packet->gifRegs = 0x42142142142160 + ((s8)ctx << 4);
    PRIM_SET_VTX_COLOR(packet->vtx[0], st[0]);
    PRIM_SET_VTX_COLOR(packet->vtx[1], st[1]);
    PRIM_SET_VTX_COLOR(packet->vtx[2], st[2]);
    PRIM_SET_VTX_COLOR(packet->vtx[3], st[3]);
    PRIM_SET_VTX_ST(packet->vtx[0], st[0]);
    PRIM_SET_VTX_ST(packet->vtx[1], st[1]);
    PRIM_SET_VTX_ST(packet->vtx[2], st[2]);
    PRIM_SET_VTX_ST(packet->vtx[3], st[3]);
    PRIM_SET_POS(packet->vtx[0], screen[0][0], screen[0][1], screen[0][2]);
    PRIM_SET_POS(packet->vtx[1], screen[1][0], screen[1][1], screen[1][2]);
    PRIM_SET_POS(packet->vtx[2], screen[2][0], screen[2][1], screen[2][2]);
    PRIM_SET_POS(packet->vtx[3], screen[3][0], screen[3][1], screen[3][2]);
    packet->tex0 = tex->tex0;
    Packet_Add(packet, at[2] >> 8, layer);
}

/* 1: off the screen. */
s32 Prim_IsOffScreen(s32 x, s32 y, s32 z) {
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

#define PRIM_SET_AXES(out, side, up, front) \
    (out)[0][0] = (side)[0]; \
    (out)[0][1] = (side)[1]; \
    (out)[0][2] = (side)[2]; \
    (out)[1][0] = (up)[0]; \
    (out)[1][1] = (up)[1]; \
    (out)[1][2] = (up)[2]; \
    (out)[2][0] = (front)[0]; \
    (out)[2][1] = (front)[1]; \
    (out)[2][2] = (front)[2]

/* The matrix that turns something to `dir`, then by `angle` around it. 0: there is no direction. */
s32 Prim_MakeFacingMtxSce(VuMtx out, f32 *dir, f32 angle) {
    VuVec up = { 0.0f, 1.0f, 0.0f, 0.0f };
    VuVec side;
    VuVec front;
    VuMtx turn;

    sceVu0Normalize(front, dir);
    if (front[0] == 0.0f && front[1] == 0.0f && front[2] == 0.0f) {
        return 0;
    }
    sceVu0OuterProduct(side, up, front);
    sceVu0Normalize(side, side);
    sceVu0OuterProduct(up, side, front);
    sceVu0Normalize(up, up);
    sceVu0UnitMatrix(out);
    PRIM_SET_AXES(out, side, up, front);
    if (angle != 0.0f) {
        sceVu0UnitMatrix(turn);
        sceVu0RotMatrixZ(turn, turn, angle);
        sceVu0MulMatrix(out, out, turn);
    }
    return 1;
}

/* The same with the game's own functions, and down as the first axis. */
s32 Prim_MakeFacingMtx(VuMtx out, f32 *dir, f32 angle) {
    VuPoint up = { { 0.0f, -1.0f, 0.0f, 0.0f } };
    VuVec side;
    VuVec front;
    VuMtx turn;

    Vec3_Normalize(front, dir);
    if (front[0] == 0.0f && front[1] == 0.0f && front[2] == 0.0f) {
        return 0;
    }
    Vec3_Cross(side, up.f, front);
    Vec3_Normalize(side, side);
    Vec3_Cross(up.f, side, front);
    Vec3_Normalize(up.f, up.f);
    Mtx_StoreIdentity(out);
    PRIM_SET_AXES(out, side, up.f, front);
    if (angle != 0.0f) {
        Mtx_StoreIdentity(turn);
        Mtx_RotateZ(turn, turn, angle);
        Mtx_Mul(out, out, turn);
    }
    return 1;
}
