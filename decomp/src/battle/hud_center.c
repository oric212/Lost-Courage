/* The large messages in the middle of the screen, and the warning signs beside a fighter. */
#include "common.h"
#include "battle/battle_hud.h"
#include "battle/battle_work.h"
#include "battle/hud_env.h"
#include "battle/hud_center.h"
#include "gfx/sprite.h"
#include "pc_settings.h"
#include "sys/lib.h"

#define HUD_TEX_ADDR 0x2A00
#define HUD_CLUT_ADDR 0x2C00
#define HUD_TEX_SHINE 7 /* moving light, drawn over a message */

s32 Side_IsInBeamStruggle(s32 side);
s32 Side_IsInClash(s32 side);
s32 Side_AsksPressCircle(s32 side);
s32 Side_AsksPressCross(s32 side);
s32 Side_AsksPressTriangle(s32 side);
s32 Side_AsksPressSquare(s32 side);
s32 Side_AsksHoldCircle(s32 side);
s32 Side_AsksHoldCross(s32 side);
s32 Side_AsksHoldTriangle(s32 side);
s32 Side_AsksHoldSquare(s32 side);
s32 Side_AsksTurnStick(s32 side);
void Timer_Start(HudTimer *timer, f32 seconds, f32 from, f32 to);
s32 Timer_Step(HudTimer *timer); /* returns 1 when the time is over */
void MtxStack_Push(void);
void MtxStack_Pop(s32 num);

/* Turns in, stays and fades out. */
s32 HudCenter_Ready(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->center;
    Sprite sprite[3];
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 angle = 0.0f;
    f32 rest;

    Sprite_InitTexture(&sprite[0], 1, (SpriteTex *)files->unk0, 0);
    Sprite_Clear(&sprite[2], 1);
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.1f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.2f, 0.0f, 1.0f);
        anim->pos.x = 0.0f;
        anim->pos.y = 0.0f;
        anim->step++;
        /* fallthrough */
    case 1:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 128;
        } else {
            sprite[0].color.a = 128;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer2, 0.3f, 0.0f, 1.0f);
            anim->step++;
        } else {
            rest = 1.0f - anim->timer2.value;
            scaleX = scaleY = rest * 3.0f + 1.0f;
            angle = rest * 2.9670596f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            sprite[0].color.a = anim->timer.value * 128.0f;
            scaleY = (1.0f - anim->timer.value) * 0.15f + 1.0f;
        }
        break;
    case 4:
        return 1;
    }
    sprite[1] = sprite[0];
    sprite[1].flags |= SPRITE_CONTEXT2;
    sprite[1].uv.tex = HUD_TEX_SHINE;
    if (anim->step == 2) {
        Vec2 offset = { 0.0f, 0.0f };

        offset.y = 0.0f;
        offset.x = anim->timer2.value;
        Sprite_ScrollUv(&sprite[1], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, angle);
    SpriteMtx_Scale(scaleX, scaleY);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    HudEnv_BeginDestAlpha();
    SpriteTex_Reset((SpriteTex *)files->unk0);
    Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    HudEnv_EndDestAlpha();
    return 0;
}

/* Appears with an echo that grows, shines and fades out. */
s32 HudCenter_Fight(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->fight;
    Sprite sprite[4];
    f32 scale = 1.0f;
    f32 echoX = 1.0f;
    f32 echoY = 1.0f;
    s32 isShining = 0;
    s32 hasEcho = 0;

    Sprite_InitTexture(&sprite[0], 1, (SpriteTex *)files->unk0, 1);
    Sprite_InitTexture(&sprite[1], 1, (SpriteTex *)files->unk0, 1);
    Sprite_Clear(&sprite[3], 1);
    anim->pos.x = 0.0f;
    anim->pos.y = 0.0f;
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.2f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.4f, 1.0f, 0.0f);
        anim->step++;
        /* fallthrough */
    case 1:
        hasEcho = 1;
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.r = 128;
            sprite[0].color.g = 128;
            sprite[0].color.b = 128;
            sprite[0].color.a = 128;
            sprite[1].color.r = 128;
            sprite[1].color.g = 128;
            sprite[1].color.b = 128;
        } else {
            u32 alpha = anim->timer.value * 128.0f;

            sprite[0].color.r = 255 - alpha;
            sprite[0].color.g = 255 - alpha;
            sprite[0].color.b = 255 - alpha;
            sprite[0].color.a = alpha;
            sprite[1].color.r = 255 - alpha;
            sprite[1].color.g = 255 - alpha;
            sprite[1].color.b = 255 - alpha;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 0.0f, 1.0f);
            anim->step++;
            sprite[1].color.a = 0;
        } else {
            echoX = echoY = 1.0f - anim->timer2.value + 1.0f;
            sprite[1].color.a = anim->timer2.value * 128.0f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.4f, 0.0f, 1.0f);
            anim->step++;
        } else {
            isShining = 1;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.2f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            scale = (1.0f - anim->timer.value) * 0.21f + 1.0f;
            sprite[0].color.a = anim->timer.value * 128.0f;
        }
        break;
    case 5:
        return 1;
    }
    if (!hasEcho) {
        sprite[1].flags = 0;
    }
    if (!isShining) {
        sprite[2].flags = 0;
    } else {
        Vec2 offset = { 0.0f, 0.0f };

        sprite[2] = sprite[0];
        sprite[2].flags |= SPRITE_CONTEXT2;
        sprite[2].uv.tex = HUD_TEX_SHINE;
        offset.y = 0.0f;
        offset.x = anim->timer.value;
        Sprite_ScrollUv(&sprite[2], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, 0.0f);
    MtxStack_Push();
    SpriteMtx_Scale(echoX, echoY);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    SpriteMtx_Scale(scale, scale);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[2], 1);
    MtxStack_Pop(1);
    SpriteTex_Reset((SpriteTex *)files->unk0);
    if (!isShining) {
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    } else {
        HudEnv_BeginDestAlpha();
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
        HudEnv_EndDestAlpha();
    }
    return 0;
}

s32 HudCenter_Ko(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->center;
    Sprite sprite[4];
    f32 scale = 1.0f;
    f32 echoX = 1.0f;
    f32 echoY = 1.0f;
    s32 isShining = 0;
    s32 hasEcho = 0;

    Sprite_InitTexture(&sprite[0], 1, (SpriteTex *)files->unk0, 2);
    Sprite_InitTexture(&sprite[1], 1, (SpriteTex *)files->unk0, 2);
    Sprite_Clear(&sprite[3], 1);
    anim->pos.x = 0.0f;
    anim->pos.y = 0.0f;
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.2f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.4f, 1.0f, 0.0f);
        anim->step++;
        /* fallthrough */
    case 1:
        hasEcho = 1;
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.r = 128;
            sprite[0].color.g = 128;
            sprite[0].color.b = 128;
            sprite[0].color.a = 128;
            sprite[1].color.r = 128;
            sprite[1].color.g = 128;
            sprite[1].color.b = 128;
        } else {
            u32 alpha = anim->timer.value * 128.0f;

            sprite[0].color.r = 255 - alpha;
            sprite[0].color.g = 255 - alpha;
            sprite[0].color.b = 255 - alpha;
            sprite[0].color.a = alpha;
            sprite[1].color.r = 255 - alpha;
            sprite[1].color.g = 255 - alpha;
            sprite[1].color.b = 255 - alpha;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 0.0f, 1.0f);
            anim->step++;
            sprite[1].color.a = 0;
        } else {
            echoX = echoY = 1.0f - anim->timer2.value + 1.0f;
            sprite[1].color.a = anim->timer2.value * 128.0f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.5f, 0.0f, 1.0f);
            anim->step++;
        } else {
            isShining = 1;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.4f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            scale = (1.0f - anim->timer.value) * 0.21f + 1.0f;
            sprite[0].color.a = anim->timer.value * 128.0f;
        }
        break;
    case 5:
        return 1;
    }
    if (!hasEcho) {
        sprite[1].flags = 0;
    }
    if (!isShining) {
        sprite[2].flags = 0;
    } else {
        Vec2 offset = { 0.0f, 0.0f };

        sprite[2] = sprite[0];
        sprite[2].flags |= SPRITE_CONTEXT2;
        sprite[2].uv.tex = HUD_TEX_SHINE;
        offset.y = 0.0f;
        offset.x = anim->timer.value;
        Sprite_ScrollUv(&sprite[2], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, 0.0f);
    MtxStack_Push();
    SpriteMtx_Scale(echoX, echoY);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    SpriteMtx_Scale(scale, scale);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[2], 1);
    MtxStack_Pop(1);
    SpriteTex_Reset((SpriteTex *)files->unk0);
    if (!isShining) {
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    } else {
        HudEnv_BeginDestAlpha();
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
        HudEnv_EndDestAlpha();
    }
    return 0;
}

s32 HudCenter_Ko2(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->center;
    Sprite sprite[4];
    f32 scale = 1.0f;
    f32 echoX = 1.0f;
    f32 echoY = 1.0f;
    s32 isShining = 0;
    s32 hasEcho = 0;

    Sprite_InitTexture(&sprite[0], 1, (SpriteTex *)files->unk0, 3);
    Sprite_InitTexture(&sprite[1], 1, (SpriteTex *)files->unk0, 3);
    Sprite_Clear(&sprite[3], 1);
    anim->pos.x = 0.0f;
    anim->pos.y = 0.0f;
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.2f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.4f, 1.0f, 0.0f);
        anim->step++;
        /* fallthrough */
    case 1:
        hasEcho = 1;
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.r = 128;
            sprite[0].color.g = 128;
            sprite[0].color.b = 128;
            sprite[0].color.a = 128;
            sprite[1].color.r = 128;
            sprite[1].color.g = 128;
            sprite[1].color.b = 128;
        } else {
            u32 alpha = anim->timer.value * 128.0f;

            sprite[0].color.r = 255 - alpha;
            sprite[0].color.g = 255 - alpha;
            sprite[0].color.b = 255 - alpha;
            sprite[0].color.a = alpha;
            sprite[1].color.r = 255 - alpha;
            sprite[1].color.g = 255 - alpha;
            sprite[1].color.b = 255 - alpha;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 0.0f, 1.0f);
            anim->step++;
            sprite[1].color.a = 0;
        } else {
            echoX = echoY = 1.0f - anim->timer2.value + 1.0f;
            sprite[1].color.a = anim->timer2.value * 128.0f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.5f, 0.0f, 1.0f);
            anim->step++;
        } else {
            isShining = 1;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.4f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            scale = (1.0f - anim->timer.value) * 0.21f + 1.0f;
            sprite[0].color.a = anim->timer.value * 128.0f;
        }
        break;
    case 5:
        return 1;
    }
    if (!hasEcho) {
        sprite[1].flags = 0;
    }
    if (!isShining) {
        sprite[2].flags = 0;
    } else {
        Vec2 offset = { 0.0f, 0.0f };

        sprite[2] = sprite[0];
        sprite[2].flags |= SPRITE_CONTEXT2;
        sprite[2].uv.tex = HUD_TEX_SHINE;
        offset.y = 0.0f;
        offset.x = anim->timer.value;
        Sprite_ScrollUv(&sprite[2], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, 0.0f);
    MtxStack_Push();
    SpriteMtx_Scale(echoX, echoY);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    SpriteMtx_Scale(scale, scale);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[2], 1);
    MtxStack_Pop(1);
    SpriteTex_Reset((SpriteTex *)files->unk0);
    if (!isShining) {
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    } else {
        HudEnv_BeginDestAlpha();
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
        HudEnv_EndDestAlpha();
    }
    return 0;
}

s32 HudCenter_TimeUp(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->center;
    Sprite sprite[3];
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 angle = 0.0f;
    f32 rest;

    SpriteUv_Set(&sprite[0].uv, 0, 64, 512, 128, 4);
    Sprite_FitUv(&sprite[0], 1);
    sprite[0].rect.y0 = 192;
    sprite[0].rect.y1 = 256;
    Sprite_Clear(&sprite[2], 1);
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.1f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.2f, 0.0f, 1.0f);
        anim->pos.x = 0.0f;
        anim->pos.y = 0.0f;
        anim->step++;
        /* fallthrough */
    case 1:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 128;
        } else {
            sprite[0].color.a = 128;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer2, 0.45f, 0.0f, 1.0f);
            anim->step++;
        } else {
            rest = 1.0f - anim->timer2.value;
            scaleX = scaleY = rest * 3.0f + 1.0f;
            angle = rest * 2.9670596f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer2, 0.69999995f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            sprite[0].color.a = anim->timer.value * 128.0f;
            scaleY = (1.0f - anim->timer.value) * 0.15f + 1.0f;
        }
        break;
    case 5:
        return 1;
    }
    sprite[1] = sprite[0];
    sprite[1].flags |= SPRITE_CONTEXT2;
    sprite[1].uv.v0 = 0;
    sprite[1].uv.v1 = 64;
    sprite[1].uv.tex = HUD_TEX_SHINE;
    if (anim->step == 2) {
        Vec2 offset = { 0.0f, 0.0f };

        offset.y = 0.0f;
        offset.x = anim->timer2.value;
        Sprite_ScrollUv(&sprite[1], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, angle);
    SpriteMtx_Scale(scaleX, scaleY);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    HudEnv_BeginDestAlpha();
    SpriteTex_Reset((SpriteTex *)files->unk0);
    Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    HudEnv_EndDestAlpha();
    return 0;
}

s32 HudCenter_RingOut(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->center;
    Sprite sprite[3];
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 angle = 0.0f;
    f32 rest;

    SpriteUv_Set(&sprite[0].uv, 0, 0, 512, 64, 4);
    Sprite_FitUv(&sprite[0], 1);
    sprite[0].rect.y0 = 192;
    sprite[0].rect.y1 = 256;
    Sprite_Clear(&sprite[2], 1);
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.1f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.2f, 0.0f, 1.0f);
        anim->pos.x = 0.0f;
        anim->pos.y = 0.0f;
        anim->step++;
        /* fallthrough */
    case 1:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 128;
        } else {
            sprite[0].color.a = 128;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer2, 0.45f, 0.0f, 1.0f);
            anim->step++;
        } else {
            rest = 1.0f - anim->timer2.value;
            scaleX = scaleY = rest * 3.0f + 1.0f;
            angle = rest * 2.9670596f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer2, 0.69999995f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            sprite[0].color.a = anim->timer.value * 128.0f;
            scaleY = (1.0f - anim->timer.value) * 0.15f + 1.0f;
        }
        break;
    case 5:
        return 1;
    }
    sprite[1] = sprite[0];
    sprite[1].flags |= SPRITE_CONTEXT2;
    sprite[1].uv.v0 = 0;
    sprite[1].uv.v1 = 64;
    sprite[1].uv.tex = HUD_TEX_SHINE;
    if (anim->step == 2) {
        Vec2 offset = { 0.0f, 0.0f };

        offset.y = 0.0f;
        offset.x = anim->timer2.value;
        Sprite_ScrollUv(&sprite[1], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, angle);
    SpriteMtx_Scale(scaleX, scaleY);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    HudEnv_BeginDestAlpha();
    SpriteTex_Reset((SpriteTex *)files->unk0);
    Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    HudEnv_EndDestAlpha();
    return 0;
}

s32 HudCenter_Win(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->center;
    Sprite sprite[3];
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 angle = 0.0f;
    f32 rest;
    s32 isShining = 0;

    Sprite_InitTexture(&sprite[0], 1, (SpriteTex *)files->unk0, 5);
    Sprite_Clear(&sprite[2], 1);
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.1f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.2f, 0.0f, 1.0f);
        anim->pos.x = 0.0f;
        anim->pos.y = 144.0f;
        anim->step++;
        /* fallthrough */
    case 1:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 128;
        } else {
            sprite[0].color.a = 128;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 0.0f, 1.0f);
            anim->step++;
        } else {
            rest = 1.0f - anim->timer2.value;
            scaleX = scaleY = rest * 3.0f + 1.0f;
            angle = rest * 2.9670596f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer2, 2.3f, 0.0f, 1.0f);
            anim->step++;
        } else {
            isShining = 1;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            sprite[0].color.a = anim->timer.value * 128.0f;
            scaleY = (1.0f - anim->timer.value) * 0.15f + 1.0f;
        }
        break;
    case 5:
        return 1;
    }
    if (!isShining) {
        sprite[1].flags = 0;
    } else {
        Vec2 offset = { 0.0f, 0.0f };

        sprite[1] = sprite[0];
        sprite[1].flags |= SPRITE_CONTEXT2;
        sprite[1].uv.tex = HUD_TEX_SHINE;
        offset.y = 0.0f;
        offset.x = anim->timer.value;
        Sprite_ScrollUv(&sprite[1], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, angle);
    SpriteMtx_Scale(scaleX, scaleY);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    SpriteTex_Reset((SpriteTex *)files->unk0);
    if (!isShining) {
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    } else {
        HudEnv_BeginDestAlpha();
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
        HudEnv_EndDestAlpha();
    }
    return 0;
}

s32 HudCenter_Lose(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->center;
    Sprite sprite[3];
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 angle = 0.0f;
    f32 rest;
    s32 isShining = 0;

    Sprite_InitTexture(&sprite[0], 1, (SpriteTex *)files->unk0, 6);
    Sprite_Clear(&sprite[2], 1);
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.1f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.2f, 0.0f, 1.0f);
        anim->pos.x = 0.0f;
        anim->pos.y = 144.0f;
        anim->step++;
        /* fallthrough */
    case 1:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 128;
        } else {
            sprite[0].color.a = 128;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 0.0f, 1.0f);
            anim->step++;
        } else {
            rest = 1.0f - anim->timer2.value;
            scaleX = scaleY = rest * 3.0f + 1.0f;
            angle = rest * 2.9670596f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer2, 2.3f, 0.0f, 1.0f);
            anim->step++;
        } else {
            isShining = 1;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.45f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            sprite[0].color.a = anim->timer.value * 128.0f;
            scaleY = (1.0f - anim->timer.value) * 0.15f + 1.0f;
        }
        break;
    case 5:
        return 1;
    }
    if (!isShining) {
        sprite[1].flags = 0;
    } else {
        Vec2 offset = { 0.0f, 0.0f };

        sprite[1] = sprite[0];
        sprite[1].flags |= SPRITE_CONTEXT2;
        sprite[1].uv.tex = HUD_TEX_SHINE;
        offset.y = 0.0f;
        offset.x = anim->timer.value;
        Sprite_ScrollUv(&sprite[1], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, angle);
    SpriteMtx_Scale(scaleX, scaleY);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    SpriteTex_Reset((SpriteTex *)files->unk0);
    if (!isShining) {
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    } else {
        HudEnv_BeginDestAlpha();
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
        HudEnv_EndDestAlpha();
    }
    return 0;
}

/* A small one in the upper half. */
s32 HudCenter_Unk119630(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHudAnim *anim = &hud->unk78;
    Sprite sprite[4];
    f32 scale = 1.0f;
    f32 echoX = 1.0f;
    f32 echoY = 1.0f;
    s32 isShining = 0;
    s32 hasEcho = 0;

    SpriteUv_Set(&sprite[0].uv, 0, 0, 128, 32, 8);
    Sprite_FitUv(&sprite[0], 0);
    Sprite_Move(&sprite[0], 192, 58);
    sprite[1] = sprite[0];
    Sprite_Clear(&sprite[3], 1);
    anim->pos.x = 0.0f;
    anim->pos.y = 0.0f;
    switch (anim->step) {
    case 0:
        Timer_Start(&anim->timer, 0.1f, 0.0f, 1.0f);
        Timer_Start(&anim->timer2, 0.2f, 1.0f, 0.0f);
        anim->step++;
        /* fallthrough */
    case 1:
        hasEcho = 1;
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.r = 128;
            sprite[0].color.g = 128;
            sprite[0].color.b = 128;
            sprite[0].color.a = 128;
            sprite[1].color.r = 128;
            sprite[1].color.g = 128;
            sprite[1].color.b = 128;
        } else {
            u32 alpha = anim->timer.value * 128.0f;

            sprite[0].color.r = 255 - alpha;
            sprite[0].color.g = 255 - alpha;
            sprite[0].color.b = 255 - alpha;
            sprite[0].color.a = alpha;
            sprite[1].color.r = 255 - alpha;
            sprite[1].color.g = 255 - alpha;
            sprite[1].color.b = 255 - alpha;
        }
        if (Timer_Step(&anim->timer2)) {
            Timer_Start(&anim->timer, 0.25f, 0.0f, 1.0f);
            anim->step++;
            sprite[1].color.a = 0;
        } else {
            echoX = echoY = 1.0f - anim->timer2.value + 1.0f;
            sprite[1].color.a = anim->timer2.value * 128.0f;
        }
        break;
    case 2:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.3f, 0.0f, 1.0f);
            anim->step++;
        } else {
            isShining = 1;
        }
        break;
    case 3:
        if (Timer_Step(&anim->timer)) {
            Timer_Start(&anim->timer, 0.25f, 1.0f, 0.0f);
            anim->step++;
        }
        break;
    case 4:
        if (Timer_Step(&anim->timer)) {
            sprite[0].color.a = 0;
            anim->step++;
        } else {
            scale = (1.0f - anim->timer.value) * 0.21f + 1.0f;
            sprite[0].color.a = anim->timer.value * 128.0f;
        }
        break;
    case 5:
        return 1;
    }
    if (!hasEcho) {
        sprite[1].flags = 0;
    }
    if (!isShining) {
        sprite[2].flags = 0;
    } else {
        Vec2 offset = { 0.0f, 0.0f };

        sprite[2] = sprite[0];
        sprite[2].uv.u1 = 512;
        sprite[2].uv.u0 = 0;
        sprite[2].uv.v1 = 64;
        sprite[2].uv.tex = HUD_TEX_SHINE;
        sprite[2].uv.v0 = 0;
        sprite[2].flags |= SPRITE_CONTEXT2;
        offset.y = 0.0f;
        offset.x = anim->timer.value;
        Sprite_ScrollUv(&sprite[2], &offset);
    }
    MtxStack_Push();
    SpriteMtx_SetPos(&anim->pos, 0.0f);
    MtxStack_Push();
    SpriteMtx_Scale(echoX, echoY);
    Sprite_Transform(&sprite[1], 1);
    MtxStack_Pop(1);
    SpriteMtx_Scale(scale, scale);
    Sprite_Transform(&sprite[0], 1);
    Sprite_Transform(&sprite[2], 1);
    MtxStack_Pop(1);
    SpriteTex_Reset((SpriteTex *)files->unk0);
    if (!isShining) {
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    } else {
        HudEnv_BeginDestAlpha();
        Sprite_Draw((SpriteTex *)files->unk0, sprite, 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
        HudEnv_EndDestAlpha();
    }
    return 0;
}

void HudWarning_SetSprites(Sprite *sprite, HudWarning *warning, s32 pic, u8 isFlipped, u8 hasSecond) {
    BattleHudFiles *files = BattleHud_GetFiles();
    f32 size = warning->timer.value * 0.4f + 1.2f;
    f32 scale;
    Vec2 offset;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 7);
    Sprite_InitTexture(&sprite[0], 0, (SpriteTex *)files->unkC, 0);
    sprite[1] = sprite[0];
    sprite[1].flags |= SPRITE_CONTEXT2;
    sprite[1].uv.tex = 1;
    offset = (Vec2){ 0.0f, 0.0f };
    offset.x = rand() / 2147483520.0f;
    offset.y = rand() / 2147483520.0f;
    Sprite_ScrollUv(&sprite[1], &offset);
    sprite[3] = sprite[0];
    if (pic < 8) {
        Sprite_InitTexture(&sprite[4], 0, (SpriteTex *)files->unkC, pic);
#ifndef BT2_PC
        if (isFlipped) {
            sprite[4].flags |= SPRITE_FLIP_U;
        }
#endif
        scale = 0.8f;
    } else {
        Sprite_InitTexture(&sprite[4], 0, (SpriteTex *)files->unkC, pic);
        Sprite_Move(&sprite[4], 16, 16);
        if (hasSecond) {
            sprite[5] = sprite[4];
            sprite[5].uv.tex = 16;
            Sprite_Move(&sprite[5], 0, -16);
        }
        scale = 1.0f;
    }
    SpriteMtx_Translate(&warning->pos);
    MtxStack_Push();
    SpriteMtx_Scale(size, size);
    Sprite_TransformNum(sprite, 1, 4);
    MtxStack_Pop(1);
    MtxStack_Push();
    SpriteMtx_Scale(scale, scale);
    Sprite_Transform(&sprite[4], 1);
    Sprite_Transform(&sprite[5], 1);
    MtxStack_Pop(1);
#ifdef BT2_PC
    /* Mirrored only when it has its place: in widescreen a mirrored piece belongs to the right side (Hud_GetSide), and
     * the turning stick jumped there for a part of each turn. */
    if (pic < 8 && isFlipped) {
        sprite[4].flags |= SPRITE_FLIP_U;
    }
#endif
    Sprite_SetColorNum(sprite, 128, 128, 128, warning->alpha, 7);
}

void HudWarning_Draw(s32 idx) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(idx)->warning;

    Sprite_ClearAlpha(&sprite[0], 1);
    HudEnv_BeginAlphaOnly();
    Sprite_Draw((SpriteTex *)files->unkC, &sprite[0], 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
    HudEnv_EndAlphaOnly();
    Sprite_Draw((SpriteTex *)files->unkC, &sprite[3], 1, HUD_TEX_ADDR, HUD_CLUT_ADDR, 0, 0);
}

/* Returns whether there is something to draw. */
s32 HudWarning_Update(HudWarning *warning, s32 idx, s32 side) {
    s32 kind = -1;
    s32 isCircle = 0;
    u32 wait = 0;
    s32 pic = 0;
    s32 isFlipped = 0;
    Sprite *sprite = BattleHud_GetSide(idx)->warning;
    s32 circle[8][2] = { { 3, 0 }, { 4, 0 }, { 5, 0 }, { 6, 0 }, { 7, 0 }, { 6, 1 }, { 5, 1 }, { 4, 1 } };
    s32 pics[8][2] = { { 8, 9 }, { 10, 11 }, { 12, 13 }, { 14, 15 }, { 9, 9 }, { 11, 11 }, { 13, 13 }, { 15, 15 } };

    if (Side_AsksPressCircle(side)) {
        kind = 0;
    }
    if (Side_AsksPressCross(side)) {
        kind = 1;
    }
    if (Side_AsksPressSquare(side)) {
        kind = 2;
    }
    if (Side_AsksPressTriangle(side)) {
        kind = 3;
    }
    if (Side_AsksHoldCircle(side)) {
        kind = 4;
    }
    if (Side_AsksHoldCross(side)) {
        kind = 5;
    }
    if (Side_AsksHoldSquare(side)) {
        kind = 6;
    }
    if (Side_AsksHoldTriangle(side)) {
        kind = 7;
    }
#ifdef BT2_PC
    if (PC_SETTINGS->useStruggleButton && Side_AsksTurnStick(side)) {
        kind = 2;
    } else
#endif
    if (Side_AsksTurnStick(side)) {
        kind = -1;
        isCircle = 1;
        warning->isCircle = 1;
        wait = 1;
        warning->kind = kind;
    } else if (kind >= 0) {
        wait = 1;
        isCircle = 0;
        warning->isCircle = 0;
        warning->kind = kind;
    } else {
        isCircle = 0;
        kind = -1;
    }
    if (isCircle || kind >= 0) {
        warning->alpha += 15;
        if (warning->alpha > 128) {
            warning->alpha = 128;
        }
        if (warning->alpha == 128) {
            if (Timer_Step(&warning->timer)) {
                if (warning->timer.value == 1.0f) {
                    Timer_Start(&warning->timer, 0.1f, 1.0f, 0.0f);
                } else {
                    Timer_Start(&warning->timer, 0.1f, 0.0f, 1.0f);
                }
            }
            if (isCircle) {
                pic = circle[warning->num & 7][0];
                isFlipped = circle[warning->num & 7][1] != 0;
                warning->num++;
                if (warning->num == 8) {
                    warning->num = 0;
                }
            } else if (kind >= 0) {
                pic = pics[kind][warning->num & 1];
                if (warning->count++ > wait) {
                    warning->count = 0;
                    warning->num++;
                    if (warning->num == 2) {
                        warning->num = 0;
                    }
                }
            }
        } else {
            if (isCircle) {
                pic = 2;
            } else if (kind >= 0) {
                pic = pics[kind][0];
            }
            Timer_Start(&warning->timer, 0.1f, 0.0f, 1.0f);
        }
    } else {
        warning->alpha -= 15;
        if (warning->alpha < 0) {
            Timer_Start(&warning->timer, 0.1f, 0.0f, 1.0f);
            warning->alpha = 0;
            warning->count = 0;
            warning->num = 0;
            return 0;
        }
        if (warning->isCircle) {
            pic = 2;
        } else if (warning->kind >= 0) {
            pic = pics[warning->kind][0];
        }
        if (Timer_Step(&warning->timer)) {
            if (warning->timer.value == 1.0f) {
                Timer_Start(&warning->timer, 0.1f, 1.0f, 0.0f);
            }
        }
    }
    HudWarning_SetSprites(sprite, warning, pic, isFlipped, kind >= 4);
    return 1;
}

void HudWarning_UpdateAll(void) {
    BattleHud *hud = BattleHud_GetWork();
    s32 num = (gBattle->flags & BATTLE_FLAG_SPLIT) ? 2 : 1;
    Vec2 pos[3] = { { 20.0f, 348.0f }, { 20.0f, 348.0f }, { 276.0f, 348.0f } };
    s32 i;

    if (!(gBattle->flags & 0x100)) {
        if (num != 1 && (Side_IsInClash(0) || Side_IsInClash(1) || Side_IsInBeamStruggle(0) || Side_IsInBeamStruggle(1))) {
            pos[2].x = 428.0f;
        }
        for (i = 0; i < num; i++) {
#ifdef BT2_PC
            if (num == 1 || PC_SETTINGS->onlineSide) {
#else
            if (num == 1) {
#endif
                hud->warning[i].pos = pos[0];
            } else {
                hud->warning[i].pos = pos[i + 1];
            }
            MtxStack_Push();
            MtxStack_Push();
            hud->warning[i].isShown = HudWarning_Update(&hud->warning[i], i, BattleHud_GetUnk91F0(i));
            MtxStack_Pop(1);
            MtxStack_Pop(1);
        }
    }
}

void HudWarning_DrawAll(void) {
    BattleHudFiles *files = BattleHud_GetFiles();
    BattleHud *hud = BattleHud_GetWork();
    s32 num = (gBattle->flags & BATTLE_FLAG_SPLIT) ? 2 : 1;
    s32 i;

    SpriteTex_Reset((SpriteTex *)files->unkC);
    for (i = 0; i < num; i++) {
#ifdef BT2_PC
        if (num != 1 && PC_SETTINGS->onlineSide && i != PC_SETTINGS->onlineSide - 1) {
            continue;
        }
#endif
        if (hud->warning[i].isShown) {
            HudWarning_Draw(i);
        }
    }
}

s32 HudWarning_Run(void) {
    HudWarning_UpdateAll();
    HudWarning_DrawAll();
    return 0;
}
