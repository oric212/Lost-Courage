/* Single triangles as packets for the graphics chip, sorted by depth. */
#include "common.h"
#include "gfx/poly.h"
#include "sys/gs.h"

#define SCREEN_MAX 0xFFEF

/* One register write as a packet of its own. `packet` is the same variable for all packets of a function. */
#define PACKET_ADD_REG(packet, regValue, regNum, z, layer) \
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

/* Positions with 4 fraction bits, depths without; texture coordinates divided by the distance. */
void PolyVtx_Project(IVec4 *out, VuMtx mtx, VuVec *pos, s32 num, VuVec *outSt, VuVec *st) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "lqc2 $vf7,48(%1)\n"
        "1:\n"
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf11,0(%5)\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf9,$vf7,$vf8w\n"
        "vdiv $Q,$vf0w,$vf9w\n"
        "vwaitq\n"
        "vmulq.xyz $vf9,$vf9,$Q\n"
        "vmulq.xyz $vf12,$vf11,$Q\n"
        "vftoi4.xyzw $vf10,$vf9\n"
        "vftoi0.zw $vf10,$vf9\n"
        "sqc2 $vf10,0(%0)\n"
        "sqc2 $vf12,0(%4)\n"
        "addi %3,%3,-1\n"
        "addi %2,%2,16\n"
        "addi %0,%0,16\n"
        "addi %4,%4,16\n"
        "bne $0,%3,1b\n"
        "addi %5,%5,16\n"
        ".align 2\n"
        ".set reorder\n"
        :
        : "r"(out), "r"(mtx), "r"(pos), "r"(num), "r"(outSt), "r"(st)
        : "memory");
}

/* The normal of a triangle; nothing calls it. */
void PolyVtx_GetNormal(f32 *out, f32 *a, f32 *b, f32 *c) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,0(%2)\n"
        "lqc2 $vf3,0(%3)\n"
        "vsub.xyzw $vf4,$vf2,$vf1\n"
        "vsub.xyzw $vf5,$vf3,$vf1\n"
        "vopmula.xyz $ACC,$vf4,$vf5\n"
        "vopmsub.xyz $vf6,$vf5,$vf4\n"
        "vsub.w $vf6,$vf6,$vf6\n"
        "vmul.xyz $vf7,$vf6,$vf6\n"
        "vaddy.x $vf7,$vf7,$vf7y\n"
        "vaddz.x $vf7,$vf7,$vf7z\n"
        "vsqrt $Q,$vf7x\n"
        "vwaitq\n"
        "vaddq.x $vf7,$vf0,$Q\n"
        "vnop\n"
        "vnop\n"
        "vdiv $Q,$vf0w,$vf7x\n"
        "vsub.xyzw $vf8,$vf0,$vf0\n"
        "vwaitq\n"
        "vmulq.xyz $vf8,$vf6,$Q\n"
        ".align 2\n"
        ".set reorder\n"
        "sqc2 $vf8,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "r"(c)
        : "memory");
}

static __inline__ s32 Pos_IsOffScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 1;
    }
    if (pos[0] > SCREEN_MAX) {
        return 1;
    }
    if (pos[0] <= 0) {
        return 1;
    }
    if (pos[1] > SCREEN_MAX) {
        return 1;
    }
    if (pos[1] <= 0) {
        return 1;
    }
    return 0;
}

s32 PolyVtx_IsOffScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 1;
    }
    if (pos[0] > SCREEN_MAX) {
        return 1;
    }
    if (pos[0] <= 0) {
        return 1;
    }
    if (pos[1] > SCREEN_MAX) {
        return 1;
    }
    if (pos[1] <= 0) {
        return 1;
    }
    return 0;
}

/* 1 if any corner is. */
s32 PolyVtx_IsQuadOffScreen(IVec4 *pos) {
    s32 num = 0;

    num += Pos_IsOffScreen(pos[0]);
    num += Pos_IsOffScreen(pos[1]);
    num += Pos_IsOffScreen(pos[2]);
    num += Pos_IsOffScreen(pos[3]);
    return num > 0;
}

void ClipPoly_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB, f32 *stC,
                      u8 isClamped, u8 writesDepth, s32 layer, s32 z, u64 tex0) {
    PacketTri *tri;
    u64 isBlended = 1;

    if (colorA[3] <= 0.0099999998f && colorB[3] <= 0.0099999998f && colorC[3] <= 0.0099999998f) {
        return;
    }
    if (layer < 0) {
        layer = 0;
        isBlended = 0;
    }
    if (isClamped) {
        PACKET_ADD_REG(tri, 0, GS_CLAMP_1, z, layer)
    }
    if (writesDepth) {
        PACKET_ADD_REG(tri, GS_ZBUF_DRAW, GS_ZBUF_1, z, layer)
    }
    tri = (PacketTri *)gPacketCur;
    gPacketCur += sizeof(PacketTri);
    tri->prim = 0x1B | (isBlended << 6);
    tri->tag = PACKET_TAG(7);
    tri->gifTag = PACKET_GIF_TRI;
    tri->gifRegs = PACKET_TRI_REGS;
    tri->vtx[0].r = colorA[0];
    tri->vtx[0].g = colorA[1];
    tri->vtx[0].b = colorA[2];
    tri->vtx[0].a = colorA[3];
    tri->vtx[0].q = stA[2];
    tri->vtx[1].r = colorB[0];
    tri->vtx[1].g = colorB[1];
    tri->vtx[1].b = colorB[2];
    tri->vtx[1].a = colorB[3];
    tri->vtx[1].q = stB[2];
    tri->vtx[2].r = colorC[0];
    tri->vtx[2].g = colorC[1];
    tri->vtx[2].b = colorC[2];
    tri->vtx[2].a = colorC[3];
    tri->vtx[2].q = stC[2];
    tri->tex0 = tex0;
    tri->vtx[0].s = stA[0];
    tri->vtx[0].t = stA[1];
    tri->vtx[1].s = stB[0];
    tri->vtx[1].t = stB[1];
    tri->vtx[2].s = stC[0];
    tri->vtx[2].t = stC[1];
    tri->vtx[0].x = posA[0];
    tri->vtx[0].y = posA[1];
    tri->vtx[0].z = posA[2];
    tri->vtx[0].f = 0xFF;
    tri->vtx[1].x = posB[0];
    tri->vtx[1].y = posB[1];
    tri->vtx[1].z = posB[2];
    tri->vtx[1].f = 0xFF;
    tri->vtx[2].x = posC[0];
    tri->vtx[2].y = posC[1];
    tri->vtx[2].z = posC[2];
    tri->vtx[2].f = 0xFF;
    Packet_Add(tri, z, layer);
    if (writesDepth) {
        PACKET_ADD_REG(tri, 0x1310000E0, GS_ZBUF_1, z, layer)
    }
}

void PolyVtx_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB, f32 *stC,
                      u8 isClamped, u8 writesDepth, s32 layer, s32 z, u64 tex0) {
    PacketTri *tri;
    u64 isBlended = 1;

    if (colorA[3] < 0.0999999978f && colorB[3] < 0.0999999978f && colorC[3] < 0.0999999978f) {
        return;
    }
    if (layer < 0) {
        layer = 0;
        isBlended = 0;
    }
    if (isClamped) {
        PACKET_ADD_REG(tri, 0, GS_CLAMP_1, z, layer)
    }
    if (writesDepth) {
        PACKET_ADD_REG(tri, GS_ZBUF_DRAW, GS_ZBUF_1, z, layer)
    }
    tri = (PacketTri *)gPacketCur;
    gPacketCur += sizeof(PacketTri);
    tri->prim = 0x1B | (isBlended << 6);
    tri->tag = PACKET_TAG(7);
    tri->gifTag = PACKET_GIF_TRI;
    tri->gifRegs = PACKET_TRI_REGS;
    tri->vtx[0].r = colorA[0];
    tri->vtx[0].g = colorA[1];
    tri->vtx[0].b = colorA[2];
    tri->vtx[0].a = colorA[3];
    tri->vtx[0].q = stA[2];
    tri->vtx[1].r = colorB[0];
    tri->vtx[1].g = colorB[1];
    tri->vtx[1].b = colorB[2];
    tri->vtx[1].a = colorB[3];
    tri->vtx[1].q = stB[2];
    tri->vtx[2].r = colorC[0];
    tri->vtx[2].g = colorC[1];
    tri->vtx[2].b = colorC[2];
    tri->vtx[2].a = colorC[3];
    tri->vtx[2].q = stC[2];
    tri->tex0 = tex0;
    tri->vtx[0].s = stA[0];
    tri->vtx[0].t = stA[1];
    tri->vtx[1].s = stB[0];
    tri->vtx[1].t = stB[1];
    tri->vtx[2].s = stC[0];
    tri->vtx[2].t = stC[1];
    tri->vtx[0].x = posA[0];
    tri->vtx[0].y = posA[1];
    tri->vtx[0].z = posA[2];
    tri->vtx[0].f = 0xFF;
    tri->vtx[1].x = posB[0];
    tri->vtx[1].y = posB[1];
    tri->vtx[1].z = posB[2];
    tri->vtx[1].f = 0xFF;
    tri->vtx[2].x = posC[0];
    tri->vtx[2].y = posC[1];
    tri->vtx[2].z = posC[2];
    tri->vtx[2].f = 0xFF;
    Packet_Add(tri, z, layer);
    if (writesDepth) {
        PACKET_ADD_REG(tri, 0x1310000E0, GS_ZBUF_1, z, layer)
    }
}

s32 ClipPoly_IsOffScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 1;
    }
    if (pos[0] > SCREEN_MAX) {
        return 1;
    }
    if (pos[0] <= 0) {
        return 1;
    }
    if (pos[1] > SCREEN_MAX) {
        return 1;
    }
    if (pos[1] <= 0) {
        return 1;
    }
    return 0;
}
