#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_view.h"
#include "battle/battle_work.h"
#include "battle/cam_anim.h"
#include "gfx/bloom.h"
#include "gfx/dash_blur.h"
#include "gfx/depth_alpha.h"
#include "gfx/post_fx.h"
#include "gfx/ripple.h"
#include "gfx/shock_wave.h"
#include "gfx/stage.h"
#include "gfx/tex_file.h"
#include "gfx/warp_ring.h"
#include "gfx/water_warp.h"
#include "sys/file.h"
#include "sys/lib.h"

/* The effects on the finished picture of a fight, in the order in which they are drawn. */

#define FLAG_STILL 0x100
#define FLAG_NO_GLOW 0x400000000000000
#define FLAG_WHOLE 0x2000000000 /* guess: a scene on the whole screen */

u8 *Stage_GetFx(s32 idx); /* a setting in the stage's file, NULL: it has none */

PostFx *gPostFx = NULL;

void PostFx_ResetGlare(void) {
    gPostFx->glare.isReset = 1;
}

void PostFx_SetOff(u8 isOff) {
    gPostFx->isOff = isOff;
}

void PostFx_Reset(void) {
    FxFade_Reset(&gPostFx->fade);
    CrossFade_Reset(&gPostFx->cross);
    ((void (*)(DepthBlur *))func_0027C2D8)(&gPostFx->blur);
    SunGlare_Reset(&gPostFx->glare);
    func_00280938(&gPostFx->tint);
    func_00280938(&gPostFx->tintWater);
    WarpRing_Reset();
    DashBlur_Reset();
    ShockWave_Reset();
    gPostFx->clearMain = 1;
    gPostFx->clearMain = 1;
    gPostFx->isOff = 0;
    gPostFx->hasWater = Stage_GetWater(&gPostFx->waterHeight);
    DepthTint_Set(&gPostFx->tint, Stage_GetFx(0), 1);
    DepthTint_Set(&gPostFx->tintWater, Stage_GetFx(1), 0);
    SunGlare_Set(&gPostFx->glare, Stage_GetFx(2));
    DepthBlur_Set(&gPostFx->blur, Stage_GetFx(3));
}

void PostFx_Init(void) {
    gPostFx = Mem_Alloc(sizeof(PostFx));
    memset(gPostFx, 0, sizeof(PostFx));
    FxFade_Init(&gPostFx->fade);
    CrossFade_Init(&gPostFx->cross);
    DepthAlpha_Init(&gPostFx->alphaPalette, 0x3E80);
    DepthBlur_Init(&gPostFx->blur, 0x3E84);
    DepthTint_Init(&gPostFx->tint, 0x3E60);
    DepthTint_Init(&gPostFx->tintWater, 0x3E60);
    SunGlare_Init(&gPostFx->glare, 0x3E88);
    DepthNear_Init(&gPostFx->nearPalette, 0x3E94);
    DashBlur_Init();
    ShockWave_Init();
    WaterWarp_Init();
    Ripple_Init(0x3E9C);
    Outline_Init(&gPostFx->outline, 0x3E8C);
    PartGlow_Init(&gPostFx->glow, 0x3E90);
    MotionBlur_Init(&gPostFx->motion, 0x3E98);
    DepthPalette_Init(&gPostFx->palette, 0x3E7C);
    WarpRing_Init();
    PostFx_Reset();
}

void PostFx_Term(void) {
    CrossFade_Term(&gPostFx->cross);
    Mem_Free(gPostFx);
    gPostFx = NULL;
    DashBlur_Term();
    ShockWave_Term();
    WaterWarp_Term();
    Ripple_Term();
    WarpRing_Term();
}

void PostFx_Update(void) {
    if (gPostFx->isOff) {
        return;
    }
    gPostFx->hasGlow = 0;
    FxFade_Update(&gPostFx->fade);
    if (!(gBattle->flags & FLAG_STILL) && gBattle->unk4) {
        SunGlare_Update(&gPostFx->glare);
    }
}

/* After the models were drawn with their glow. */
void PostFx_DrawModels(void) {
    if (gPostFx->isOff) {
        return;
    }
    GsReg_SetScissor(0, 511, 0, 447);
    ((void (*)(PartGlow *))PartGlow_ResetRegs)(&gPostFx->glow);
    Outline_Draw(&gPostFx->outline);
    if (!(gBattle->flags & FLAG_NO_GLOW)) {
        PartGlow_Draw(&gPostFx->glow);
        gPostFx->hasGlow = 1;
    }
}

/* After the stage, in front of the fighters. */
void PostFx_DrawStage(void) {
    VuMtx mtx;

    if (gPostFx->isOff) {
        return;
    }
    if (gPostFx->clearMain) {
        Bloom_ClearTrail(1);
        gPostFx->clearMain = 0;
    }
    if (gPostFx->clearOther) {
        Bloom_ClearTrail(0);
        gPostFx->clearMain = 0;
    }
    DepthAlpha_Draw(&gPostFx->alphaPalette);
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        DepthTint_Draw(&gPostFx->tint);
    } else if (gPostFx->hasWater && (gBattle->flags & 3)) {
        sceVu0InversMatrix(mtx, gCamera->view);
        if (mtx[3][1] > gPostFx->waterHeight) {
            DepthTint_Draw(&gPostFx->tintWater);
        } else {
            DepthTint_Draw(&gPostFx->tint);
        }
    } else {
        DepthTint_Draw(&gPostFx->tint);
    }
    if (!(gBattle->flags & FLAG_NO_GLOW)) {
        SunGlare_Draw(&gPostFx->glare);
    }
    if (!(gBattle->flags & FLAG_NO_GLOW)) {
        ((void (*)(DepthBlur *, s32))DepthBlur_Draw)(&gPostFx->blur, 1);
    }
    if ((gBattle->flags & 3) && !(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        MotionBlur_Draw(&gPostFx->motion);
    }
    if (Stage_GetFx(9) != NULL && *Stage_GetFx(9)) {
        Ripple_Draw();
    }
    FxFade_Draw(&gPostFx->fade);
}

void PostFx_UpdateFade(void) {
    if (!gPostFx->isOff) {
        func_00282260(&gPostFx->fade);
    }
}

/* After everything in the stage: what smears and bends the picture of each view. */
void PostFx_DrawViews(void) {
    VuMtx mtx;

    if (gPostFx->isOff) {
        return;
    }
    if (gPostFx->hasGlow) {
        DepthNear_Draw(&gPostFx->nearPalette);
    }
    if (gBattle->flags & 3) {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            ShockWave_Draw(1, 0);
            ShockWave_Draw(1, 1);
        } else {
            ShockWave_Draw(0, gBattleView->cur->idx);
        }
    }
    if (gPostFx->hasWater) {
        if (gBattle->flags & 3) {
            if (gBattle->flags & BATTLE_FLAG_SPLIT) {
                if (CamAnim_CheckOn()) {
                    sceVu0InversMatrix(mtx, gCamera->view);
                    if (mtx[3][1] > gPostFx->waterHeight) {
                        WaterWarp_Draw(0, 0);
                    }
                } else if (gBattleView->cur->isHalf == 0) {
                    if (gBattleView->cur->pos[1] > gPostFx->waterHeight) {
                        WaterWarp_Draw(0, 0);
                    }
                } else {
                    if (gPostFx->waterHeight < gBattleView->view[0].pos[1]) {
                        WaterWarp_Draw(1, 0);
                    }
                    if (gPostFx->waterHeight < gBattleView->view[1].pos[1]) {
                        WaterWarp_Draw(1, 1);
                    }
                }
            } else {
                if (CamAnim_CheckOn()) {
                    sceVu0InversMatrix(mtx, gCamera->view);
                    if (mtx[3][1] > gPostFx->waterHeight) {
                        WaterWarp_Draw(0, 0);
                    }
                } else if (gBattleView->cur->pos[1] > gPostFx->waterHeight) {
                    WaterWarp_Draw(0, 0);
                }
            }
        }
    }
    if (gBattle->flags & 3) {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            if (CamAnim_CheckOn()) {
                DashBlur_Draw(0, 0);
            } else if (gBattleView->cur->isHalf == 0) {
                DashBlur_Draw(0, gBattleView->cur->idx);
            } else {
                DashBlur_Draw(1, 0);
                DashBlur_Draw(1, 1);
            }
        } else {
            if (CamAnim_CheckOn()) {
                DashBlur_Draw(0, 0);
            } else {
                DashBlur_Draw(0, gBattleView->cur->idx);
            }
        }
        WarpRing_Update();
        WarpRing_Draw();
    }
    if ((gBattle->flags & FLAG_WHOLE) || BtlScene_IsWholeScreen()) {
        DashBlur_Draw(0, 0);
    }
}

void PostFx_DrawLast(void) {
    if (!gPostFx->isOff) {
        CrossFade_Update(&gPostFx->cross);
        CrossFade_Draw(&gPostFx->cross);
        FxFade_DrawLast(&gPostFx->fade);
        FxFade_ClearDone(&gPostFx->fade);
    }
}

void PostFx_ClearTrail(s32 isMain) {
    if (isMain == 0) {
        gPostFx->clearOther = 1;
    }
    if (isMain == 1) {
        gPostFx->clearMain = isMain;
    }
}
