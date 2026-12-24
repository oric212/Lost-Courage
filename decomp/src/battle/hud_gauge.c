#include "common.h"
#include "battle/battle_hud.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/hud_env.h"
#include "battle/hud_gauge.h"
#include "gfx/sprite.h"
#include "sys/lib.h"

#define HUD_TEX_ADDR 0x2A00
#define HUD_CLUT_ADDR 0x2C80
#define HUD_DRAW(files, sprite) \
    Sprite_Draw((SpriteTex *)(files)->unk8, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0)

#define HEALTH_BAR 10000
#define HEALTH_WIDTH 143
#define KI_WIDTH 23

typedef struct {
    s32 health;
} FighterStats;

FighterStats *func_00203CC0(s32 fighter);
s32 func_0020B760(s32 fighter); /* 1: is being hit, guess */

void HudState_Reset(BattleHudState *state) {
    state->unk690[0] = 0;
    state->unk690[1] = 0;
    state->unk690[2] = 0;
    state->healthState = 0;
    state->healthShown = 0;
    state->healthLast = 0;
    state->lampAlpha[0] = 0;
    state->lampAlpha[1] = 0;
    state->lampAlpha[2] = 0;
    state->lampAlpha[3] = 0;
    state->lampAlpha[4] = 0;
    state->lampAlpha[5] = 0;
    state->lampAlpha[6] = 0;
    state->kiState = 0;
    state->kiShown = 0;
    state->kiLast = 0;
    state->kiWait = 0;
    state->lightAlpha[0] = 0;
    state->lightAlpha[1] = 0;
    state->lightAlpha[2] = 0;
    state->lightAlpha[3] = 0;
    state->lightAlpha[4] = 0;
    state->lightState[0] = 0;
    state->lightState[1] = 0;
    state->lightState[2] = 0;
    state->lightState[3] = 0;
    state->lightState[4] = 0;
    state->unk6FC = 0;
    state->unk700 = 0;
    state->unk704 = 0;
}

void *Battle_GetFaceFile(s32 side, s32 member) {
    return Battle_GetSide(side)->member[member].faceFile;
}

void *Battle_GetFace(s32 side, s32 member) {
    return Battle_GetSide(side)->member[member].face;
}

void HudShake_Update(HudShake *shake) {
    f32 sign[2];

    if (shake->power > 0.0f) {
        if (rand() & 1) {
            sign[0] = -1.0f;
        } else {
            sign[0] = 1.0f;
        }
        if (rand() & 1) {
            sign[1] = -1.0f;
        } else {
            sign[1] = 1.0f;
        }
        shake->x = (rand() / 2147483520.0f * 0.5f + 0.5f) * 20.0f * shake->power * sign[0];
        shake->y = (rand() / 2147483520.0f * 0.5f + 0.5f) * 20.0f * shake->power * sign[1];
        if (shake->x > 5.0f) {
            shake->x = 5.0f;
        }
        if (shake->x < -5.0f) {
            shake->x = -5.0f;
        }
        if (shake->y > 5.0f) {
            shake->y = 5.0f;
        }
        if (shake->y < -5.0f) {
            shake->y = -5.0f;
        }
    } else {
        shake->x = 0.0f;
        shake->y = 0.0f;
    }
    shake->power -= 0.0333333334f;
    if (shake->power < 0.0f) {
        shake->power = 0.0f;
    }
}

void HudShake_Start(HudShake *shake, f32 power) {
    if (shake->power < power) {
        shake->power = power;
    }
}

void HudClock_Draw(void) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSides()->clock;

    HUD_DRAW(files, sprite);
}

s32 HudClock_Update(void) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSides()->clock;
    s32 shown = 0;
    u32 unit[7] = { 1, 10, 100, 1000, 10000, 100000, 1000000 };
    /* 0..9, no limit, empty */
    static const SpriteUv sClockUv[] = {
        { 0, 0, 32, 32, 0 },    { 32, 0, 64, 32, 0 },   { 64, 0, 96, 32, 0 },   { 96, 0, 128, 32, 0 },
        { 0, 32, 32, 64, 0 },   { 32, 32, 64, 64, 0 },  { 64, 32, 96, 64, 0 },  { 96, 32, 128, 64, 0 },
        { 0, 64, 32, 96, 0 },   { 32, 64, 64, 96, 0 },  { 64, 64, 128, 96, 0 }, { 96, 96, 128, 128, 0 },
    };
    s32 flags = 0;
    s32 time = -1;
    s32 digits = 3;
    s32 isStarted = 0;
    s32 width;
    s32 height;
    s32 digit;
    s32 i;
    s32 j;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 5);
    if (gBattle->setup.unk8 != 0) {
        time = Battle_GetTimeLeft();
        shown = time;
        if (time < 100) {
            digits = 2;
            if (time < 10) {
                digits = 1;
                flags = time < 4 ? 0x800000 : 0x400000;
            }
        }
    }
    Sprite_InitTexture(sprite, 1, (SpriteTex *)files->unk8, 3);
    SpriteTex_GetSize((SpriteTex *)files->unk8, 3, &width, &height);
    sprite->rect.y0 = 0;
    sprite->rect.y1 = height;
    if (time < 0) {
        sprite[1].uv = *(sClockUv + 10);
        Sprite_FitUv(&sprite[1], 0);
        Sprite_MoveAll(&sprite[1], 0, (512 - (sClockUv[10].u1 - sClockUv[10].u0)) >> 1, 5);
    } else {
        for (i = digits, j = 1; i > 0; i--, j++) {
            digit = time / unit[i - 1];
            if ((digit == 0 && isStarted) || (i == 1 && shown == 0)) {
                sprite[j].uv = *(sClockUv + 0);
            } else if (digit != 0) {
                time -= digit * unit[i - 1];
                sprite[j].uv = *(sClockUv + digit);
                isStarted = 1;
            } else {
                sprite[j].uv = *(sClockUv + 11);
            }
            Sprite_FitUv(&sprite[j], 0);
            sprite[j].flags = flags | SPRITE_USED;
        }
        switch (digits) {
        case 3:
            Sprite_MoveAll(&sprite[1], 0, 224, 4);
            break;
        case 2:
            Sprite_MoveAll(&sprite[1], 0, 233, 4);
            break;
        case 1:
            Sprite_MoveAll(&sprite[1], 0, (512 - (sClockUv[0].u1 - sClockUv[0].u0)) >> 1, 4);
            break;
        }
        Sprite_MoveAll(&sprite[2], 1, 15, 0);
    }
    Sprite_TransformNum(sprite, 1, 5);
    return 1;
}

/* Draws the picture only inside the shape behind it. */
#define HUD_DRAW_CUT(files, sprite) \
    Sprite_ClearAlpha(&(sprite)[1], 1); \
    HudEnv_BeginMark(); \
    HUD_DRAW(files, sprite); \
    HudEnv_EndMark()

void HudHealth_Draw(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(side)->health;

    HUD_DRAW(files, sprite);
    if (sprite[2].flags & SPRITE_USED) {
        HUD_DRAW_CUT(files, &sprite[2]);
    }
    if (sprite[5].flags & SPRITE_USED) {
        HUD_DRAW_CUT(files, &sprite[5]);
    }
    if (sprite[8].flags & SPRITE_USED) {
        HUD_DRAW_CUT(files, &sprite[8]);
    }
    if (sprite[11].flags & SPRITE_USED) {
        HUD_DRAW_CUT(files, &sprite[11]);
    }
    HUD_DRAW(files, &sprite[14]);
}

void HudHealth_SetBar(Sprite *dst, Sprite *frame, BattleHudState *state, s32 value, s32 shown, s32 fade, s32 shownFade,
                      s32 flags) {
    f32 part = value / 10000.0f;
    f32 shownPart = shown / 10000.0f;
    s32 cut;

    if (state->healthState != 0 && value != shown) {
        dst[1] = *frame;
        SpriteUv_Set(&dst[1].uv, 0, 0, 154, 12, 7);
        dst[1].flags = 0x20000 | SPRITE_USED;
        dst[1].color.a >>= shownFade;
        dst[0] = *frame;
        SpriteUv_Set(&dst[0].uv, 0, 48, 154, 60, 7);
        dst[0].flags |= SPRITE_CONTEXT2;
        cut = 143.0f - shownPart * 143.0f;
        dst[0].rect.x0 += HEALTH_WIDTH;
        dst[0].rect.x0 -= cut;
        dst[0].rect.x1 += HEALTH_WIDTH;
        dst[0].rect.x1 -= cut;
    }
    dst[4] = *frame;
    SpriteUv_Set(&dst[4].uv, 0, 0, 154, 12, 7);
    dst[4].flags |= flags;
    dst[4].color.a >>= fade;
    dst[3] = *frame;
    SpriteUv_Set(&dst[3].uv, 0, 48, 154, 60, 7);
    dst[3].flags |= SPRITE_CONTEXT2;
    cut = HEALTH_WIDTH - (s32)(part * 143.0f);
    dst[3].rect.x0 += HEALTH_WIDTH;
    dst[3].rect.x0 -= cut;
    dst[3].rect.x1 += HEALTH_WIDTH;
    dst[3].rect.x1 -= cut;
}

#ifdef NON_MATCHING
void HudHealth_Update(BattleHud *hud, s32 side, s32 fighter) {
    FighterStats *stats = func_00203CC0(fighter);
    BattleHudState *state = &hud->state[side];
    Sprite *sprite = BattleHud_GetSide(side)->health;
    s32 color[10] = {
        0x40000, 0x80000, 0x80000, 0x10000, 0x10000, 0x10000, 0x10000, 0x100000, 0x100000, 0x100000,
    };
    s32 bars;
    s32 shownBars;
    s32 rest;
    s32 shownRest;
    s32 idx;
    s32 flags;
    s32 i;
    Sprite *lamp;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 29);
    SpriteUv_Set(&sprite->uv, 0, 0, 154, 12, 7);
    Sprite_FitUv(sprite, 0);
    Sprite_Move(sprite, 64, 10);
    switch (state->healthState) {
    case 0:
        if (func_0020B760(fighter)) {
            state->healthState = 1;
        }
        if (state->healthLast == stats->health) {
            state->healthShown = stats->health;
        } else {
            state->healthShown = state->healthLast;
        }
        break;
    case 1:
        if (!func_0020B760(fighter)) {
            state->healthState = 2;
        }
        break;
    case 2:
        state->healthShown -= 300;
        if (state->healthShown <= stats->health) {
            state->healthState = 0;
        }
        if (stats->health < state->healthLast) {
            state->healthShown = state->healthLast;
            state->healthState = 1;
        }
        break;
    }
    state->healthLast = stats->health;
    bars = stats->health / HEALTH_BAR;
    shownBars = state->healthShown / HEALTH_BAR;
    rest = stats->health - bars * HEALTH_BAR;
    shownRest = state->healthShown - shownBars * HEALTH_BAR;
    if (rest == 0 && bars != 0) {
        bars--;
        rest = HEALTH_BAR;
    }
    if (shownRest == 0 && shownBars != 0) {
        shownBars--;
        shownRest = HEALTH_BAR;
    }
    if (bars >= 9) {
        idx = 9;
        flags = color[9];
    } else {
        idx = bars;
        flags = color[bars];
    }
    if (bars == shownBars) {
        if (bars != 0) {
            HudHealth_SetBar(&sprite[2], sprite, state, HEALTH_BAR, HEALTH_BAR, 1, 0, color[idx - 1]);
        }
        HudHealth_SetBar(&sprite[8], sprite, state, rest, shownRest, 0, 0, flags);
    } else if (shownBars - bars < 0) {
        if (bars != 0) {
            HudHealth_SetBar(&sprite[2], sprite, state, HEALTH_BAR, HEALTH_BAR, 1, 0, color[idx - 1]);
        }
        HudHealth_SetBar(&sprite[8], sprite, state, rest, shownRest, 0, 0, flags);
    } else if (shownBars - bars == 1) {
        HudHealth_SetBar(&sprite[2], sprite, state, rest, HEALTH_BAR, 0, 1, flags);
        HudHealth_SetBar(&sprite[8], sprite, state, 0, shownRest, 0, 0, flags);
    } else {
        HudHealth_SetBar(&sprite[2], sprite, state, 0, HEALTH_BAR, 0, 1, color[0]);
        HudHealth_SetBar(&sprite[8], sprite, state, 0, shownRest, 0, 0, color[0]);
    }
    for (i = 0; i < 7; i++) {
        lamp = &sprite[14 + i];
        if (i < bars) {
            state->lampAlpha[i] += 8;
            if (state->lampAlpha[i] > 0x80) {
                state->lampAlpha[i] = 0x80;
            }
        } else {
            state->lampAlpha[i] -= 8;
            if (state->lampAlpha[i] < 0) {
                state->lampAlpha[i] = 0;
            }
        }
        SpriteUv_Set(&lamp->uv, 0, 16, 13, 24, 7);
        Sprite_FitUv(lamp, 0);
        Sprite_Move(lamp, 71 + i * 9, 6);
    }
    lamp = &sprite[21];
    i = 0;
    while (1) {
        if (state->lampAlpha[i] > 0) {
            *lamp = sprite[14 + i];
            lamp->flags |= 0x10000;
            lamp->color.a = state->lampAlpha[i];
        }
        lamp++;
        i++;
        if (i >= 7) {
            break;
        }
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 29);
    }
    Sprite_TransformNum(sprite, 1, 29);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/hud_gauge", HudHealth_Update);
#endif

void HudKi_Draw(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(side)->ki;
    s32 i;

    for (i = 0; i < 5; i++) {
        HUD_DRAW(files, &sprite[i * 11]);
        Sprite_ClearAlpha(&sprite[i * 11], 1);
        HudEnv_BeginMark();
        HUD_DRAW(files, &sprite[i * 11 + 2]);
        HudEnv_EndMark();
        Sprite_ClearAlpha(&sprite[i * 11], 1);
        HudEnv_BeginMark();
        HUD_DRAW(files, &sprite[i * 11 + 5]);
        HudEnv_EndMark();
        Sprite_ClearAlpha(&sprite[i * 11], 1);
        HudEnv_BeginMark();
        HUD_DRAW(files, &sprite[i * 11 + 8]);
        HudEnv_EndMark();
    }
    HudEnv_SetBlendAdd();
    HUD_DRAW(files, &sprite[55]);
    HudEnv_ResetBlendAdd();
}

void HudKi_SetBar(Sprite *dst, BattleHudState *state, s32 value, s32 shown, s32 blast, s32 x, s32 y, s32 max,
                  s32 blastMax, s32 flags) {
    f32 part = value / (f32)max;
    f32 shownPart = shown / (f32)max;
    f32 blastPart = blast / (f32)blastMax;
    s32 cut;

    SpriteUv_Set(&dst->uv, 0, 32, 29, 39, 7);
    Sprite_FitUv(dst, 0);
    Sprite_Move(dst, x, y);
    if (value == 0 && shown == 0) {
        dst->flags |= flags;
        return;
    }
    if (state->kiState != 0 && value != shown && shown != 0) {
        dst[3] = dst[0];
        dst[3].flags |= 0x20000;
        dst[2] = dst[0];
        dst[2].flags |= SPRITE_CONTEXT2;
        cut = 23.0f - shownPart * 23.0f;
        dst[2].rect.x0 += KI_WIDTH;
        dst[2].rect.x0 -= cut;
        dst[2].rect.x1 += KI_WIDTH;
        dst[2].rect.x1 -= cut;
    }
    if (blast != 0) {
        dst[9] = dst[0];
        dst[9].flags |= 0x100000;
        dst[8] = dst[0];
        dst[8].flags |= SPRITE_CONTEXT2;
        cut = 23.0f - blastPart * 23.0f;
        dst[8].rect.x0 += KI_WIDTH;
        dst[8].rect.x0 -= cut;
        dst[8].rect.x1 += KI_WIDTH;
        dst[8].rect.x1 -= cut;
    }
    dst[6] = dst[0];
    dst[6].flags |= 0x10000;
    dst[5] = dst[0];
    dst[5].flags |= SPRITE_CONTEXT2;
    cut = KI_WIDTH - (s32)(part * 23.0f);
    dst[5].rect.x0 += KI_WIDTH;
    dst[5].rect.x0 -= cut;
    dst[5].rect.x1 += KI_WIDTH;
    dst[5].rect.x1 -= cut;
    dst->flags |= flags;
}
