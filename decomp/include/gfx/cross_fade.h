#ifndef GFX_CROSS_FADE_H
#define GFX_CROSS_FADE_H

#include "gfx/screen_fx.h"
#include "sys/timer.h"

/* A saved picture that fades out over the new ones. */
typedef struct {
    u32 *mem[2]; /* the upper and the lower half, each as the packet that sends it back */
    u32 *image[2]; /* 0x8: the same */
    struct {
        u32 tag[4];
        u32 next[4];
    } call[2]; /* 0x10: packets that call them */
    s32 alpha;   /* 0x50 */
    u8 isWanted; /* 0x54: this picture is to be saved */
    Timer timer; /* 0x58 */
} CrossFade; /* 0x70 */

void CrossFade_SaveHalf(CrossFade *fade, s32 from, u16 w, u16 h, s32 half);
void CrossFade_DrawImage(CrossFade *fade, s32 unused, u32 block, u8 alpha);
void CrossFade_Save(CrossFade *fade);
void CrossFade_Reset(CrossFade *fade);
void CrossFade_Init(CrossFade *fade);
void CrossFade_Term(CrossFade *fade);
void CrossFade_Draw(CrossFade *fade);
void CrossFade_Update(CrossFade *fade);
void CrossFade_Start(f32 seconds);

#endif
