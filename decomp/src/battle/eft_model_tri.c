#include "common.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The triangles of the effects' models as packets. */

static __inline__ u64 ModelTri_GetPrim(s32 kind, s8 isBlended) {
    return kind | ((s64)isBlended << 6);
}

#define TRI_SCREEN_MAX 0xFFEF
#define TRI_ALPHA_MIN 0.0999999978f
#define TRI_FLAT_GIF 0x8400000000008001
#define TRI_FLAT_REGS 0xF4141410 /* PRIM, then RGBAQ, XYZF2 of each corner */

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} FlatVtx; /* 0x10 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    FlatVtx vtx[3];
    u64 unused;
} PacketFlatTri; /* 0x60 */

u8 *func_0028B1A8(void); /* the place for the next packet */
void func_0028B1C0(u8 *end);
void *func_0032512C(void *dst, void *src, u32 size); /* memcpy */

/* One register write as a packet of its own. `packet` is the same variable for all packets of a function. */
#define TRI_ADD_REG(packet, regValue, regNum, z, layer) \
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
        packet->tex0 = regNum; \
        packet->prim = regValue; \
        Packet_Add(start, z, layer); \
    }

#define TRI_SET_COLOR(vtx, color) \
    (vtx).r = (color)[0]; \
    (vtx).g = (color)[1]; \
    (vtx).b = (color)[2]; \
    (vtx).a = (color)[3]

#define TRI_SET_POS(vtx, pos) \
    (vtx).x = (pos)[0]; \
    (vtx).y = (pos)[1]; \
    (vtx).z = (pos)[2]; \
    (vtx).f = 0xFF

void ModelTri_Draw(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB, f32 *stC,
                   u8 isClamped, u8 writesDepth, u8 isTextured, s32 layer, s32 z, u64 tex0) {
    PacketTri *tri;
    u64 isBlended = 1;

    if (colorA[3] < TRI_ALPHA_MIN && colorB[3] < TRI_ALPHA_MIN && colorC[3] < TRI_ALPHA_MIN) {
        return;
    }
    if (layer < 0) {
        layer = 0;
        isBlended = 0;
    }
    if (isClamped) {
        TRI_ADD_REG(tri, 0, GS_CLAMP_1, z, layer)
    }
    if (writesDepth) {
        TRI_ADD_REG(tri, GS_ZBUF_DRAW, GS_ZBUF_1, z, layer)
    }
    if (isTextured) {
        tri = (PacketTri *)gPacketCur;
        gPacketCur += sizeof(PacketTri);
        tri->prim = 0x1B | (isBlended << 6);
        tri->tag = PACKET_TAG(7);
        tri->gifTag = PACKET_GIF_TRI;
        tri->gifRegs = PACKET_TRI_REGS;
        TRI_SET_COLOR(tri->vtx[0], colorA);
        tri->vtx[0].q = stA[2];
        TRI_SET_COLOR(tri->vtx[1], colorB);
        tri->vtx[1].q = stB[2];
        TRI_SET_COLOR(tri->vtx[2], colorC);
        tri->vtx[2].q = stC[2];
        tri->tex0 = tex0;
        tri->vtx[0].s = stA[0];
        tri->vtx[0].t = stA[1];
        tri->vtx[1].s = stB[0];
        tri->vtx[1].t = stB[1];
        tri->vtx[2].s = stC[0];
        tri->vtx[2].t = stC[1];
        TRI_SET_POS(tri->vtx[0], posA);
        TRI_SET_POS(tri->vtx[1], posB);
        TRI_SET_POS(tri->vtx[2], posC);
        Packet_Add(tri, z, layer);
    } else {
        PacketFlatTri *flat = (PacketFlatTri *)gPacketCur;

        gPacketCur += sizeof(PacketFlatTri);
        flat->prim = 0xB | (isBlended << 6);
        flat->tag = PACKET_TAG(5);
        flat->gifTag = TRI_FLAT_GIF;
        flat->gifRegs = TRI_FLAT_REGS;
        TRI_SET_COLOR(flat->vtx[0], colorA);
        flat->vtx[0].q = 1.0f;
        TRI_SET_COLOR(flat->vtx[1], colorB);
        flat->vtx[1].q = 1.0f;
        TRI_SET_COLOR(flat->vtx[2], colorC);
        flat->vtx[2].q = 1.0f;
        TRI_SET_POS(flat->vtx[0], posA);
        TRI_SET_POS(flat->vtx[1], posB);
        TRI_SET_POS(flat->vtx[2], posC);
        Packet_Add(flat, z, layer);
    }
    if (writesDepth) {
        TRI_ADD_REG(tri, 0x1310000E0, GS_ZBUF_1, z, layer)
    }
}

/* Into the packet that is being sent, not sorted. */
void ModelTri_Write(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB,
                    f32 *stC, u64 tex0, u8 isBlended) {
    PacketTri tri;
    u8 *cur;

    if (colorA[3] < TRI_ALPHA_MIN && colorB[3] < TRI_ALPHA_MIN && colorC[3] < TRI_ALPHA_MIN) {
        return;
    }
    cur = func_0028B1A8();
    tri.prim = ModelTri_GetPrim(0x1B, isBlended);
    tri.tag = PACKET_TAG(7);
    tri.gifTag = PACKET_GIF_TRI;
    tri.gifRegs = PACKET_TRI_REGS;
    TRI_SET_COLOR(tri.vtx[0], colorA);
    tri.vtx[0].q = stA[2];
    TRI_SET_COLOR(tri.vtx[1], colorB);
    tri.vtx[1].q = stB[2];
    TRI_SET_COLOR(tri.vtx[2], colorC);
    tri.vtx[2].q = stC[2];
    tri.tex0 = tex0;
    tri.vtx[0].s = stA[0];
    tri.vtx[0].t = stA[1];
    tri.vtx[1].s = stB[0];
    tri.vtx[1].t = stB[1];
    tri.vtx[2].s = stC[0];
    tri.vtx[2].t = stC[1];
    TRI_SET_POS(tri.vtx[0], posA);
    TRI_SET_POS(tri.vtx[1], posB);
    TRI_SET_POS(tri.vtx[2], posC);
    func_0032512C(cur, &tri.gifTag, (u16)tri.tag * 16);
    func_0028B1C0(cur + (u16)tri.tag * 16);
}

s32 ModelTri_IsOffScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 1;
    }
    if (pos[0] > TRI_SCREEN_MAX) {
        return 1;
    }
    if (pos[0] <= 0) {
        return 1;
    }
    if (pos[1] > TRI_SCREEN_MAX) {
        return 1;
    }
    if (pos[1] <= 0) {
        return 1;
    }
    return 0;
}
