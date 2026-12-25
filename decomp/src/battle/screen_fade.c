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

extern ScreenFade D_003889D0;

u64 *func_0028B1A8(void); /* the place for the next packet */
void func_0028B1C0(u64 *end);
void VoiceText_Stop(void); /* clears a structure of the menus */
void *memset(void *dst, s32 value, u32 size);

void ScreenFade_Draw(void) {
    s32 alpha = D_003889D0.alpha;
    u64 *packet;

    if (alpha > FADE_MAX) {
        alpha = FADE_MAX;
    }
    if (alpha < 0) {
        alpha = 0;
    }
    packet = func_0028B1A8();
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
    packet[1] = (u64)D_003889D0.r | ((u64)D_003889D0.g << 8) | ((u64)D_003889D0.b << 16) | ((u64)alpha << 24);
    packet += 2;
    packet[0] = 0x72007000;
    packet[1] = 0x8E009000;
    packet += 2;
    func_0028B1C0(packet);
}

void ScreenFade_Update(void) {
    if (D_003889D0.flags & FADE_IN) {
        if (D_003889D0.alpha > 0) {
            D_003889D0.alpha -= D_003889D0.step;
        } else {
            D_003889D0.flags = FADE_IN_OVER;
        }
    }
    if (D_003889D0.flags & FADE_OUT) {
        if (D_003889D0.alpha < D_003889D0.step + FADE_MAX) {
            D_003889D0.alpha += D_003889D0.step;
        } else {
            D_003889D0.flags = FADE_OUT_OVER;
        }
    }
}

void ScreenFade_In(s32 r, s32 g, s32 b) {
    memset(&D_003889D0, 0, sizeof(ScreenFade));
    D_003889D0.flags = FADE_IN;
    D_003889D0.r = r;
    D_003889D0.g = g;
    D_003889D0.b = b;
    D_003889D0.alpha = FADE_MAX;
    D_003889D0.step = FADE_STEP;
    VoiceText_Stop();
}

void ScreenFade_InTime(s32 r, s32 g, s32 b, s32 time) {
    memset(&D_003889D0, 0, sizeof(ScreenFade));
    D_003889D0.flags = FADE_IN;
    D_003889D0.r = r;
    D_003889D0.g = g;
    D_003889D0.b = b;
    D_003889D0.alpha = FADE_MAX;
    D_003889D0.step = FADE_MAX / time;
    VoiceText_Stop();
}

void ScreenFade_Out(s32 r, s32 g, s32 b) {
    memset(&D_003889D0, 0, sizeof(ScreenFade));
    D_003889D0.flags = FADE_OUT;
    D_003889D0.r = r;
    D_003889D0.g = g;
    D_003889D0.b = b;
    D_003889D0.alpha = 0;
    D_003889D0.step = FADE_STEP;
}

void ScreenFade_OutTime(s32 r, s32 g, s32 b, s32 time) {
    memset(&D_003889D0, 0, sizeof(ScreenFade));
    D_003889D0.flags = FADE_OUT;
    D_003889D0.r = r;
    D_003889D0.g = g;
    D_003889D0.b = b;
    D_003889D0.alpha = 0;
    D_003889D0.step = FADE_MAX / time;
}

s32 ScreenFade_IsInOver(void) {
    return (D_003889D0.flags & FADE_IN_OVER) != 0;
}

s32 ScreenFade_IsOutOver(void) {
    return (D_003889D0.flags & FADE_OUT_OVER) != 0;
}

s32 ScreenFade_IsOut(void) {
    return (D_003889D0.flags & FADE_OUT) != 0;
}
