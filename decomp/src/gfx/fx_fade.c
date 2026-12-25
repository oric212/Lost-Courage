#include "common.h"
#include "battle/battle_work.h"
#include "gfx/fade.h"
#include "gfx/screen_fx.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/* Flashes and fades of a fight: a colour over the whole picture. */

#define DEPTH_FRAME 0xE0

extern s32 gFxFadeColor[4]; /* the colour of the first one */

FxFadeWork *gFxFade = NULL;

void FxFade_StepColor(Fade *fade) {
    f32 time = fade->timer.value;

    fade->color[0] = fade->from[0] + time * fade->diff[0];
    fade->color[1] = fade->from[1] + time * fade->diff[1];
    fade->color[2] = fade->from[2] + time * fade->diff[2];
    fade->color[3] = fade->from[3] + time * fade->diff[3];
}

void FxFade_DrawColor(u64 alpha, f32 *color) {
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

void FxFade_Reset(FxFadeWork *work) {
    s32 i;

    work->unk180 = 0;
    for (i = 0; i < FX_FADE_MAX; i++) {
        Fade *fade = &work->fade[i];

        fade->state = 0;
        Timer_Stop(&fade->timer);
    }
}

void FxFade_Init(FxFadeWork *work) {
    memset(work, 0, sizeof(FxFadeWork));
    FxFade_Reset(work);
    gFxFade = work;
}

/* While the fight stands still only the last one goes on. */
void FxFade_Update(FxFadeWork *work) {
    s32 i;

    for (i = 0; i < FX_FADE_MAX; i++) {
        Fade *fade;
        Timer *timer;

        if (i != 3 && (gBattle->flags & 0x100)) {
            continue;
        }
        fade = &gFxFade->fade[i];
        timer = &fade->timer;
        if ((u8)(fade->state & FADE_ON)) {
            if (Timer_Step(timer) == 1) {
                if (fade->state & FADE_TO_CLEAR) {
                    fade->state |= FADE_DONE;
                    Timer_Stop(timer);
                }
            }
        }
    }
}

void FxFade_ClearDone(FxFadeWork *work) {
    s32 i;

    for (i = 0; i < FX_FADE_MAX; i++) {
        Fade *fade = &gFxFade->fade[i];

        if ((u8)(fade->state & FADE_ON) && (fade->state & FADE_DONE)) {
            fade->state = 0;
            Timer_Stop(&fade->timer);
        }
    }
}

void FxFade_Draw(FxFadeWork *work) {
    Fade *fade;

    GsReg_SetZbuf(DEPTH_FRAME, 1);
    fade = &gFxFade->fade[0];
    if ((u8)(fade->state & FADE_ON)) {
        FxFade_StepColor(fade);
        FxFade_DrawColor(0x44, fade->color);
        gFxFadeColor[0] = (u32)fade->color[0];
        gFxFadeColor[1] = (u32)fade->color[1];
        gFxFadeColor[2] = (u32)fade->color[2];
        gFxFadeColor[3] = (u32)fade->color[3];
    } else {
        gFxFadeColor[0] = 0;
        gFxFadeColor[1] = 0;
        gFxFadeColor[2] = 0;
        gFxFadeColor[3] = 0;
    }
    fade = &gFxFade->fade[1];
    if ((u8)(fade->state & FADE_ON)) {
        FxFade_StepColor(fade);
        FxFade_DrawColor(0x44, fade->color);
    }
    GsReg_SetZbuf(DEPTH_FRAME, 0);
}

void func_00282260(FxFadeWork *work) {
}

void FxFade_DrawLast(FxFadeWork *work) {
    Fade *fade;

    GsReg_SetZbuf(DEPTH_FRAME, 1);
    fade = &gFxFade->fade[3];
    FxFade_StepColor(fade);
    if (fade->color[3] > 0.001f) {
        FxFade_DrawColor(0x44, fade->color);
    }
    GsReg_SetZbuf(DEPTH_FRAME, 0);
}

void FxFade_Start(u32 idx, s32 isClearing, f32 seconds) {
    VuVec colors[FX_FADE_MAX][2] = {
        { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 100.0f } },
        { { 255.0f, 255.0f, 255.0f, 0.0f }, { 255.0f, 255.0f, 255.0f, 128.0f } },
        { { 255.0f, 255.0f, 255.0f, 0.0f }, { 255.0f, 255.0f, 255.0f, 128.0f } },
        { { 0.0f, 0.0f, 0.0f, 128.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } },
    };
    Fade *fade;

    if (idx >= FX_FADE_MAX) {
        idx = 0;
    }
    fade = &gFxFade->fade[idx];
    if (!(u8)(fade->state & FADE_ON)) {
        if (isClearing == 1) {
            return;
        }
        fade->state = FADE_ON | FADE_TO_COLOR;
        sceVu0CopyVector(fade->from, colors[idx][isClearing]);
        sceVu0CopyVector(fade->to, colors[idx][isClearing ^ 1]);
        sceVu0SubVector(fade->diff, fade->to, fade->from);
    } else {
        if (isClearing == 0) {
            if (fade->state & FADE_TO_COLOR) {
                return;
            }
            fade->state = FADE_ON | FADE_TO_COLOR;
        } else {
            if (fade->state & FADE_TO_CLEAR) {
                return;
            }
            fade->state = FADE_ON | FADE_TO_CLEAR;
        }
        sceVu0CopyVector(fade->from, fade->color);
        sceVu0CopyVector(fade->to, colors[idx][isClearing ^ 1]);
        sceVu0SubVector(fade->diff, fade->to, fade->from);
    }
    Timer_Start(&fade->timer, seconds, 0.0f, 1.0f);
}

void FxFade_GetColor(s32 *color) {
    color[0] = gFxFadeColor[0];
    color[1] = gFxFadeColor[1];
    color[2] = gFxFadeColor[2];
    color[3] = gFxFadeColor[3];
}

FxFadeWork *FxFade_GetWork(void) {
    return gFxFade;
}

s32 FxFade_IsOn(u32 idx) {
    Fade *fade;

    if (idx >= FX_FADE_MAX) {
        idx = 0;
    }
    fade = &gFxFade->fade[idx];
    return fade->state & FADE_ON;
}
