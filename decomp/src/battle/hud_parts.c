#include "common.h"
#include "battle/battle_hud.h"
#include "battle/battle_work.h"
#include "battle/hud_env.h"
#include "battle/hud_gauge.h"
#include "battle/hud_parts.h"
#include "gfx/sprite.h"
#include "sys/lib.h"

#define HUD_TEX_ADDR 0x2A00
#define HUD_CLUT_ADDR 0x2C80
#define HUD_DRAW(files, sprite) \
    Sprite_Draw((SpriteTex *)(files)->unk8, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0)

#define MAX(a, b) ((a) > (b) ? (a) : (b))

#define POWER_BAR 6000
#define BLAST_BAR 100000

typedef struct {
    u8 unk0[0x58];
    SpriteTex *portrait;
    u8 unk5C[0xA94];
    s32 flags;
    u8 unkAF4[0x17A8C];
} HudChar; /* 0x18580 */

typedef struct {
    s32 value;
    s32 max;
} HudPart;

extern HudChar **D_00387A40;

void func_0029BAC0(HudTimer *timer, f32 seconds, f32 start, f32 end);
s32 func_0029BAF8(HudTimer *timer); /* 1: is over */
s32 func_0020B108(s32 fighter);
s32 func_00208700(s32 fighter);
s32 func_0020BFE8(s32 fighter);
s32 func_0020C688(s32 fighter);
s32 func_0020C6D0(s32 fighter);
s32 func_0020C730(s32 fighter);
s32 func_0020C820(s32 fighter);
s32 func_0020C780(s32 fighter);
s32 func_0020C7D0(s32 fighter);
s32 func_0020B020(s32 fighter);
s32 func_0020C2E0(s32 fighter);
s32 func_0020C638(s32 fighter);
s32 rand(void);
HudPart *func_00203D08(s32 fighter);
s32 func_0020C5A8(s32 fighter);
s32 func_0020A5C0(s32 fighter);
f32 func_0030D498(f32 angle); /* sine */
void func_0029D548(void); /* keeps the matrix */
void func_0029D580(s32 num);
s32 func_0011A5F8(void);
s32 func_00117488(void);
s32 func_0020B6E0(s32 fighter);
s32 func_0020B7E0(s32 fighter);

#ifdef NON_MATCHING
void HudKi_Update(BattleHud *hud, s32 side, s32 fighter) {
    FighterStats *stats = func_00203CC0(fighter);
    BattleHudState *state = &hud->state[side];
    Sprite *sprite = BattleHud_GetSide(side)->ki;
    s32 bars;
    s32 rest;
    s32 shownRest;
    s32 powerRest;
    s32 isAll;
    s32 litNum;
    s32 barNum = 5;
    s32 max = stats->kiMax / barNum;
    s32 shownBars;
    s32 powerBars;
    s32 powerMax = POWER_BAR;
    s32 flags;
    s32 x;
    s32 i;
    s32 j;
    Sprite *bar;

    if (state->kiState != 2 && state->kiLast > stats->ki) {
        state->kiWait = 0;
    }
    switch (state->kiState) {
    case 0:
        state->kiWait = 0;
        if (stats->ki < state->kiLast) {
            state->kiState = 1;
        }
        if (state->kiLast != stats->ki) {
            state->kiShown = state->kiLast;
        } else {
            state->kiShown = stats->ki;
        }
        break;
    case 1:
        if (state->kiWait++ >= 7) {
            state->kiState = 2;
        }
        break;
    case 2:
        state->kiShown -= 2500;
        if (state->kiShown <= stats->ki) {
            state->kiState = 0;
        }
        break;
    }
    state->kiLast = stats->ki;

    bars = stats->ki / max;
    rest = stats->ki - bars * max;
    shownBars = state->kiShown / max;
    powerBars = stats->power / powerMax;
    powerRest = stats->power - powerBars * powerMax;
    shownRest = state->kiShown - shownBars * max;
    if (rest == 0 && bars != 0) {
        rest = max;
        bars--;
    }
    if (func_0020B108(fighter)) {
        litNum = func_00208700(fighter) / max;
    } else {
        litNum = 0;
    }
    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 61);
    x = 64;
    if (func_0020BFE8(fighter)) {
        for (j = 0; j < 5; j++) {
            state->lightState[j] = 0;
        }
        isAll = 0;
    } else {
        isAll = 1;
        for (i = 0; i < 5; i++) {
            if (state->lightState[i] != 2) {
                isAll = 0;
                break;
            }
        }
    }
    if (isAll) {
        if (func_0029BAF8(&state->kiTimer)) {
            if (state->kiTimer.value == 1.0f) {
                func_0029BAC0(&state->kiTimer, 0.7f, 1.0f, 0.5f);
            } else {
                func_0029BAC0(&state->kiTimer, 0.7f, 0.5f, 1.0f);
            }
        }
    } else {
        func_0029BAC0(&state->kiTimer, 0.7f, 0.01f, 1.0f);
        state->kiTimer.value = 0.0f;
    }
    for (i = 0; i < 5; i++) {
        bar = &sprite[i * 11];
        flags = (i < litNum) ? 0x40000 : 0;
        if (stats->power != 0) {
            if (powerBars == i) {
                HudKi_SetBar(bar, state, max, 0, powerRest, x, 27, max, powerMax, flags);
            } else if (i < powerBars) {
                HudKi_SetBar(bar, state, max, 0, powerMax, x, 27, max, powerMax, flags);
            } else {
                HudKi_SetBar(bar, state, max, 0, 0, x, 27, max, powerMax, flags);
            }
        } else if (bars == i) {
            if (shownBars == i) {
                HudKi_SetBar(bar, state, rest, shownRest, 0, x, 27, max, powerMax, flags);
            } else if (i < shownBars) {
                HudKi_SetBar(bar, state, rest, max, 0, x, 27, max, powerMax, flags);
            } else {
                HudKi_SetBar(bar, state, rest, 0, 0, x, 27, max, powerMax, flags);
            }
        } else if (i < bars) {
            HudKi_SetBar(bar, state, max, 0, 0, x, 27, max, powerMax, flags);
        } else {
            if (shownBars == i) {
                HudKi_SetBar(bar, state, 0, shownRest, 0, x, 27, max, powerMax, flags);
            } else if (i < shownBars) {
                HudKi_SetBar(bar, state, 0, max, 0, x, 27, max, powerMax, flags);
            } else {
                HudKi_SetBar(bar, state, 0, 0, 0, x, 27, max, powerMax, flags);
            }
        }
        if (stats->ki - i * max >= max) {
            if (stats->power != 0) {
                if (i < powerBars) {
                    SpriteUv_Set(&sprite[55 + i].uv, 0, 22, 64, 42, 18);
                    Sprite_FitUv(&sprite[55 + i], 0);
                    Sprite_Move(&sprite[55 + i], x - 14, 21);
                } else {
                    SpriteUv_Set(&sprite[55 + i].uv, 0, 0, 64, 20, 18);
                    Sprite_FitUv(&sprite[55 + i], 0);
                    Sprite_Move(&sprite[55 + i], x - 14, 21);
                }
            } else {
                SpriteUv_Set(&sprite[55 + i].uv, 0, 0, 64, 20, 18);
                Sprite_FitUv(&sprite[55 + i], 0);
                Sprite_Move(&sprite[55 + i], x - 14, 21);
            }
            switch (state->lightState[i]) {
            case 0:
                state->lightAlpha[i] = 100;
                state->lightState[i] = 1;
                break;
            case 1:
                state->lightAlpha[i] -= 6;
                if (state->lightAlpha[i] < 0) {
                    state->lightAlpha[i] = 0;
                    state->lightState[i] = 2;
                }
                break;
            default:
                state->lightAlpha[i] = 0;
                break;
            }
            if (isAll && state->kiTimer.value > 0.0f) {
                state->lightAlpha[i] = (u8)(u32)(state->kiTimer.value * 45.0f);
            }
            if (state->lightAlpha[i] != 0) {
                sprite[55 + i].color.a = state->lightAlpha[i];
            } else {
                sprite[55 + i].flags = 0;
            }
        } else {
            state->kiTimer.value = 0.0f;
            SpriteUv_Set(&sprite[55 + i].uv, 0, 0, 64, 20, 18);
            Sprite_FitUv(&sprite[55 + i], 0);
            Sprite_Move(&sprite[55 + i], x - 14, 21);
            state->lightAlpha[i] = MAX(state->lightAlpha[i] - 6, 0);
            if (state->lightAlpha[i] != 0) {
                sprite[55 + i].color.a = state->lightAlpha[i];
            } else {
                sprite[55 + i].flags = 0;
            }
            state->lightState[i] = 0;
        }
        x += 25;
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 61);
    }
    Sprite_TransformNum(sprite, 1, 61);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/hud_parts", HudKi_Update);
#endif

void HudBlast_Draw(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(side)->blast;

    if (sprite[6].flags & SPRITE_USED) {
        HudEnv_SetBlendAdd();
        HUD_DRAW(files, &sprite[6]);
        HudEnv_ResetBlendAdd();
    }
    HUD_DRAW(files, sprite);
    if (sprite[8].flags & SPRITE_USED) {
        HudEnv_SetBlendAdd();
        HUD_DRAW(files, &sprite[8]);
        HudEnv_ResetBlendAdd();
    }
    if (sprite[10].flags & SPRITE_USED) {
        HUD_DRAW(files, &sprite[10]);
        Sprite_ClearAlpha(&sprite[13], 1);
        HudEnv_BeginMark();
        HUD_DRAW(files, &sprite[12]);
        HudEnv_EndMark();
    }
}

void HudBlast_SetNumber(Sprite *sprite, s32 num, s32 unused, s32 x, s32 y) {
    SpriteUv uv[8] = {
        { 0, 0, 32, 32, 13 },  { 32, 0, 64, 32, 13 },  { 64, 0, 96, 32, 13 },  { 96, 0, 128, 32, 13 },
        { 0, 32, 32, 64, 13 }, { 32, 32, 64, 64, 13 }, { 64, 32, 96, 64, 13 }, { 96, 32, 128, 64, 13 },
    };

    sprite->uv = *(uv + num);
    Sprite_FitUv(sprite, 0);
    sprite->flags |= SPRITE_NO_FLIP;
    Sprite_Move(sprite, x, y);
}

void HudBlast_SetBar(Sprite *sprite, f32 part) {
    s32 cut;

    SpriteUv_Set(&sprite->uv, 160, 0, 181, 16, 7);
    Sprite_FitUv(sprite, 0);
    Sprite_Move(sprite, 46, 42);
    sprite[3] = sprite[0];
    sprite[3].flags |= 0x10000;
    sprite[2] = sprite[0];
    SpriteUv_Set(&sprite[2].uv, 192, 0, 213, 16, 7);
    sprite[2].flags |= SPRITE_CONTEXT2;
    cut = 16 - (s32)(part * 16.0f);
    sprite[2].rect.y0 -= 16;
    sprite[2].rect.y0 += cut;
    sprite[2].rect.y1 -= 16;
    sprite[2].rect.y1 += cut;
}

#ifdef NON_MATCHING
void HudBlast_Update(BattleHud *hud, s32 side, s32 fighter) {
    BattleHudFiles *files = BattleHud_GetFiles();
    FighterStats *stats = func_00203CC0(fighter);
    BattleHudState *state = &hud->state[side];
    Sprite *sprite = BattleHud_GetSide(side)->blast;
    s32 num;
    s32 rest;
    s32 i;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 15);
    num = stats->blast / BLAST_BAR;
    rest = stats->blast - num * BLAST_BAR;
    HudBlast_SetNumber(sprite, num, 7, 16, 34);
    if (state->blastNum < num) {
        state->blastAlpha = 0x80;
    }
    state->blastNum = num;
    state->blastAlpha = MAX(state->blastAlpha - 16, 0);
    if (stats->blast == stats->blastMax) {
        if (func_0029BAF8(&state->blastTimer)) {
            if (state->blastTimer.value == 1.0f) {
                func_0029BAC0(&state->blastTimer, 1.5f, 1.0f, 0.0f);
            } else {
                func_0029BAC0(&state->blastTimer, 1.5f, 0.0f, 1.0f);
            }
        }
        sprite[6] = sprite[0];
        sprite[6].uv.tex = 19;
        sprite[6].color.a = (s32)(state->blastTimer.value * 127.0f);
    } else {
        func_0029BAC0(&state->blastTimer, 1.5f, 0.0f, 1.0f);
    }
    if (state->blastAlpha > 0) {
        sprite[8] = sprite[0];
        sprite[8].uv.tex = 19;
        sprite[8].color.a = state->blastAlpha;
    }
    if (state->unk690[1] & 1) {
        HudBlast_SetBar(&sprite[10], rest / 100000.0f);
    }
    for (i = 0; i < 4; i++) {
        if (state->signPos[i].x > 0) {
            Sprite_InitTexture(&sprite[1 + i], 0, (SpriteTex *)files->unk8, 14 + i);
            Sprite_Move(&sprite[1 + i], state->signPos[i].x + 7, (&state->signPos[i].x)[1] - 3);
            if ((state->unk690[2] >> (i + 1)) & 1) {
                sprite[1 + i].color.r = 22;
                sprite[1 + i].color.g = 22;
                sprite[1 + i].color.b = 22;
            }
        } else {
            sprite[1 + i].flags = 0;
        }
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 15);
    }
    Sprite_TransformNum(sprite, 1, 15);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/hud_parts", HudBlast_Update);
#endif

void HudState_Slide(BattleHudState *state, s32 fighter) {
    func_0020C688(fighter);
    state->isShown = 1;
    if (func_0020C6D0(fighter)) {
        state->isShown = 0;
    }
    if (state->isShown) {
        state->slideX += 64;
        if (state->slideX > 0) {
            state->slideX = 0;
        }
    } else {
        state->slideX -= 64;
        if (state->slideX < -256) {
            state->slideX = -256;
        }
    }
}

void HudState_GetSigns(BattleHudState *state, s32 fighter) {
    FighterStats *stats = func_00203CC0(fighter);
    s32 time;

    state->unk690[0] = 0;
    state->unk690[1] = 0;
    state->unk690[2] = 0;
    if (stats->blast != stats->blastMax) {
        state->unk690[0]++;
        state->unk690[1] |= 1;
    }
    time = func_0020C730(fighter);
    if (time != 0) {
        state->unk690[0]++;
        state->unk690[1] |= 2;
        if (time < 0) {
            state->unk690[2] |= 2;
        }
    }
    time = func_0020C820(fighter);
    if (time != 0) {
        state->unk690[0]++;
        state->unk690[1] |= 4;
        if (time < 0) {
            state->unk690[2] |= 4;
        }
    }
    time = func_0020C780(fighter);
    if (time != 0) {
        state->unk690[0]++;
        state->unk690[1] |= 8;
        if (time < 0) {
            state->unk690[2] |= 8;
        }
    }
    time = func_0020C7D0(fighter);
    if (time != 0) {
        state->unk690[0]++;
        state->unk690[1] |= 16;
        if (time < 0) {
            state->unk690[2] |= 16;
        }
    }
}

void HudState_WarnHealth(BattleHudState *state, s32 fighter) {
    FighterStats *stats = func_00203CC0(fighter);

    if (stats->health < 10000) {
        if (state->healthTimer.value == 0.0f) {
            func_0029BAC0(&state->healthTimer, 0.5f, 0.2f, 1.0f);
        }
        if (func_0029BAF8(&state->healthTimer)) {
            if (state->healthTimer.value == 1.0f) {
                func_0029BAC0(&state->healthTimer, 0.5f, 1.0f, 0.2f);
            } else {
                func_0029BAC0(&state->healthTimer, 0.5f, 0.2f, 1.0f);
            }
        }
    } else if (state->healthTimer.value != 0.0f) {
        if (func_0029BAF8(&state->healthTimer)) {
            if (state->healthTimer.value == 1.0f) {
                func_0029BAC0(&state->healthTimer, 0.5f, 1.0f, 0.0f);
            } else if (state->healthTimer.value != 0.0f) {
                func_0029BAC0(&state->healthTimer, 0.5f, 0.2f, 1.0f);
            }
        }
    }
}

void HudShake_Hit(HudShake *shake, s32 fighter) {
    s32 damage = func_0020B6E0(fighter);
    f32 power;

    if (func_0020B7E0(fighter)) {
        memset(shake, 0, sizeof(HudShake));
        power = 0.25f;
        if (damage < 10000) {
            if (damage > 1000) {
                power = (damage - 0.1f) / 9998.9f;
                power = power * 0.15000001f + 0.1f;
            } else {
                power = 0.1f;
            }
        }
        HudShake_Start(shake, power);
    }
    HudShake_Update(shake);
}

#ifdef NON_MATCHING
void HudFrame_SetFlames(Sprite *dst, Sprite *frame, f32 alpha, f32 alpha2) {
    SpriteUv uv[8] = {
        { 0, 0, 64, 64, 6 },   { 64, 0, 128, 64, 6 },   { 128, 0, 192, 64, 6 },   { 192, 0, 256, 64, 6 },
        { 0, 64, 64, 128, 6 }, { 64, 64, 128, 128, 6 }, { 128, 64, 192, 128, 6 }, { 192, 64, 256, 128, 6 },
    };
    HudShake shake;
    s32 n;
    s32 i;

    for (i = 0; i < 9; i++) {
        while (1) {
            n = rand() % 8;
            if (dst[i].uv.u0 != uv[n].u0 || dst[i].uv.u1 != uv[n].u1 || dst[i].uv.v0 != uv[n].v0 ||
                dst[i].uv.v1 != uv[n].v1) {
                break;
            }
        }
        dst[i].uv = *(uv + n);
        memset(&shake, 0, sizeof(shake));
        HudShake_Start(&shake, 0.15f);
        HudShake_Update(&shake);
        dst[i].flags = SPRITE_USED | SPRITE_CONTEXT2;
        if (i < 6) {
            dst[i].rect.x0 = (frame->rect.x0 + 4) + shake.x + (i % 6) * 32;
            dst[i].rect.x1 = (frame->rect.x0 + 68) + shake.x + (i % 6) * 32;
            dst[i].rect.y0 = (frame->rect.y0 - 4) + shake.y;
            dst[i].rect.y1 = (frame->rect.y0 + 60) + shake.y;
        } else {
            dst[i].rect.x0 = (frame->rect.x0 + 4) + shake.x + (i % 4) * 32;
            dst[i].rect.x1 = (frame->rect.x0 + 68) + shake.x + (i % 4) * 32;
            dst[i].rect.y0 = (frame->rect.y0 - 4) + shake.y + 20.0f;
            dst[i].rect.y1 = (frame->rect.y0 + 60) + shake.y + 20.0f;
        }
        dst[i].color.r = 128;
        dst[i].color.g = 128;
        dst[i].color.b = 128;
        dst[i].color.a = (u32)(alpha * 128.0f * alpha2);
    }
    dst[9].flags = SPRITE_USED | SPRITE_PLAIN | SPRITE_CONTEXT2;
    dst[9].rect.x0 = frame->rect.x0;
    dst[9].rect.x1 = frame->rect.x1;
    dst[9].rect.y0 = frame->rect.y0;
    dst[9].rect.y1 = frame->rect.y1;
    dst[9].color.r = 0;
    dst[9].color.g = 0;
    dst[9].color.b = 255;
    dst[9].color.a = (u32)(alpha * 44.0f * alpha2);
}
#else
/* its table and its 0.15f, in their places between the data of the other functions */
const SpriteUv D_0036C798[8] = {
    { 0, 0, 64, 64, 6 },   { 64, 0, 128, 64, 6 },   { 128, 0, 192, 64, 6 },   { 192, 0, 256, 64, 6 },
    { 0, 64, 64, 128, 6 }, { 64, 64, 128, 128, 6 }, { 128, 64, 192, 128, 6 }, { 192, 64, 256, 128, 6 },
};
__asm__(".section .lit4\n.globl D_00383E68\nD_00383E68: .word 0x3E199999\n.section .text");
INCLUDE_ASM("asm/nonmatchings/battle/hud_parts", HudFrame_SetFlames);
#endif

void HudFrame_Draw(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(side)->frame;

    Sprite_ClearAlpha(sprite, 1);
    HudEnv_BeginCutAlpha(0x53);
    HUD_DRAW(files, sprite);
    HudEnv_Unk10BCF8();
    HudEnv_BeginMarked();
    HUD_DRAW(files, &sprite[7]);
    HudEnv_EndMarked();
    HudEnv_BeginMarked();
    HUD_DRAW(files, &sprite[9]);
    HudEnv_EndMarked();
}

#ifdef NON_MATCHING
void HudFrame_Update(BattleHud *hud, s32 side, s32 fighter) {
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudState *state = &hud->state[side];
    Sprite *sprite = BattleHud_GetSide(side)->frame;
    s32 x;
    s32 i;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 20);
    Sprite_InitTexture(sprite, 0, (SpriteTex *)files->unk8, 4);
    if (state->healthTimer.value > 0.0f) {
        sprite[7] = sprite[0];
        sprite[7].color.r = 255;
        sprite[7].color.g = 0;
        sprite[7].color.b = 0;
        sprite[7].color.a = (u32)(state->healthTimer.value * 44.0f);
        sprite[7].flags |= SPRITE_PLAIN | SPRITE_CONTEXT2;
    } else {
        sprite[7].flags = 0;
    }
    {
        SpriteUv uv[2] = { { 0, 0, 38, 32, 5 }, { 48, 0, 94, 32, 5 } };

        if (state->unk690[1] & 1) {
            sprite[1].uv = uv[0];
            Sprite_FitUv(&sprite[1], 0);
            Sprite_Move(&sprite[1], 39, 38);
            x = sprite[1].rect.x1 - 20;
        } else {
            sprite[1].flags = 0;
            x = 39;
        }
        for (i = 1; i < 5; i++) {
            if ((state->unk690[1] >> i) & 1) {
                sprite[1 + i].uv = uv[1];
                Sprite_FitUv(&sprite[1 + i], 0);
                Sprite_Move(&sprite[1 + i], x, 38);
                (&state->signPos[i - 1])->x = x;
                (&state->signPos[i - 1])->y = 38;
                x += 28;
            } else {
                (&state->signPos[i - 1])->y = -1;
                (&state->signPos[i - 1])->x = -1;
                sprite[1 + i].flags = 0;
            }
        }
    }
    if (state->shake.x != 0.0f && state->shake.y != 0.0f) {
        Sprite_MoveAll(sprite, 0, state->shake.x, state->shake.y);
    }
    if (func_0020B020(fighter)) {
        state->flameAlpha += 16;
        if (state->flameAlpha > 128) {
            state->flameAlpha = 128;
        }
    } else {
        state->flameAlpha = MAX(state->flameAlpha - 16, 0);
    }
    if (state->flameAlpha > 0) {
        HudFrame_SetFlames(&sprite[9], sprite, state->flameAlpha / 128.0f, 1.0f);
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 20);
    }
    Sprite_TransformNum(sprite, 1, 20);
}
#else
const SpriteUv D_0036C7E8[2] = { { 0, 0, 38, 32, 5 }, { 48, 0, 94, 32, 5 } };
INCLUDE_ASM("asm/nonmatchings/battle/hud_parts", HudFrame_Update);
#endif

void HudPortrait_Draw(s32 side, s32 fighter) {
    BattleHudSide *sprites = BattleHud_GetSide(side);
    SpriteTex *tex = (*D_00387A40)[fighter].portrait;

    if (tex != NULL) {
        SpriteTex_Reset(tex);
        Sprite_Draw(tex, sprites->portrait, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    }
}

s32 HudPortrait_Update(BattleHud *hud, s32 side, s32 fighter) {
    Sprite *sprite = BattleHud_GetSide(side)->portrait;
    SpriteTex *tex = (*D_00387A40)[fighter].portrait;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 2);
    if (tex == NULL) {
        return 0;
    }
    Sprite_InitTexture(sprite, 0, tex, 0);
    Sprite_Move(sprite, 4, 0);
    if ((*D_00387A40)[fighter].flags & 0x40000) {
        sprite->color.r = 255;
        sprite->color.g = 96;
        sprite->color.b = 128;
        sprite->color.a = 128;
    } else {
        sprite->color.r = 128;
        sprite->color.g = 128;
        sprite->color.b = 128;
        sprite->color.a = 128;
    }
    sprite->flags |= SPRITE_NO_FLIP;
    if (side == 1) {
        sprite->uv.tex = 1;
    } else {
        sprite->uv.tex = 0;
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 2);
    }
    Sprite_TransformNum(sprite, 1, 2);
}

void HudTeam_Slide(BattleHudState *state, s32 fighter) {
    BattleSide *side = &gBattle->side[fighter];
    s32 num = func_0020C688(fighter);

    if (side->memberNum == 1) {
        state->isTeamShown = 0;
        state->teamX = -128;
        return;
    }
    state->teamLeft = num;
    if (num < 2) {
        state->isTeamShown = 0;
    } else {
        state->isTeamShown = 1;
    }
    if (func_0020C6D0(fighter)) {
        state->isTeamShown = 0;
    }
    if (state->isTeamShown) {
        state->teamX += 32;
        if (state->teamX > 0) {
            if (func_0020C2E0(fighter)) {
                state->faceAngle = 0.001f;
                state->unk73C = func_0020C2E0(fighter);
            }
            state->unk740 += 0.13962633f;
            if (state->unk740 > 3.1415926f) {
                state->unk740 -= 3.1415926f;
            }
            if (state->faceAngle != 0.0f) {
                state->faceAngle += 0.26179933547973633f;
                if (state->faceAngle >= 1.5707963f) {
                    state->faceAngle = 0.0f;
                }
            }
            state->teamX = 0;
        }
    } else {
        state->teamX -= 32;
        state->faceAngle = 0.0f;
        state->unk73C = 0;
        if (state->teamX < -128) {
            state->teamX = -128;
        }
    }
}

void HudTeam_Draw(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudSide *sprites = BattleHud_GetSide(side);

    HUD_DRAW(files, sprites->team);
}

void HudTeam_Update(BattleHud *hud, s32 side, s32 unused) {
    Sprite *sprite = BattleHud_GetSide(side)->team;
    BattleHudState *state = &hud->state[side];

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 3);
    SpriteUv_Set(&sprite[0].uv, 0, 0, 94, 32, 20);
    Sprite_FitUv(&sprite[0], 0);
    Sprite_Move(&sprite[0], 17, 63);
    if (state->teamLeft >= 3 && gBattle->setup.unk10 != 2) {
        SpriteUv_Set(&sprite[1].uv, 95, 0, 128, 32, 20);
        Sprite_FitUv(&sprite[1], 0);
        if (side == 0) {
            Sprite_Move(&sprite[1], 3, 63);
        } else {
            Sprite_Move(&sprite[1], 2, 63);
        }
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 3);
    }
    Sprite_TransformNum(sprite, 1, 3);
}

void HudFace_Draw(s32 side, s32 fighter) {
    BattleHudSide *sprites = BattleHud_GetSide(side);
    s32 member = func_0020C638(fighter);
    SpriteTex *tex;

    if (member >= 0) {
        tex = Battle_GetFace(fighter, member);
        if (tex != NULL) {
            SpriteTex_Reset(tex);
            Sprite_Draw(tex, sprites->face, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
        }
    }
}

s32 HudFace_Update(BattleHud *hud, s32 side, s32 unused) {
    Sprite *sprite = BattleHud_GetSide(side)->face;
    SpriteTex *tex = Battle_GetFaceFile(side, 0);

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 2);
    if (tex == NULL) {
        return 0;
    }
    Sprite_InitTexture(sprite, 0, tex, 0);
    Sprite_Move(sprite, 19, 63);
    sprite->flags |= SPRITE_NO_FLIP;
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 2);
    }
    Sprite_TransformNum(sprite, 1, 2);
}

void HudSign_Draw(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(side)->sign;

    if (sprite[0].flags & SPRITE_USED) {
        HUD_DRAW(files, &sprite[0]);
        Sprite_ClearAlpha(&sprite[3], 1);
        HudEnv_BeginMark();
        HUD_DRAW(files, &sprite[2]);
        HudEnv_EndMark();
    }
    if (sprite[5].flags & SPRITE_USED) {
        HUD_DRAW(files, &sprite[5]);
        Sprite_ClearAlpha(&sprite[8], 1);
        HudEnv_BeginMark();
        HUD_DRAW(files, &sprite[7]);
        HudEnv_EndMark();
    }
    if (sprite[10].flags & SPRITE_USED) {
        HudEnv_SetBlendAdd();
        HUD_DRAW(files, &sprite[10]);
        HudEnv_ResetBlendAdd();
    }
}

void HudSign_SetBar(Sprite *dst, s32 kind, s32 x, s32 y, f32 part) {
    s32 width[2] = { 48, 32 };
    SpriteUv uv[2] = { { 0, 0, 50, 3, 21 }, { 64, 0, 102, 7, 21 } };
    s32 cut;

    dst->uv = *(uv + kind);
    Sprite_FitUv(dst, 0);
    Sprite_Move(dst, x, y);
    dst[3] = dst[0];
    dst[3].flags |= 0x10000;
    dst[2] = dst[0];
    dst[2].flags |= SPRITE_CONTEXT2;
    cut = width[kind] - (s32)(width[kind] * part);
    dst[2].rect.x0 += width[kind];
    dst[2].rect.x0 -= cut;
    dst[2].rect.x1 += width[kind];
    dst[2].rect.x1 -= cut;
}

void HudSign_Update(BattleHud *hud, s32 side, s32 fighter) {
    HudPart *part = func_00203D08(fighter);
    Sprite *sprite = BattleHud_GetSide(side)->sign;
    BattleHudState *state = &hud->state[side];

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 12);
    HudSign_SetBar(&sprite[0], 0, 52, 68, (f32)part->value / (f32)part->max);
    HudSign_SetBar(&sprite[5], 1, 52, 74, func_0020C5A8(fighter) / 100000.0f);
    if (func_0020C5A8(fighter) == 100000) {
        if (state->signStep == 0) {
            func_0029BAC0(&state->signTimer, 0.7f, 1.0f, 0.2f);
            state->signStep++;
        } else if (func_0029BAF8(&state->signTimer)) {
            if (state->signTimer.value == 1.0f) {
                func_0029BAC0(&state->signTimer, 0.7f, 1.0f, 0.2f);
            } else {
                func_0029BAC0(&state->signTimer, 0.7f, 0.2f, 1.0f);
            }
        }
        SpriteUv_Set(&sprite[10].uv, 0, 44, 64, 64, 18);
        Sprite_FitUv(&sprite[10], 0);
        Sprite_Move(&sprite[10], 38, 68);
        sprite[10].color.a = (u32)(state->signTimer.value * 100.0f);
    } else {
        state->signStep = 0;
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 12);
    }
    Sprite_TransformNum(sprite, 1, 12);
}

void HudArrow_Draw(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudSide *sprites = BattleHud_GetSide(side);

    HUD_DRAW(files, sprites->arrow);
}

void HudArrow_Update(BattleHud *hud, s32 side, s32 unused) {
    Sprite *sprite = BattleHud_GetSide(side)->arrow;
    BattleHudState *state = &hud->state[side];
    s32 move;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 3);
    if (state->teamLeft >= 3 && gBattle->setup.unk10 != 2) {
        move = func_0030D498(state->unk740) * -2.0f;
        SpriteUv_Set(&sprite[0].uv, 64, 16, 80, 32, 21);
        Sprite_FitUv(&sprite[0], 0);
        Sprite_Move(&sprite[0], move + 2, 61);
        SpriteUv_Set(&sprite[1].uv, 64, 15, 80, 31, 21);
        Sprite_FitUv(&sprite[1], 0);
        Sprite_Move(&sprite[1], 2 - move, 70);
        sprite[1].flags |= SPRITE_FLIP_U | SPRITE_FLIP_V;
    }
    if (side == 1) {
        Sprite_MirrorNum(sprite, 0, 1, 0, 3);
    }
    Sprite_TransformNum(sprite, 1, 3);
}

void HudState_Update(BattleHudState *state, s32 fighter) {
    if (func_0020A5C0(fighter)) {
        HudState_Reset(state, fighter);
    }
    HudState_WarnHealth(state, fighter);
    HudShake_Hit(&state->shake, fighter);
    HudState_GetSigns(state, fighter);
    HudState_Slide(state, fighter);
    HudTeam_Slide(state, fighter);
}

s32 HudParts_Update(void) {
    BattleHud *hud = BattleHud_GetWork();
    Vec2 pos;
    BattleHudState *state;
    s32 i;

    if (gBattle->flags & 0x100) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        HudState_Update(&hud->state[i], BattleHud_GetUnk91F0(i));
    }
    func_0029D548();
    HudClock_Update();
    func_0029D580(1);
    for (i = 0; i < 2; i++) {
        state = &hud->state[i];
        if (state->slideX >= -255) {
            if (i == 1) {
                pos.x = -state->slideX;
            } else {
                pos.x = state->slideX;
            }
            pos.y = 0.0f;
            func_0029D548();
            SpriteMtx_Translate(&pos);
            func_0029D548();
            HudFrame_Update(hud, i, BattleHud_GetUnk91F0(i));
            HudPortrait_Update(hud, i, BattleHud_GetUnk91F0(i));
            HudHealth_Update(hud, i, BattleHud_GetUnk91F0(i));
            HudKi_Update(hud, i, BattleHud_GetUnk91F0(i));
            HudBlast_Update(hud, i, BattleHud_GetUnk91F0(i));
            func_0029D580(1);
            func_0029D580(1);
        }
    }
    for (i = 0; i < 2; i++) {
        state = &hud->state[i];
        if (state->teamX >= -127) {
            if (i == 1) {
                pos.x = -state->teamX;
            } else {
                pos.x = state->teamX;
            }
            pos.y = 0.0f;
            func_0029D548();
            if (i == 0) {
                if (state->unk73C > 0) {
                    pos.x += func_0030D498(state->faceAngle) * 10.0f;
                } else {
                    pos.x += func_0030D498(state->faceAngle) * -10.0f;
                }
            } else {
                if (state->unk73C > 0) {
                    pos.x += func_0030D498(state->faceAngle) * 10.0f;
                } else {
                    pos.x += func_0030D498(state->faceAngle) * -10.0f;
                }
            }
            SpriteMtx_Translate(&pos);
            func_0029D548();
            HudTeam_Update(hud, i, BattleHud_GetUnk91F0(i));
            HudFace_Update(hud, i, BattleHud_GetUnk91F0(i));
            HudSign_Update(hud, i, BattleHud_GetUnk91F0(i));
            HudArrow_Update(hud, i, BattleHud_GetUnk91F0(i));
            func_0029D580(1);
            func_0029D580(1);
        }
    }
    return 0;
}

s32 HudParts_Draw(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudState *state;
    s32 i;

    SpriteTex_Reset((SpriteTex *)BattleHud_GetFiles()->unk8);
    HudClock_Draw();
    for (i = 0; i < 2; i++) {
        state = &hud->state[i];
        if (state->slideX >= -255) {
            HudFrame_Draw(i);
            HudHealth_Draw(i);
            HudKi_Draw(i);
            HudBlast_Draw(i);
        }
    }
    for (i = 0; i < 2; i++) {
        state = &hud->state[i];
        if (state->slideX >= -255) {
            HudPortrait_Draw(i, BattleHud_GetUnk91F0(i));
        }
    }
    for (i = 0; i < 2; i++) {
        state = &hud->state[i];
        if (state->teamX >= -127) {
            HudTeam_Draw(i);
            HudSign_Draw(i);
            HudFace_Draw(i, BattleHud_GetUnk91F0(i));
            HudArrow_Draw(i);
        }
    }
    return 0;
}

s32 HudParts_Run(void) {
    HudParts_Update();
    HudParts_Draw();
    func_0011A5F8();
    func_00117488();
    return 0;
}

s32 HudPause_Draw(void) {
    HudPulse *pulse = &BattleHud_GetWork()->pause;
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite sprite[3];

    if (pulse->step == 0) {
        func_0029BAC0(&pulse->timer, 0.7f, 1.0f, 0.2f);
        pulse->step++;
    } else if (func_0029BAF8(&pulse->timer)) {
        if (pulse->timer.value == 1.0f) {
            func_0029BAC0(&pulse->timer, 0.7f, 1.0f, 0.2f);
        } else {
            func_0029BAC0(&pulse->timer, 0.7f, 0.2f, 1.0f);
        }
    }
    memset(sprite, 0, sizeof(sprite));
    SpriteTex_Reset((SpriteTex *)files->unk14);
    Sprite_InitTexture(&sprite[0], 0, (SpriteTex *)files->unk14, 0);
    Sprite_InitTexture(&sprite[1], 0, (SpriteTex *)files->unk14, 1);
    Sprite_Move(&sprite[0], 256, 8);
    Sprite_Move(&sprite[1], 128, 320);
    SpriteColor_Set(&sprite[1].color, 128, 128, 128, (u32)(pulse->timer.value * 128.0f));
    sprite[2].flags = SPRITE_END;
    Sprite_Draw((SpriteTex *)files->unk14, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    return 0;
}
