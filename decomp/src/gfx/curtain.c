#include "common.h"
#include "battle/battle_work.h"
#include "gfx/fade.h"
#include "gfx/screen_fx.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/* Fades over everything on the screen; fx_fade.c is a copy of it for the fight. */

#define DEPTH_FRAME 0xE0

extern Fade D_00388F30[CURTAIN_MAX];

void Curtain_StepColor(Fade *fade) {
    sceVu0ScaleVector(fade->color, fade->diff, fade->timer.value);
    sceVu0AddVector(fade->color, fade->color, fade->from);
}

void Curtain_DrawColor(u64 alpha, f32 *color) {
    u64 *pkt;
    u64 *tag;
    s32 x = 0;
    s32 i;

    pkt = VifList_Begin();
    PUT(0x1000000000000005, PKT_AD);
    PUT(alpha, GS_ALPHA_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_FBA_1);
    PUT(0x46, GS_PRIM);
    PUT((u64)(u8)color[0] | ((u64)(u8)color[1] << 8) | ((u64)(u8)color[2] << 16) | ((u64)(u8)color[3] << 24) |
            0x3F80000000000000,
        GS_RGBAQ_REG);
    tag = pkt;
    pkt += 2;
    for (i = 0; i < 16; i++) {
        pkt[0] = (u64)GS_X(x) | 0x72000000;
        pkt[1] = (u64)GS_X(x + 32) | 0x8E000000;
        pkt += 2;
        x += 32;
    }
    tag[0] = 0x2400000000008010;
    tag[1] = PKT_XYZ2_XYZ2;
    VifList_End(pkt);
}

void Curtain_Reset(void) {
    s32 i;

    for (i = 0; i < CURTAIN_MAX; i++) {
        Fade *fade = &D_00388F30[i];

        fade->state = 0;
        Timer_Stop(&fade->timer);
    }
}

void Curtain_Init(void) {
    memset(D_00388F30, 0, sizeof(D_00388F30));
    Curtain_Reset();
}

/* The first two: a step, then they are drawn. */
void Curtain_Step(void) {
    Fade *fade;
    s32 i;
    s32 isOn = 0;

    for (i = 0; i < 2; i++) {
        fade = &D_00388F30[i];
        if (fade->state) {
            isOn = 1;
            break;
        }
    }
    if (!isOn) {
        return;
    }
    for (i = 0; i < 2; i++) {
        fade = &D_00388F30[i];
        if (fade->state) {
            if (fade->state & FADE_DONE) {
                Curtain_StepColor(fade);
                if ((u32)fade->color[3] == 0) {
                    fade->state = 0;
                    Timer_Stop(&fade->timer);
                }
            } else if (Timer_Step(&fade->timer) == 1) {
                fade->state |= FADE_DONE;
            }
        }
    }
    GsReg_SetZbuf(DEPTH_FRAME, 1);
    for (i = 0; i < 2; i++) {
        fade = &D_00388F30[i];
        if (fade->state) {
            Curtain_StepColor(fade);
            Curtain_DrawColor(0x44, fade->color);
        }
    }
    GsReg_SetZbuf(DEPTH_FRAME, 0);
}

/* The last one, which stands still with the fight. */
void Curtain_StepLast(void) {
    Fade *fade = &D_00388F30[2];

    if (!fade->state) {
        return;
    }
    if (!(gBattle->flags & 0x100)) {
        if (fade->state & FADE_DONE) {
            Curtain_StepColor(fade);
            if ((u32)fade->color[3] == 0) {
                fade->state = 0;
                Timer_Stop(&fade->timer);
            }
        } else if (Timer_Step(&fade->timer) == 1) {
            fade->state |= FADE_DONE;
        }
    }
    if (fade->state) {
        GsReg_SetZbuf(DEPTH_FRAME, 1);
        Curtain_StepColor(fade);
        Curtain_DrawColor(0x44, fade->color);
        GsReg_SetZbuf(DEPTH_FRAME, 0);
    }
}

s32 Curtain_IsOn(u32 idx) {
    if (idx >= CURTAIN_MAX) {
        idx = 0;
    }
    return D_00388F30[idx].state != 0;
}

s32 Curtain_IsDone(u32 idx) {
    Fade *fade;

    if (idx >= CURTAIN_MAX) {
        idx = 0;
    }
    fade = &D_00388F30[idx];
    if (Curtain_IsOn(idx)) {
        s32 isDone = fade->state & FADE_DONE;

        return isDone != 0;
    }
    return 0;
}

void Curtain_Start(u32 idx, s32 isClearing, f32 seconds) {
    VuVec colors[CURTAIN_MAX][2] = {
        { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 128.0f } },
        { { 255.0f, 255.0f, 255.0f, 0.0f }, { 255.0f, 255.0f, 255.0f, 128.0f } },
        { { 255.0f, 255.0f, 255.0f, 0.0f }, { 255.0f, 255.0f, 255.0f, 128.0f } },
    };
    Fade *fade;

    if (idx >= CURTAIN_MAX) {
        idx = 0;
    }
    fade = &D_00388F30[idx];
    fade->state = isClearing == 0 ? FADE_TO_CLEAR : FADE_TO_COLOR;
    sceVu0CopyVector(fade->from, colors[idx][isClearing]);
    sceVu0CopyVector(fade->to, colors[idx][isClearing ^ 1]);
    sceVu0SubVector(fade->diff, fade->to, fade->from);
    Timer_Start(&fade->timer, seconds, 0.0f, 1.0f);
}
