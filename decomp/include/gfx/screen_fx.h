#ifndef GFX_SCREEN_FX_H
#define GFX_SCREEN_FX_H

#include "gfx/gfx_reg.h"
#include "sys/gs.h"
#include "sys/vif_list.h"

/* What the effects on the finished picture share: they copy the frame buffer, make it smaller and lay it over itself. */

/* A palette of 256 colours with the packet that sends it. The depth of a point (its upper 8 bits) chooses the colour. */
typedef struct {
    u8 packet[0x490]; /* the colours stand at 0x70 */
    u8 *color;        /* 0x490: r, g, b, a */
    u8 call[0x20];    /* a packet that calls the first one */
    u16 block;        /* 0x4B4: its place in the graphics chip's memory */
} __attribute__((aligned(64))) DepthPalette; /* 0x4C0 */

/* The place of colour `i`: the chip keeps palettes in blocks of 8. */
#define CLUT_IDX(i) (((i) & 0xE7) | (((i) & 8) << 1) | (((i) & 0x10) >> 1))

typedef struct {
    u8 unk0[0x234];
    s32 frame; /* bit 0: the buffer that is drawn to */
} ScreenFxGfx;

extern ScreenFxGfx D_003B0850;

#define DRAW_BUFFER ((D_003B0850.frame & 1) ? 0 : 0x70)

#define GS_PRIM 0x00
#define GS_RGBAQ_REG 0x01
#define GS_TEXA 0x3B
#define GS_TEXFLUSH 0x3F
#define PKT_AD 0xE
#define PKT_XYZ2_XYZ2 0x55
#define PKT_UV_XYZ2 0x5353 /* two corners, each with its place in the texture */

/* Two words of a packet: a value and its register. */
#define PUT(value, reg) \
    pkt[0] = (value);   \
    pkt[1] = (reg);     \
    pkt += 2

void *func_0032512C(void *dst, const void *src, u32 size); /* memcpy */

/* bloom.c */
void Bloom_Draw(s32 unused, s32 level, u8 hasTrail, s32 alpha, s32 isMain, u8 hasColor, s32 *color);

#endif
