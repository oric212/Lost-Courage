#ifndef GFX_PART_GLOW_H
#define GFX_PART_GLOW_H

#include "gfx/screen_fx.h"

/* The glow of the fighters and other models, set for each palette of theirs. */
typedef struct {
    u8 unk0[0x40];
    DepthPalette palette[2]; /* 0x40 */
    DepthPalette *cur;       /* 0x9C0 */
    s32 idx;
} PartGlow; /* 0xA00 */

void PartGlow_MakePalette(u8 *color, u8 *value);
void PartGlow_Update(PartGlow *glow);
void PartGlow_Init(PartGlow *glow, u16 block);
void PartGlow_ResetRegs(void);
void PartGlow_Draw(PartGlow *glow);

#endif
