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
#ifdef BT2_PC
#define FADE_STEP 13 /* half as long: a new screen is ready at once */
#else
#define FADE_STEP 6
#endif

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

#ifdef BT2_PC
#include "sys/mc.h"

/* PC: a memory card in the colours of the menus' titles, with a Dragon Ball for its label, that flashes in the corner after the game
 * saved by itself (Mc_AutoSave). Every menu draws the fade last, and this after it. */
#define ICON_TIME 120
#define ICON_FLASH 40 /* from one flash to the next */
#define ICON_SHOWN 26
#define ICON_FADE 4
#define ICON_X 474.0f /* on a picture of 512 x 448, shown 640 wide */
#define ICON_Y 394.0f
#define ICON_UNIT_X 0.53f
#define ICON_UNIT_Y 0.66f
#define ICON_MIDDLE 28.0f
#define ICON_SLANT 0.12f
#define ICON_CORNERS 18

#define GS_PRIM 0
#define GS_RGBAQ 1
#define GS_XYZ2 5
#define PRIM_FAN 0x4D /* shaded, blended */

/* A fan around its first corner; its colour goes from the one at the top to the one at the bottom. */
typedef struct {
    s32 num;
    u32 top;
    u32 bottom;
    f32 pos[ICON_CORNERS][2];
} IconShape;

/* Later ones cover earlier ones. */
static const IconShape sIconShapes[] = {
    /* Navy line. */
    {18, 0x600608, 0x600608, {{22.5f, 28}, {5.5f, -6.2f}, {39.5f, -6.2f}, {44, -0.5f}, {45, 3}, {46.7f, 4.5f},
        {51.2f, 9.5f}, {51.2f, 52.5f}, {47.8f, 57.8f}, {42.5f, 61.2f}, {2.5f, 61.2f}, {-2.8f, 57.8f}, {-6.2f, 52.5f},
        {-6.2f, 9.5f}, {-1.7f, 4.5f}, {0, 3}, {1, -0.5f}, {5.5f, -6.2f}}},
    /* White line. */
    {18, 0xFFFFFF, 0xFFFFFF, {{22.5f, 28}, {6.7f, -3.2f}, {38.3f, -3.2f}, {41.6f, 0.7f}, {42.6f, 5.4f},
        {44.9f, 6.9f}, {48.2f, 10.7f}, {48.2f, 51.3f}, {45.7f, 55.7f}, {41.3f, 58.2f}, {3.7f, 58.2f}, {-0.7f, 55.7f},
        {-3.2f, 51.3f}, {-3.2f, 10.7f}, {0.1f, 6.9f}, {2.4f, 5.4f}, {3.4f, 0.7f}, {6.7f, -3.2f}}},
    /* The end that goes into the console. */
    {6, 0xFDF096, 0xF09658, {{8, 0}, {37, 0}, {39, 2}, {40, 8.5f}, {5, 8.5f}, {6, 2}}},
    /* Its contacts. */
    {4, 0x6EF6FF, 0x32BEFF, {{11, 2.4f}, {34, 2.4f}, {34, 6}, {11, 6}}},
    /* The case, in the colours of the titles. */
    {8, 0xFDEE85, 0xEA7058, {{4, 11}, {41, 11}, {44, 13.5f}, {45, 16}, {45, 34}, {0, 34}, {0, 16}, {1, 13.5f}}},
    /* And its lower half. */
    {8, 0xEA7058, 0xD90532, {{45, 34}, {45, 50}, {43.5f, 53.5f}, {40, 55}, {5, 55}, {1.5f, 53.5f}, {0, 50}, {0, 34}}},
    /* The ball, as the menus draw it: its line. */
    {16, 0x142246, 0x142246, {{22.5f, 17.6f}, {28.8f, 18.8f}, {34.1f, 22.4f}, {37.7f, 27.7f}, {38.9f, 34},
        {37.7f, 40.3f}, {34.1f, 45.6f}, {28.8f, 49.2f}, {22.5f, 50.4f}, {16.2f, 49.2f}, {10.9f, 45.6f},
        {7.3f, 40.3f}, {6.1f, 34}, {7.3f, 27.7f}, {10.9f, 22.4f}, {16.2f, 18.8f}}},
    /* Its rim. */
    {16, 0x3CAAFF, 0x78F4FF, {{22.5f, 19.2f}, {28.2f, 20.3f}, {33, 23.5f}, {36.2f, 28.3f}, {37.3f, 34},
        {36.2f, 39.7f}, {33, 44.5f}, {28.2f, 47.7f}, {22.5f, 48.8f}, {16.8f, 47.7f}, {12, 44.5f}, {8.8f, 39.7f},
        {7.7f, 34}, {8.8f, 28.3f}, {12, 23.5f}, {16.8f, 20.3f}}},
    /* Its orange. */
    {16, 0x348EFF, 0x348EFF, {{22.7f, 19.9f}, {27.8f, 20.9f}, {32, 23.8f}, {34.9f, 28}, {35.9f, 33.1f},
        {34.9f, 38.2f}, {32, 42.4f}, {27.8f, 45.3f}, {22.7f, 46.3f}, {17.6f, 45.3f}, {13.4f, 42.4f}, {10.5f, 38.2f},
        {9.5f, 33.1f}, {10.5f, 28}, {13.4f, 23.8f}, {17.6f, 20.9f}}},
    /* Its shade. */
    {8, 0x044CE8, 0x044CE8, {{12, 39.5f}, {17.5f, 37.6f}, {23.5f, 37.4f}, {28.5f, 40.2f}, {31.1f, 41.6f},
        {27.5f, 44.4f}, {22.5f, 45.6f}, {17.5f, 44.6f}}},
    /* Its shine. */
    {12, 0x78F4FF, 0x78F4FF, {{16.5f, 22.6f}, {18.8f, 23.2f}, {20.5f, 24.9f}, {21.1f, 27.2f}, {20.5f, 29.5f},
        {18.8f, 31.2f}, {16.5f, 31.8f}, {14.2f, 31.2f}, {12.5f, 29.5f}, {11.9f, 27.2f}, {12.5f, 24.9f},
        {14.2f, 23.2f}}},
    /* The shine's middle. */
    {8, 0xFFFFFF, 0xFFFFFF, {{15.5f, 24}, {16.9f, 24.6f}, {17.5f, 26}, {16.9f, 27.4f}, {15.5f, 28}, {14.1f, 27.4f},
        {13.5f, 26}, {14.1f, 24.6f}}},
    /* The star. */
    {12, 0x1E14E2, 0x1E14E2, {{23.9f, 33.6f}, {23.9f, 27.6f}, {25.4f, 31.6f}, {29.6f, 31.7f}, {26.3f, 34.4f},
        {27.4f, 38.5f}, {23.9f, 36.1f}, {20.4f, 38.5f}, {21.5f, 34.4f}, {18.2f, 31.7f}, {22.4f, 31.6f},
        {23.9f, 27.6f}}},
};

static s32 sIconTime;

void SaveIcon_Show(void) {
    sIconTime = ICON_TIME;
}

static u64 *SaveIcon_AddShape(u64 *packet, const IconShape *shape, s32 alpha) {
    f32 first = shape->pos[0][1];
    f32 last = first;
    s32 shift;
    s32 i;

    for (i = 1; i < shape->num; i++) {
        if (shape->pos[i][1] < first) {
            first = shape->pos[i][1];
        }
        if (shape->pos[i][1] > last) {
            last = shape->pos[i][1];
        }
    }
    packet[0] = PRIM_FAN;
    packet[1] = GS_PRIM;
    packet += 2;
    for (i = 0; i < shape->num; i++) {
        f32 x = shape->pos[i][0] - (shape->pos[i][1] - ICON_MIDDLE) * ICON_SLANT;
        f32 rate = (shape->pos[i][1] - first) / (last - first);
        u32 color = 0;

        for (shift = 0; shift < 24; shift += 8) {
            s32 top = (shape->top >> shift) & 0xFF;
            s32 bottom = (shape->bottom >> shift) & 0xFF;

            color |= (u32)(top + (s32)((bottom - top) * rate)) << shift;
        }
        packet[0] = color | ((u64)alpha << 24);
        packet[1] = GS_RGBAQ;
        packet[2] = (u64)(0x7000 + (s32)((ICON_X + x * ICON_UNIT_X) * 16.0f)) |
                    ((u64)(0x7200 + (s32)((ICON_Y + shape->pos[i][1] * ICON_UNIT_Y) * 16.0f)) << 16);
        packet[3] = GS_XYZ2;
        packet += 4;
    }
    return packet;
}

static void SaveIcon_Draw(void) {
    s32 time;
    s32 alpha;
    s32 i;
    u64 *packet;
    u64 *tag;

    if (sIconTime <= 0) {
        return;
    }
    sIconTime--;
    time = (ICON_TIME - 1 - sIconTime) % ICON_FLASH;
    if (time >= ICON_SHOWN) {
        return;
    }
    if (time > ICON_SHOWN / 2) {
        time = ICON_SHOWN - 1 - time;
    }
    alpha = time < ICON_FADE ? (time + 1) * 0x80 / (ICON_FADE + 1) : 0x80;
    tag = VifList_Begin();
    packet = tag + 2;
    for (i = 0; i < sizeof(sIconShapes) / sizeof(sIconShapes[0]); i++) {
        packet = SaveIcon_AddShape(packet, &sIconShapes[i], alpha);
    }
    tag[0] = 0x1000000000008000 | (u64)((packet - tag - 2) / 2);
    tag[1] = 0xE;
    VifList_End(packet);
}
#endif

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
#ifdef BT2_PC
    SaveIcon_Draw();
#endif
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
