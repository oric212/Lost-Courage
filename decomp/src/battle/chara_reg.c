#include "common.h"
#include "battle/chara_draw.h"
#include "sys/gs.h"
#include "sys/vif_list.h"

/*
 * Settings of the graphics chip that the drawing of models needs. The second set of registers is for the picture of 64 x
 * 64 points of light and dark, or for the second layer (guess).
 */

#define GS_TEX0_2 0x07
#define GS_PRMODE 0x1B
#define GS_TEXFLUSH 0x3F

typedef struct {
    u8 unk0[0x234];
    s32 frame; /* bit 0: the buffer that is drawn to */
} GfxState;

extern GfxState D_003B0850;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
} GsPacket2;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
} GsPacket3;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
    GS_REG(r3);
} GsPacket4;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
    GS_REG(r3);
    GS_REG(r4);
    GS_REG(r5);
} GsPacket6;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
    GS_REG(r3);
    GS_REG(r4);
    GS_REG(r5);
    GS_REG(r6);
    GS_REG(r7);
    GS_REG(r8);
    GS_REG(r9);
} GsPacket10;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
    GS_REG(r3);
    GS_REG(r4);
    GS_REG(r5);
    GS_REG(r6);
    GS_REG(r7);
    GS_REG(r8);
    GS_REG(r9);
    GS_REG(r10);
    GS_REG(r11);
    GS_REG(r12);
    GS_REG(r13);
    GS_REG(r14);
    GS_REG(r15);
    GS_REG(r16);
    GS_REG(r17);
    GS_REG(r18);
} GsPacket19;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
    GS_REG(r3);
    GS_REG(r4);
    GS_REG(r5);
    GS_REG(r6);
    GS_REG(r7);
    GS_REG(r8);
    GS_REG(r9);
    GS_REG(r10);
    GS_REG(r11);
    GS_REG(r12);
    GS_REG(r13);
    GS_REG(r14);
    GS_REG(r15);
    GS_REG(r16);
    GS_REG(r17);
    GS_REG(r18);
    GS_REG(r19);
} GsPacket20;

#define SCISSOR \
    ((u64)gCamera->left | ((u64)gCamera->right << 16) | ((u64)gCamera->top << 32) | ((u64)gCamera->bottom << 48))

#define FRAME(mask) (((u64)(u32)(mask) << 32) | (!(D_003B0850.frame & 1) ? 0x80070 : 0x80000))

void CharaReg_Begin(void) {
    GsPacket20 packet;

    packet = (GsPacket20){
        GS_HEAD(21),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0),
        GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 0),
        GS_SET(GS_ZBUF_2, GS_ZBUF_DRAW, 0),
        GS_SET(GS_XYOFFSET_1, GS_X(0), GS_Y(0)),
        GS_SET(GS_XYOFFSET_2, GS_X(0), GS_Y(0)),
        GS_SET64(GS_SCISSOR_1, SCISSOR),
        GS_SET64(GS_SCISSOR_2, SCISSOR),
        GS_SET(GS_ALPHA_1, 0x44, 0),
        GS_SET(GS_ALPHA_2, 0x44, 0),
        GS_SET(GS_TEST_1, 0x50000, 0),
        GS_SET(GS_TEST_2, 0x50000, 0),
        GS_SET(GS_TEX1_1, 0x60, 0),
        GS_SET(GS_TEX1_2, 0x60, 0),
        GS_SET(GS_FBA_1, 0, 0),
        GS_SET(GS_FBA_2, 0, 0),
        GS_SET(GS_CLAMP_1, 0, 0),
        GS_SET(GS_CLAMP_2, 0, 0),
        GS_SET(GS_COLCLAMP, 1, 0),
        GS_SET(GS_PRMODECONT, 1, 0),
    };
    VifList_Add(&packet, sizeof(packet));
}

void CharaReg_SetPaint(void) {
    GsPacket10 packet;

    packet = (GsPacket10){
        GS_HEAD(11),
        GS_SET(GS_ALPHA_1, 0x64, 0x80),
        GS_SET(GS_TEST_1, 0x50000, 0),
        GS_SET(GS_FBA_1, 0, 0),
        GS_SET(GS_TEX1_1, 0x60, 0),
        GS_SET(GS_CLAMP_1, 0, 0),
        GS_SET(GS_TEST_2, 0x50000, 0),
        GS_SET(GS_TEX1_2, 0x60, 0),
        GS_SET(GS_CLAMP_2, 5, 0),
        GS_SET(GS_COLCLAMP, 1, 0),
        GS_SET(GS_FBA_2, 0, 0),
    };
    VifList_Add(&packet, sizeof(packet));
}

void CharaReg_SetParts(s32 mask, u8 isLit) {
    GsPacket4 packet;

    packet = (GsPacket4){
        GS_HEAD(5),
        GS_SET64(GS_FRAME_1, FRAME(mask)),
        GS_SET(GS_ALPHA_1, 0x64, isLit ? 0x40 : 0x80),
        GS_SET64(GS_TEST_1, 0x50000 | ((u64)isLit << 14)),
        GS_SET64(GS_FBA_1, (u64)isLit),
    };
    VifList_Add(&packet, sizeof(packet));
}

void CharaReg_SetPicture(s32 mask, u64 alpha) {
    GsPacket2 packet;

    packet = (GsPacket2){
        GS_HEAD(3),
        GS_SET(GS_ALPHA_2, 0, 0),
        GS_SET64(GS_FRAME_2, FRAME(mask)),
    };
    packet.r0Lo = alpha;
    packet.r0Hi = alpha >> 32;
    VifList_Add(&packet, sizeof(packet));
}

void CharaReg_BeginLayer(void) {
    GsPacket19 packet;

    packet = (GsPacket19){
        GS_HEAD(20),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0xFFFFFF),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0),
        GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 0),
        GS_SET(GS_ZBUF_2, GS_ZBUF_DRAW, 0),
        GS_SET(GS_XYOFFSET_1, GS_X(0), GS_Y(0)),
        GS_SET(GS_XYOFFSET_2, GS_X(0), GS_Y(0)),
        GS_SET64(GS_SCISSOR_1, SCISSOR),
        GS_SET64(GS_SCISSOR_2, SCISSOR),
        GS_SET(GS_ALPHA_1, 0x44, 0),
        GS_SET(GS_ALPHA_2, 0x58, 0),
        GS_SET(GS_TEST_1, 0x50000, 0),
        GS_SET(GS_TEST_2, 0x50000, 0),
        GS_SET(GS_TEX1_1, 0x60, 0),
        GS_SET(GS_TEX1_2, 0x60, 0),
        GS_SET(GS_FBA_1, 0, 0),
        GS_SET(GS_FBA_2, 0, 0),
        GS_SET(GS_CLAMP_1, 0, 0),
        GS_SET(GS_CLAMP_2, 5, 0),
        GS_SET(GS_COLCLAMP, 1, 0),
    };
    VifList_Add(&packet, sizeof(packet));
}

void CharaReg_SetLayer(u64 tex0, s32 limit) {
    GsPacket3 packet = {
        GS_HEAD(4),
        GS_SET64(GS_TEST_1, 0x50004 | ((u64)limit << 4)),
        GS_SET64(GS_TEX0_2, tex0),
        GS_SET(GS_TEXFLUSH, 0, 0),
    };

    VifList_Add(&packet, sizeof(packet));
}

void CharaReg_BeginShadow(void) {
    GsPacket6 packet;

    packet = (GsPacket6){
        GS_HEAD(7),
        GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 1),
        GS_SET(GS_TEST_1, 0x54000, 0),
        GS_SET(GS_FBA_1, 1, 0),
        GS_SET(GS_ALPHA_1, 0x64, 0x46),
        GS_SET(GS_PRMODECONT, 0, 0),
        GS_SET(GS_PRMODE, 0x48, 0),
    };
    VifList_Add(&packet, sizeof(packet));
}

void CharaReg_SetZbuf(s32 zbuf, s32 isLocked) {
    GsPacket2 packet = {
        GS_HEAD(3),
        GS_SET64(GS_ZBUF_1, (u64)(zbuf | 0x31000000) | ((u64)isLocked << 32)),
        GS_SET64(GS_ZBUF_2, (u64)(zbuf | 0x31000000) | ((u64)isLocked << 32)),
    };

    VifList_Add(&packet, sizeof(packet));
}
