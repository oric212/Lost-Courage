#ifndef GFX_SHOCK_WAVE_H
#define GFX_SHOCK_WAVE_H

#include "gfx/tex_file.h"
#include "sys/vu0.h"

#define SHOCK_WAVE_MAX 8
#define SHOCK_WAVE_NONE -1

/* A square that faces the camera and shrinks; its texture says where the picture is bent. */
typedef struct {
    VuVec pos;
    s32 time; /* 0x10: that is left; 0: not used */
    s32 timeMax;
    s32 color; /* 0x18: r, g, b, a */
    f32 size;
    s32 kind; /* 0x20: how it is laid over the picture: 1: added (guess), 2: subtracted (guess) */
    s32 isStopped;
} ShockWave; /* 0x30 */

typedef struct {
    ShockWave wave[SHOCK_WAVE_MAX];
    TexFile *tex; /* 0x180 */
} __attribute__((aligned(16))) ShockWaveWork; /* 0x190 */

void ShockWave_Init(void);
void ShockWave_Term(void);
void ShockWave_Reset(void);
s32 ShockWave_Add(f32 *pos, s32 time, s32 color, f32 size, s32 kind);
void ShockWave_Remove(u32 idx);
void ShockWave_SetStopped(u32 idx, s32 isStopped);
void ShockWave_SetPos(u32 idx, f32 *pos);
void ShockWave_Draw(u8 isHalf, s32 side);

#endif
