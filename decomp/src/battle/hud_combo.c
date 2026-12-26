#include "common.h"
#include "battle/battle_hud.h"
#include "battle/battle_menu.h"
#include "battle/battle_work.h"
#include "battle/hud_combo.h"
#include "gfx/sprite.h"
#include "sys/lib.h"

#define HUD_TEX_ADDR 0x2A00
#define HUD_CLUT_ADDR 0x2C00

typedef struct {
    u8 unk0[0x5C];
    s32 unk5C;
    u8 unk60[0x18520];
} ComboChar; /* 0x18580 */

extern ComboChar **gCharaModels;

void Timer_Start(HudTimer *timer, f32 seconds, f32 start, f32 end);
s32 Timer_Step(HudTimer *timer); /* 1: is over */
void Menu_DrawName(s32 x, s32 y, s32 idx, f32 part, s32 isRight);
s32 Side_GetPresses(s32 fighter);
s32 Side_GetShownHits(s32 fighter);
s32 Side_GetShownDamage(s32 fighter);
s32 Side_GetHits(s32 fighter);
s32 Side_GetDamageTime(s32 fighter);
s32 Side_IsDamageNew(s32 fighter);
s32 Side_IsFirstHit(s32 fighter);
s32 Side_HasCounterHit(s32 fighter);
s32 Side_IsMaxPowerNew(s32 fighter);
s32 Side_IsLockOnNew(s32 fighter);
s32 Side_GetUsedTech(s32 fighter);
void MtxStack_Push(void); /* keeps the matrix */
void MtxStack_Pop(s32 num);

s32 HudNumber_Set(Sprite *dst, u32 value, s32 digits) {
    u32 unit[8] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000 };
    static const SpriteUv uv[11] = {
        { 0, 0, 32, 32, 0 }, { 32, 0, 64, 32, 0 }, { 64, 0, 96, 32, 0 },
        { 96, 0, 128, 32, 0 }, { 0, 32, 32, 64, 0 }, { 32, 32, 64, 64, 0 },
        { 64, 32, 96, 64, 0 }, { 96, 32, 128, 64, 0 }, { 0, 64, 32, 96, 0 },
        { 32, 64, 64, 96, 0 }, { 64, 64, 96, 96, 0 },
    };
    s32 isStarted = 0;
    u32 all = value;
    s32 num = 0;
    u32 digit;

    for (; digits > 0; num++, digits--) {
        digit = value / unit[digits - 1];
        if ((digit == 0 && isStarted) || (digits == 1 && all == 0)) {
            dst[num].uv.u0 = uv[0].u0;
            dst[num].uv.u1 = uv[0].u1;
            dst[num].uv.v0 = uv[0].v0;
            dst[num].uv.v1 = uv[0].v1;
        } else if (digit != 0) {
            isStarted = 1;
            value -= digit * unit[digits - 1];
            dst[num].uv.u0 = uv[digit].u0;
            dst[num].uv.u1 = uv[digit].u1;
            dst[num].uv.v0 = uv[digit].v0;
            dst[num].uv.v1 = uv[digit].v1;
        } else {
            dst[num].uv.u0 = uv[10].u0;
            dst[num].uv.u1 = uv[10].u1;
            dst[num].uv.v0 = uv[10].v0;
            dst[num].uv.v1 = uv[10].v1;
        }
        dst[num].uv.tex = 0;
    }
    return num;
}

s32 HudNumber_SetSmall(Sprite *dst, u32 value, s32 digits) {
    u32 unit[8] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000 };
    static const SpriteUv uv[11] = {
        { 0, 0, 32, 32, 0 }, { 32, 0, 64, 32, 0 }, { 64, 0, 96, 32, 0 },
        { 96, 0, 128, 32, 0 }, { 0, 32, 32, 64, 0 }, { 32, 32, 64, 64, 0 },
        { 64, 32, 96, 64, 0 }, { 96, 32, 128, 64, 0 }, { 0, 64, 32, 96, 0 },
        { 32, 64, 64, 96, 0 }, { 64, 64, 96, 96, 0 },
    };
    s32 isStarted = 0;
    u32 all = value;
    s32 num = 0;
    s32 first = 0;
    u32 digit;

    for (; digits > 0; num++, digits--) {
        digit = value / unit[digits - 1];
        if (digit == 0 && isStarted) {
            dst[num].uv.u0 = uv[0].u0;
            dst[num].uv.u1 = uv[0].u1;
            dst[num].uv.v0 = uv[0].v0;
            dst[num].uv.v1 = uv[0].v1;
        } else if (digits == 1 && all == 0) {
            dst[num].uv.u0 = uv[0].u0;
            dst[num].uv.u1 = uv[0].u1;
            dst[num].uv.v0 = uv[0].v0;
            dst[num].uv.v1 = uv[0].v1;
            if (!isStarted) {
                first = num;
            }
        } else if (digit != 0) {
            if (!isStarted) {
                first = num;
            }
            isStarted = 1;
            value -= digit * unit[digits - 1];
            dst[num].uv.u0 = uv[digit].u0;
            dst[num].uv.u1 = uv[digit].u1;
            dst[num].uv.v0 = uv[digit].v0;
            dst[num].uv.v1 = uv[digit].v1;
        } else {
            dst[num].uv.u0 = uv[10].u0;
            dst[num].uv.u1 = uv[10].u1;
            dst[num].uv.v0 = uv[10].v0;
            dst[num].uv.v1 = uv[10].v1;
        }
        dst[num].uv.tex = 1;
    }
    return first;
}

s32 HudMessage_Update(Sprite *dst, HudMessage *msg) {
    BattleHudFiles *files = BattleHud_GetFiles();
    f32 mtx[4][4];
    s32 width;
    s32 x;
    s32 y;
    f32 slide;

    memset(dst, 0, sizeof(Sprite) * 2);
    Sprite_SetFlagsNum(dst, SPRITE_END, 0, 2);
    if (msg->kind >= 4) {
        msg->pos.x = 0.0f;
        SpriteMtx_Get(mtx);
        x = 8;
        if (msg->side) {
            x = 504;
        }
        y = mtx[3][1] + 9.0f;
        Menu_SetUnk1C((*gCharaModels)[msg->fighter].unk5C);
        switch (msg->step) {
        case 0:
            Timer_Start(&msg->timer, 0.1f, 0.0f, 1.0f);
            msg->step++;
        case 1:
            if (!(gBattle->flags & 0x100) && Timer_Step(&msg->timer)) {
                Timer_Start(&msg->timer, 1.2f, 0.0f, 1.0f);
                Menu_DrawName(x, y, msg->kind - 4, 1.0f, msg->side);
                msg->step++;
            } else {
                Menu_DrawName(x, y, msg->kind - 4, msg->timer.value, msg->side);
            }
            break;
        case 2:
            if (!(gBattle->flags & 0x100) && Timer_Step(&msg->timer)) {
                Timer_Start(&msg->timer, 0.1f, 1.0f, 0.0f);
                msg->step++;
            }
            Menu_DrawName(x, y, msg->kind - 4, 1.0f, msg->side);
            break;
        case 3:
            if (!(gBattle->flags & 0x100) && Timer_Step(&msg->timer)) {
                return 1;
            }
            Menu_DrawName(x, y, msg->kind - 4, msg->timer.value, msg->side);
            break;
        }
    } else {
        Sprite_InitTexture(dst, 0, (SpriteTex *)files->unk4, msg->kind + 3);
        dst->flags |= 0x100;
        SpriteTex_GetSize((SpriteTex *)files->unk4, msg->kind + 3, &width, NULL);
        slide = -(f32)width;
        switch (msg->step) {
        case 0:
            Timer_Start(&msg->timer, 0.1f, 1.0f, 0.0f);
            msg->step++;
        case 1:
            if (!(gBattle->flags & 0x100)) {
                if (Timer_Step(&msg->timer)) {
                    Timer_Start(&msg->timer, 1.2f, 0.0f, 1.0f);
                    msg->step++;
                    msg->pos.x = 0.0f;
                } else {
                    msg->pos.x = slide * msg->timer.value;
                }
            }
            break;
        case 2:
            if (!(gBattle->flags & 0x100) && Timer_Step(&msg->timer)) {
                Timer_Start(&msg->timer, 0.1f, 0.0f, 1.0f);
                msg->step++;
            }
            break;
        case 3:
            if (!(gBattle->flags & 0x100)) {
                if (Timer_Step(&msg->timer)) {
                    return 1;
                }
                msg->pos.x = slide * msg->timer.value;
            }
            break;
        }
        MtxStack_Push();
        SpriteMtx_Translate(&msg->pos);
        Sprite_TransformNum(dst, 1, 2);
        MtxStack_Pop(1);
    }
    return 0;
}

void HudMessage_Start(HudCombo *combo, s32 fighter, s32 side, s32 kind) {
    HudMessage *msg = &combo->message;

    memset(msg, 0, sizeof(HudMessage));
    msg->kind = kind;
    combo->message.fighter = fighter;
    combo->message.side = side;
    combo->messageFunc = HudMessage_Update;
}

void HudMessage_Draw(Sprite *sprite) {
    BattleHudFiles *files = BattleHud_GetFiles();

    Sprite_Draw((SpriteTex *)files->unk4, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
}

s32 HudMessage_Run(Sprite *dst, HudCombo *combo, s32 fighter, s32 side) {
    if (Side_HasCounterHit(fighter)) {
        HudMessage_Start(combo, fighter, side, 0);
    }
    if (Side_IsMaxPowerNew(fighter)) {
        HudMessage_Start(combo, fighter, side, 1);
    }
    if (Side_IsLockOnNew(fighter)) {
        HudMessage_Start(combo, fighter, side, 2);
    }
    if (Side_IsFirstHit(fighter)) {
        HudMessage_Start(combo, fighter, side, 3);
    }
    switch (Side_GetUsedTech(fighter)) {
    case 0:
        HudMessage_Start(combo, fighter, side, 4);
        break;
    case 1:
        HudMessage_Start(combo, fighter, side, 5);
        break;
    case 2:
        HudMessage_Start(combo, fighter, side, 6);
        break;
    case 3:
        HudMessage_Start(combo, fighter, side, 7);
        break;
    case 4:
        HudMessage_Start(combo, fighter, side, 8);
        break;
    }
    if (combo->messageFunc != NULL) {
        if (combo->messageFunc(dst, &combo->message)) {
            combo->messageFunc = NULL;
        } else {
            return 1;
        }
    }
    return 0;
}

f32 HudCombo_DrawDamage(u8 isLeft, HudCombo *combo, s32 fighter) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite sprite[7];
    Vec2 pos;
    s32 width;
    s32 height;
    s32 num;
    s32 first;
    s32 i;
    f32 x;

    SpriteTex_GetSize((SpriteTex *)files->unk4, 2, &width, &height);
    x = -(f32)width;
    num = Side_GetShownDamage(fighter);
    if (!combo->isDamageShown) {
        if (num > 0 || Side_IsDamageNew(fighter)) {
            combo->isDamageShown = 1;
        }
        if (!combo->isDamageShown) {
            combo->damagePos.x = x;
            return 32.0f;
        }
    }
    num = Side_GetShownDamage(fighter);
    if (!Side_GetDamageTime(fighter)) {
        combo->damagePos.x -= 29.999999f;
        if (combo->damagePos.x < x) {
            combo->damagePos.x = x;
            combo->isDamageShown = 0;
            return 32.0f;
        }
    } else {
        combo->damagePos.x += 29.999999f;
        if (combo->damagePos.x > 0.0f) {
            combo->damagePos.x = 0.0f;
        }
    }
    if (Side_IsDamageNew(fighter)) {
        Timer_Start(&combo->damageTimer, 0.1f, 0.0f, 1.0f);
    }
    if (Timer_Step(&combo->damageTimer) && combo->damageTimer.value == 1.0f) {
        Timer_Start(&combo->damageTimer, 0.1f, 1.0f, 0.0f);
    }
    Sprite_Clear(&sprite[6], 1);
    SpriteUv_Set(&sprite[0].uv, 0, height >> 1, width, height, 2);
    Sprite_FitUv(&sprite[0], 0);
    first = HudNumber_SetSmall(&sprite[1], num, 5);
    for (i = 0; i < 5; i++) {
        Sprite_FitUv(&sprite[1 + i], 0);
    }
    Sprite_MoveAll(&sprite[1], 0, 44, 0);
    Sprite_MoveAll(&sprite[2 + first], 1, 14, 0);
    if (isLeft) {
        pos.x = 0.0f;
        pos.y = 0.0f;
        pos.x += combo->damagePos.x - combo->damageTimer.value * 10.0f;
    } else {
        pos.y = 0.0f;
        pos.x = x - (combo->damagePos.x + combo->damageTimer.value * 10.0f);
    }
    MtxStack_Push();
    SpriteMtx_Translate(&pos);
    Sprite_TransformAll(sprite, 1);
    MtxStack_Pop(1);
    Sprite_Draw((SpriteTex *)files->unk4, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    return 32.0f;
}

f32 HudCombo_DrawHits(u8 isLeft, HudCombo *combo, s32 fighter) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite sprite[4];
    Vec2 pos;
    s32 width;
    s32 height;
    s32 num;
    s32 isHit;
    s32 i;
    f32 x;

    SpriteTex_GetSize((SpriteTex *)files->unk4, 2, &width, &height);
    x = -(f32)width;
    num = Side_GetHits(fighter);
    if (!combo->isHitsShown) {
        if (num >= 2) {
            combo->isHitsShown = 1;
        }
        if (!combo->isHitsShown) {
            combo->hitsPos.x = x;
            return 32.0f;
        }
    }
    num = Side_GetShownHits(fighter);
    isHit = Side_GetDamageTime(fighter);
    if (!isHit || num == 1 || num == 0) {
        combo->hitsPos.x -= 29.999999f;
        num = combo->hits;
        if (combo->hitsPos.x < x) {
            combo->hitsPos.x = x;
            combo->isHitsShown = 0;
            return 32.0f;
        }
    } else {
        combo->hitsPos.x += 29.999999f;
        if (combo->hitsPos.x > 0.0f) {
            combo->hitsPos.x = 0.0f;
        }
    }
    combo->hits = num;
    if (Side_IsDamageNew(fighter)) {
        Timer_Start(&combo->hitsTimer, 0.1f, 0.0f, 1.0f);
    }
    if (Timer_Step(&combo->hitsTimer) && combo->hitsTimer.value == 1.0f) {
        Timer_Start(&combo->hitsTimer, 0.1f, 1.0f, 0.0f);
    }
    Sprite_Clear(&sprite[3], 1);
    SpriteUv_Set(&sprite[0].uv, 0, 0, width, height >> 1, 2);
    Sprite_FitUv(&sprite[0], 0);
    HudNumber_Set(&sprite[1], num, 2);
    for (i = 0; i < 2; i++) {
        Sprite_FitUv(&sprite[1 + i], 0);
    }
    Sprite_MoveAll(&sprite[1], 0, 10, 0);
    Sprite_MoveAll(&sprite[2], 1, 27, 0);
    if (isLeft) {
        pos.x = 0.0f;
        pos.y = pos.x;
        pos.x += combo->hitsPos.x;
    } else {
        pos.y = 0.0f;
        pos.x = x - combo->hitsPos.x;
    }
    MtxStack_Push();
    SpriteMtx_Translate(&pos);
    Sprite_Transform(&sprite[0], 1);
    SpriteMtx_Scale(1.0f, combo->hitsTimer.value + 1.0f);
    Sprite_Transform(&sprite[1], 1);
    Sprite_Transform(&sprite[2], 1);
    Sprite_SetCornersAll(&sprite[1], -1, -1, -1, ((s16 *)&sprite[0])[0x22]);
    MtxStack_Pop(1);
    Sprite_Draw((SpriteTex *)files->unk4, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    return 32.0f;
}

f32 HudCombo_DrawPresses(u8 isLeft, HudCombo *combo, s32 fighter) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite sprite[4];
    Vec2 pos;
    s32 width;
    s32 height;
    s32 num;
    s32 i;
    f32 x;

    SpriteTex_GetSize((SpriteTex *)files->unk4, 2, &width, &height);
    x = -(f32)width;
    num = Side_GetPresses(fighter);
    if (!combo->isUnk2Shown) {
        if (num >= 2) {
            combo->isUnk2Shown = 1;
        }
        if (!combo->isUnk2Shown) {
            combo->unk24.x = x;
            return 32.0f;
        }
    }
    num = Side_GetPresses(fighter);
    if (num == 0 || num == 1) {
        combo->unk24.x -= 29.999999f;
        num = combo->unk8;
        if (combo->unk24.x < x) {
            combo->unk24.x = x;
            combo->isUnk2Shown = 0;
            return 32.0f;
        }
    } else {
        combo->unk24.x += 29.999999f;
        if (combo->unk24.x > 0.0f) {
            combo->unk24.x = 0.0f;
        }
    }
    if (combo->unk8 != num) {
        Timer_Start(&combo->unk44, 0.1f, 0.0f, 1.0f);
    }
    combo->unk8 = num;
    if (Timer_Step(&combo->unk44) && combo->unk44.value == 1.0f) {
        Timer_Start(&combo->unk44, 0.1f, 1.0f, 0.0f);
    }
    Sprite_Clear(&sprite[3], 1);
    SpriteUv_Set(&sprite[0].uv, 0, 0, width, height >> 1, 2);
    Sprite_FitUv(&sprite[0], 0);
    HudNumber_Set(&sprite[1], num, 2);
    for (i = 0; i < 2; i++) {
        Sprite_FitUv(&sprite[1 + i], 0);
    }
    Sprite_MoveAll(&sprite[1], 0, 10, 0);
    Sprite_MoveAll(&sprite[2], 1, 27, 0);
    if (isLeft) {
        pos.x = 0.0f;
        pos.y = pos.x;
        pos.x += combo->unk24.x;
    } else {
        pos.y = 0.0f;
        pos.x = x - combo->unk24.x;
    }
    MtxStack_Push();
    SpriteMtx_Translate(&pos);
    Sprite_Transform(&sprite[0], 1);
    SpriteMtx_Scale(1.0f, combo->unk44.value + 1.0f);
    Sprite_Transform(&sprite[1], 1);
    Sprite_Transform(&sprite[2], 1);
    Sprite_SetCornersAll(&sprite[1], -1, -1, -1, ((s16 *)&sprite[0])[0x22]);
    MtxStack_Pop(1);
    Sprite_Draw((SpriteTex *)files->unk4, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    return 32.0f;
}

s32 HudCombo_Run(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite sprite[32];
    Vec2 pos = { 8.0f, 0.0f };
    HudCombo *combo;
    s32 i;

    SpriteTex_Reset((SpriteTex *)files->unk4);
    for (i = 0; i < 2; i++) {
        combo = &hud->combo[i];
        if (i == 0) {
            combo->pos.x = 8.0f;
            combo->pos.y = 108.0f;
        } else {
            combo->pos.x = 504.0f;
            combo->pos.y = 108.0f;
        }
    }
    for (i = 0; i < 2; i++) {
        combo = &hud->combo[i];
        MtxStack_Push();
        pos.y = 78.0f;
        SpriteMtx_Translate(&pos);
        if (HudMessage_Run(sprite, combo, BattleHud_GetUnk91F0(i), i)) {
            if (i == 1) {
                Sprite_MirrorNum(sprite, 1, 1, 0, 2);
            }
            HudMessage_Draw(sprite);
        }
        MtxStack_Pop(1);
    }
    for (i = 0; i < 2; i++) {
        combo = &hud->combo[i];
        MtxStack_Push();
        SpriteMtx_Translate(&combo->pos);
        combo->pos.y += HudCombo_DrawHits(i == 0, combo, BattleHud_GetUnk91F0(i) == 0);
        MtxStack_Pop(1);
    }
    for (i = 0; i < 2; i++) {
        combo = &hud->combo[i];
        MtxStack_Push();
        SpriteMtx_Translate(&combo->pos);
        combo->pos.y += HudCombo_DrawDamage(i == 0, combo, BattleHud_GetUnk91F0(i) == 0);
        MtxStack_Pop(1);
    }
    for (i = 0; i < 2; i++) {
        combo = &hud->combo[i];
        combo->pos.y += 32.0f;
        MtxStack_Push();
        SpriteMtx_Translate(&combo->pos);
        combo->pos.y += HudCombo_DrawPresses(i == 0, combo, BattleHud_GetUnk91F0(i));
        MtxStack_Pop(1);
    }
    return 0;
}
