#ifndef GFX_POLY_H
#define GFX_POLY_H

#include "sys/vu0.h"

#define POLY_MAX 9 /* corners of a quad after the five cuts */
#define VIEW_PLANE_NUM 5

typedef struct {
    VuVec pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec color[POLY_MAX];
} PolyVtx; /* 0x1B0 */

/* A packet starts with the DMA tag that leads to the next one. */
typedef struct PacketLink {
    u32 tag;
    struct PacketLink *next;
} PacketLink;

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    f32 s;
    f32 t;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} PacketVtx; /* 0x18 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[3];
    u64 unused;
} PacketTri; /* 0x80 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 value;
    u64 reg;
} PacketReg; /* 0x30 */

#define PACKET_TAG(count) (0xA0000000 | (count))
#define PACKET_GIF_TRI 0xC400000000008001
#define PACKET_GIF_REG 0x1000000000008001
#define PACKET_TRI_REGS 0xF42142142160 /* PRIM, TEX0_1, then RGBAQ, ST, XYZF2 of each corner */

#define ORDER_NUM 0x1000
#define ORDER_Z_MAX 0xFFFFFF
#define POLY_ALPHA_BLEND 0x40

extern u8 *gPacketCur;
extern PacketLink (*gPacketOrder)[2]; /* for each depth: two layers */

/* `z`: 0 to 0xFFF; `layer`: 0 or 1, drawn later. */
static __inline__ void Packet_Add(void *packet, s32 z, s32 layer) {
    PacketLink *order;

    if (z < 0) {
        order = &gPacketOrder[0][layer];
    } else if (z >= ORDER_NUM) {
        order = &gPacketOrder[ORDER_NUM - 1][layer];
    } else {
        order = &gPacketOrder[z][layer];
    }
    order->next->next = packet;
    order->next = packet;
}

VuVec *ViewClip_GetPlanes(void);
void ViewClip_Init(void);
s32 PolyVtx_ClipPlaneSce(f32 *plane, s32 num, PolyVtx *poly);
s32 PolyVtx_ClipPlane(f32 *plane, s32 num, PolyVtx *poly);
void PolyVtx_Draw(PolyVtx *poly, VuMtx mtx, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst, u64 tex0, s32 offset);
void ClipPoly_DrawMtx(ClipVtx *poly, VuMtx mtx, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst, u64 tex0,
                      s32 offset);
void ClipPoly_DrawCur(ClipVtx *poly, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst, u64 tex0, s32 offset);

void PolyVtx_Project(IVec4 *out, VuMtx mtx, VuVec *pos, s32 num, VuVec *outSt, VuVec *st);
void PolyVtx_GetNormal(f32 *out, f32 *a, f32 *b, f32 *c);
s32 PolyVtx_IsOffScreen(s32 *pos);
s32 PolyVtx_IsQuadOffScreen(IVec4 *pos);
s32 ClipPoly_IsOffScreen(s32 *pos);
void ClipPoly_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB, f32 *stC,
                      u8 isClamped, u8 writesDepth, s32 layer, s32 z, u64 tex0);
void PolyVtx_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB, f32 *stC,
                     u8 isClamped, u8 writesDepth, s32 layer, s32 z, u64 tex0);

#endif
