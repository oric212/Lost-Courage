#ifndef GFX_BLOOM_H
#define GFX_BLOOM_H

#include "gfx/screen_fx.h"

/* Bright parts of the picture shine over their surroundings. Bloom_Draw is declared in screen_fx.h. */
void Bloom_ClearTrail(s32 isMain);
void Bloom_DrawTexture(u32 block, u64 alpha);

#endif
