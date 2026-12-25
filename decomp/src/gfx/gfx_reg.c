#include "common.h"
#include "game/save_data.h"
#include "gfx/gfx_reg.h"
#include "sys/gs.h"
#include "sys/vif_list.h"

/* Single settings of the graphics chip, sent as packets of their own, and the clearing of rectangles. */

#define GS_PMODE (*(volatile u64 *)0x12000000)
#define GS_DISPFB1 (*(volatile u64 *)0x12000070)
#define GS_DISPLAY1 (*(volatile u64 *)0x12000080)
#define GS_DISPFB2 (*(volatile u64 *)0x12000090)
#define GS_DISPLAY2 (*(volatile u64 *)0x120000A0)
#define GS_EXTWRITE (*(volatile u64 *)0x120000D0)

#define GS_PRIM 0x00
#define GS_RGBAQ_REG 0x01
#define GS_TEXFLUSH 0x3F
#define PKT_AD 0xE
#define PKT_XYZ2_XYZ2 0x55
#define STRIP 32 /* a rectangle is drawn in strips of this width */

typedef struct {
    u8 unk0[0x234];
    s32 frame; /* bit 0: the buffer that is drawn to */
    s32 unk238;
    s32 offsetX; /* 0x23C: of the screen in the chip's coordinates, 4 fraction bits */
    s32 offsetY;
} GfxState;

extern GfxState D_003B0850;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
} GsPacket1;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
    GS_REG(b);
} GsPacket2;

s32 Pad_GetMissing(void);

/* Shows the finished buffer. */
void GsReg_ShowBuffer(s32 field, s32 isOn) {
    s32 x = gSaveData->screenX * 4 + 0x27C;
    s32 y = gSaveData->screenY * 2 + 0x32;

    GS_PMODE = (isOn & 1) ? 0x7F23 : 0xFF23;
    GS_DISPFB2 = (!(D_003B0850.frame & 1) ? 0x1070 : 0x1000);
    GS_DISPLAY2 = (u64)x | ((u64)y << 12) | 0x1BF9FF02000000;
    GS_DISPFB1 = (!(D_003B0850.frame & 1) ? 0x1070 : 0x1000);
    GS_DISPLAY1 = (u64)x | ((u64)(y + 1) << 12) | 0x1BF9FF02000000;
    GS_EXTWRITE = 0;
}

void GsReg_FlushTex(void) {
    GsPacket1 packet = { GS_HEAD(2), GS_SET(GS_TEXFLUSH, 0, 0) };

    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetFrame(s32 addr, s32 width, s32 mask) {
    GsPacket2 packet;
    u64 value = (u64)addr | ((u64)width << 16) | ((u64)mask << 32);

    packet = (GsPacket2){ GS_HEAD(3), GS_SET64(GS_FRAME_1, value), GS_SET64(GS_FRAME_2, value) };
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetClamp(s32 modeU, s32 modeV, s32 minU, s32 maxU, s32 minV, s32 maxV) {
    GsPacket2 packet;
    u64 value = (u64)modeU | ((u64)modeV << 2) | ((u64)minU << 4) | ((u64)maxU << 14) | ((u64)minV << 24)
              | ((u64)maxV << 34);

    packet = (GsPacket2){ GS_HEAD(3), GS_SET64(GS_CLAMP_1, value), GS_SET64(GS_CLAMP_2, value) };
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetScissor(s32 left, s32 right, s32 top, s32 bottom) {
    GsPacket2 packet;
    u64 value = (u64)left | ((u64)right << 16) | ((u64)top << 32) | ((u64)bottom << 48);

    packet = (GsPacket2){ GS_HEAD(3), GS_SET64(GS_SCISSOR_1, value), GS_SET64(GS_SCISSOR_2, value) };
    VifList_Add(&packet, sizeof(packet));
}

#define OFFSET(x, y) ((u64)((x) << 4) | ((u64)((y) << 4) << 32))

void GsReg_SetOffset(s32 x, s32 y) {
    GsPacket2 packet;

    packet = (GsPacket2){ GS_HEAD(3), GS_SET64(GS_XYOFFSET_1, OFFSET(x, y)),
                          GS_SET64(GS_XYOFFSET_2, OFFSET(x, y)) };
    D_003B0850.offsetX = x << 4;
    D_003B0850.offsetY = y << 4;
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetZbuf(s32 addr, s32 isLocked) {
    GsPacket1 packet;

    packet = (GsPacket1){ GS_HEAD(2), GS_SET64(GS_ZBUF_1, (u64)(addr | 0x31000000) | ((u64)isLocked << 32)) };
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetTex0(u64 value) {
    GsPacket1 packet;

    packet = (GsPacket1){ GS_HEAD(2), GS_SET64(GS_TEX0_1, value) };
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetTex1(u64 value) {
    GsPacket1 packet;

    packet = (GsPacket1){ GS_HEAD(2), GS_SET64(GS_TEX1_1, value) };
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetFba(s32 isOn) {
    GsPacket1 packet;

    packet = (GsPacket1){ GS_HEAD(2), GS_SET64(GS_FBA_1, (u64)isOn) };
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetColclamp(u64 value) {
    GsPacket1 packet;

    packet = (GsPacket1){ GS_HEAD(2), GS_SET64(GS_COLCLAMP, value) };
    VifList_Add(&packet, sizeof(packet));
}

void GsReg_SetAlpha(u64 value) {
    GsPacket1 packet = { GS_HEAD_VIF0(2, 0), GS_SET(GS_ALPHA_1, 0, 0) };

    packet.aLo = value;
    packet.aHi = value >> 32;
    VifList_Add(&packet, sizeof(packet));
}

u64 gDitherMtx[] = {
    0x596AD1E27B48F3C0, 0x15E8DB26F90437CA, 0xF45CB306A217E98D,
    0xD95C6218A304E7BF, 0xDA6E51289304F7BC, 0xDB7E52189304F6AD,
};

u64 GsReg_GetDither(u32 idx) {
    if (idx >= 6) {
        idx = 0;
    }
    return gDitherMtx[idx];
}

/* Fills a rectangle; `isBlended`: the colour is mixed by its alpha. */
void GsReg_FillRect(s32 x, s32 y, s32 w, s32 h, u8 isBlended, u64 color) {
    s32 num = w / STRIP;
    u64 *pkt = VifList_Begin();
    u64 *tag;
    s32 i;

    pkt[0] = 0x1000000000000005;
    pkt[1] = PKT_AD;
    pkt += 2;
    pkt[0] = 0x44;
    pkt[1] = GS_ALPHA_1;
    pkt += 2;
    pkt[0] = 0x30000;
    pkt[1] = GS_TEST_1;
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_FBA_1;
    pkt += 2;
    pkt[0] = ((u64)isBlended << 6) | 6;
    pkt[1] = GS_PRIM;
    pkt += 2;
    pkt[0] = color;
    pkt[1] = GS_RGBAQ_REG;
    pkt += 2;
    tag = pkt;
    pkt += 2;
    for (i = 0; i < num; i++) {
        pkt[0] = (u64)((x << 4) + i * 0x200) | ((u64)(y << 4) << 16);
        pkt[1] = (u64)((x + i * 32 + 32) << 4) | ((u64)((y + h) << 4) << 16);
        pkt += 2;
    }
    tag[0] = (num | 0x8000) | ((u64)0x9000 << 46);
    tag[1] = PKT_XYZ2_XYZ2;
    VifList_End(pkt);
}

/* Fills a picture somewhere in the chip's memory. */
void GsReg_FillPicture(s32 addr, s32 w, s32 h, s32 mask, u64 alpha, u64 color) {
    s32 num = w / STRIP;
    u64 *pkt = VifList_Begin();
    u64 *tag;
    s32 i;
    s32 left = 0;
    s32 right;

    pkt[0] = 0x1000000000000009;
    pkt[1] = PKT_AD;
    pkt += 2;
    pkt[0] = (u64)addr | ((u64)(w / 64) << 16) | ((u64)mask << 32);
    pkt[1] = GS_FRAME_1;
    pkt += 2;
    pkt[0] = 0x1310000E0;
    pkt[1] = GS_ZBUF_1;
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_XYOFFSET_1;
    pkt += 2;
    pkt[0] = ((u64)w << 16) | ((u64)h << 48);
    pkt[1] = GS_SCISSOR_1;
    pkt += 2;
    pkt[0] = 0x30000;
    pkt[1] = GS_TEST_1;
    pkt += 2;
    pkt[0] = alpha;
    pkt[1] = GS_ALPHA_1;
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_FBA_1;
    pkt += 2;
    pkt[0] = 0x46;
    pkt[1] = GS_PRIM;
    pkt += 2;
    pkt[0] = color;
    pkt[1] = GS_RGBAQ_REG;
    pkt += 2;
    tag = pkt;
    pkt += 2;
    for (i = 0; i < num; i++) {
        right = left + STRIP;
        pkt[0] = (u64)(left << 4);
        pkt[1] = (u64)(right << 4) | ((u64)(h << 4) << 16);
        pkt += 2;
        left = right;
    }
    tag[0] = (num | 0x8000) | ((u64)0x9000 << 46);
    tag[1] = PKT_XYZ2_XYZ2;
    pkt[0] = 0x1000000000008006;
    pkt[1] = PKT_AD;
    pkt += 2;
    pkt[0] = (0x80000 | ((D_003B0850.frame & 1) ? 0 : 0x70));
    pkt[1] = GS_FRAME_1;
    pkt += 2;
    pkt[0] = 0x720000007000;
    pkt[1] = GS_XYOFFSET_1;
    pkt += 2;
    pkt[0] = 0x1BF000001FF0000;
    pkt[1] = GS_SCISSOR_1;
    pkt += 2;
    pkt[0] = 0x70000;
    pkt[1] = GS_TEST_1;
    pkt += 2;
    pkt[0] = 0x1310000E0;
    pkt[1] = GS_ZBUF_1;
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_CLAMP_1;
    pkt += 2;
    VifList_End(pkt);
}

/* Lays a half transparent grey over the screen. */
/* 6 of 74 differ: the registers of the counter and of the right edge are exchanged. */
#ifdef NON_MATCHING
void GsReg_DrawVeil(void) {
    u64 *pkt;
    u64 *tag;
    s32 i;

    if (Pad_GetMissing()) {
        pkt = VifList_Begin();
        pkt[0] = 0x1000000000000005;
        pkt[1] = PKT_AD;
        pkt += 2;
        pkt[0] = 0x44;
        pkt[1] = GS_ALPHA_1;
        pkt += 2;
        pkt[0] = 0x30000;
        pkt[1] = GS_TEST_1;
        pkt += 2;
        pkt[0] = 0;
        pkt[1] = GS_FBA_1;
        pkt += 2;
        pkt[0] = 0x46;
        pkt[1] = GS_PRIM;
        pkt += 2;
        pkt[0] = 0x3F80000040808080;
        pkt[1] = GS_RGBAQ_REG;
        pkt += 2;
        tag = pkt;
        pkt += 2;
        for (i = 0; i < 16; i++) {
            pkt[0] = (u64)(0x7000 + i * 0x200) | 0x72000000;
            pkt[1] = ((u64)i * 0x200 + 0x7200) | 0x8E000000;
            pkt += 2;
        }
        tag[0] = 0x2400000000008010;
        tag[1] = PKT_XYZ2_XYZ2;
        VifList_End(pkt);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/gfx/gfx_reg", GsReg_DrawVeil);
#endif
