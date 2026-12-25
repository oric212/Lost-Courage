#ifndef GFX_SUN_GLARE_H
#define GFX_SUN_GLARE_H

#include "gfx/screen_fx.h"

/* The picture gets brighter for a while when the sun comes into view. */
typedef struct {
    u8 unk0[0x40];
    DepthPalette palette; /* 0x40: only the farthest depth is different */
    u8 isOn;              /* 0x500 */
    u8 isBySun;           /* 0: always the same brightness */
    u8 unk502;
    u8 isReset; /* 0x503: set by others to begin anew */
    s32 level;  /* 0x504 */
    s32 alpha;
    s32 unk50C;
    s32 state;    /* 0x510: 0: sun not in view, 1: gets brighter, 2: gets darker again */
    s32 max;      /* 0x514 */
    s32 seenMin;  /* the brightness it falls to with the sun in view */
    s32 awayMin;  /* the same with the sun out of view */
    s32 step;     /* 0x520 */
    s32 nearness; /* 0x524: how much of the nearer things glows */
    u8 unk528[0x18];
} SunGlare; /* 0x540 */

void SunGlare_MakePalette(SunGlare *glare, u8 *color);
void func_0027E9E8(void);
void SunGlare_Update(SunGlare *glare);
void SunGlare_Reset(SunGlare *glare);
void SunGlare_Init(SunGlare *glare, u16 block);
void SunGlare_Draw(SunGlare *glare);
void SunGlare_Set(SunGlare *glare, u8 *data);

#endif
