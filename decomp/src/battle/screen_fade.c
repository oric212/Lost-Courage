#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/stg_col.h"
#include "sys/file.h"
#include "sys/vu0.h"
#include "common.h"
#include "sys/gs.h"

/* The whole screen fades from or into a colour; used by the menu screens. */

#define FADE_IN 1  /* the colour goes away */
#define FADE_OUT 2 /* it comes */
#define FADE_IN_OVER 4
#define FADE_OUT_OVER 8

#define FADE_MAX 0x80
#define FADE_STEP 6

typedef struct {
    s32 flags;
    s32 r;
    s32 g;
    s32 b;
    s32 alpha;
    s32 step;
} ScreenFade; /* 0x18 */

extern ScreenFade gScreenFade;

u64 *VifList_Begin(void); /* the place for the next packet */
void VifList_End(u64 *end);
void VoiceText_Stop(void); /* clears a structure of the menus */
void *memset(void *dst, s32 value, u32 size);

void ScreenFade_Draw(void) {
    s32 alpha = gScreenFade.alpha;
    u64 *packet;

    if (alpha > FADE_MAX) {
        alpha = FADE_MAX;
    }
    if (alpha < 0) {
        alpha = 0;
    }
    packet = VifList_Begin();
    packet[0] = 0x1000000000008002;
    packet[1] = 0xE;
    packet += 2;
    packet[0] = 0x44;
    packet[1] = GS_ALPHA_1;
    packet += 2;
    packet[0] = 0x30000;
    packet[1] = GS_TEST_1;
    packet += 2;
    packet[0] = 0x4400000000008001;
    packet[1] = 0x5510;
    packet += 2;
    packet[0] = 0x46;
    packet[1] = (u64)gScreenFade.r | ((u64)gScreenFade.g << 8) | ((u64)gScreenFade.b << 16) | ((u64)alpha << 24);
    packet += 2;
    packet[0] = 0x72007000;
    packet[1] = 0x8E009000;
    packet += 2;
    VifList_End(packet);
}

void ScreenFade_Update(void) {
    if (gScreenFade.flags & FADE_IN) {
        if (gScreenFade.alpha > 0) {
            gScreenFade.alpha -= gScreenFade.step;
        } else {
            gScreenFade.flags = FADE_IN_OVER;
        }
    }
    if (gScreenFade.flags & FADE_OUT) {
        if (gScreenFade.alpha < gScreenFade.step + FADE_MAX) {
            gScreenFade.alpha += gScreenFade.step;
        } else {
            gScreenFade.flags = FADE_OUT_OVER;
        }
    }
}

void ScreenFade_In(s32 r, s32 g, s32 b) {
    memset(&gScreenFade, 0, sizeof(ScreenFade));
    gScreenFade.flags = FADE_IN;
    gScreenFade.r = r;
    gScreenFade.g = g;
    gScreenFade.b = b;
    gScreenFade.alpha = FADE_MAX;
    gScreenFade.step = FADE_STEP;
    VoiceText_Stop();
}

void ScreenFade_InTime(s32 r, s32 g, s32 b, s32 time) {
    memset(&gScreenFade, 0, sizeof(ScreenFade));
    gScreenFade.flags = FADE_IN;
    gScreenFade.r = r;
    gScreenFade.g = g;
    gScreenFade.b = b;
    gScreenFade.alpha = FADE_MAX;
    gScreenFade.step = FADE_MAX / time;
    VoiceText_Stop();
}

void ScreenFade_Out(s32 r, s32 g, s32 b) {
    memset(&gScreenFade, 0, sizeof(ScreenFade));
    gScreenFade.flags = FADE_OUT;
    gScreenFade.r = r;
    gScreenFade.g = g;
    gScreenFade.b = b;
    gScreenFade.alpha = 0;
    gScreenFade.step = FADE_STEP;
}

void ScreenFade_OutTime(s32 r, s32 g, s32 b, s32 time) {
    memset(&gScreenFade, 0, sizeof(ScreenFade));
    gScreenFade.flags = FADE_OUT;
    gScreenFade.r = r;
    gScreenFade.g = g;
    gScreenFade.b = b;
    gScreenFade.alpha = 0;
    gScreenFade.step = FADE_MAX / time;
}

s32 ScreenFade_IsInOver(void) {
    return (gScreenFade.flags & FADE_IN_OVER) != 0;
}

s32 ScreenFade_IsOutOver(void) {
    return (gScreenFade.flags & FADE_OUT_OVER) != 0;
}

s32 ScreenFade_IsOut(void) {
    return (gScreenFade.flags & FADE_OUT) != 0;
}
