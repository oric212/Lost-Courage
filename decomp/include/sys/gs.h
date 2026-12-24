#ifndef SYS_GS_H
#define SYS_GS_H

#include "types.h"

/*
 * Packets for the graphics chip (GS), built on the stack and sent whole.
 * The compiler gives the original code only when a packet is one flat struct of words,
 * filled by a compound literal: `packet = (Packet){ ... };`
 */

/* The first two quadwords: DMA tag with a VIF command, then a GIF tag. */
#define GS_PACKET_HEAD u32 dmaTag, dmaAddr, vif0, vif1, gifLo, gifHi, gifRegs, gifRegsHi
/* One register write: value, register number. */
#define GS_REG(name) u32 name##Lo, name##Hi, name##Reg, name##Pad

/* `count`: quadwords behind the DMA tag */
#define GS_HEAD_VIF0(count, vif0) \
    0x10000000 | (count), 0, vif0, 0x50000000 | (count), 0x8000 | ((count) - 1), 0x10000000, 0xE, 0
#define GS_HEAD(count) GS_HEAD_VIF0(count, 0x10000000)
#define GS_SET(reg, lo, hi) lo, hi, reg, 0
#define GS_SET64(reg, value) (u32)(value), (u32)((value) >> 32), reg, 0

/* Values of single registers, built in place. The screen starts at 0x700, 0x720; positions have 4 fraction bits. */
#define GS_X(x) (((x) + 0x700) << 4)
#define GS_Y(y) (((y) + 0x720) << 4)
#define GS_XYZ(x, y, z) ((u64)(x) | ((u64)(y) << 16) | ((u64)(z) << 32))
#define GS_UV(u, v) ((u64)(u) | ((u64)(v) << 16))
#define GS_RGBAQ(r, g, b, a, q) \
    ((u64)(r) | ((u64)(g) << 8) | ((u64)(b) << 16) | ((u64)(a) << 24) | ((u64)(q) << 32))

#define GS_TEX0_1 0x06
#define GS_CLAMP_1 0x08
#define GS_CLAMP_2 0x09
#define GS_TEX1_1 0x14
#define GS_TEX1_2 0x15
#define GS_XYOFFSET_1 0x18
#define GS_XYOFFSET_2 0x19
#define GS_PRMODECONT 0x1A
#define GS_SCISSOR_1 0x40
#define GS_SCISSOR_2 0x41
#define GS_ALPHA_1 0x42
#define GS_ALPHA_2 0x43
#define GS_COLCLAMP 0x46
#define GS_TEST_1 0x47
#define GS_TEST_2 0x48
#define GS_FBA_1 0x4A
#define GS_FBA_2 0x4B
#define GS_FRAME_1 0x4C
#define GS_FRAME_2 0x4D
#define GS_ZBUF_1 0x4E
#define GS_ZBUF_2 0x4F

/* The screen is drawn into one of two buffers in turn, 512 pixels wide, at blocks 0 and 0x70. */
#define GS_FRAME_DRAW (0x80000 | ((D_003B0A80.frame & 1) ? 0 : 0x70))
#define GS_ZBUF_DRAW 0x310000E0

typedef struct {
    s32 unk0;
    s32 frame; /* guess: counts the pictures; bit 0 chooses the buffer */
    s32 unk8;
} GsState;

extern GsState D_003B0A80;

#endif
