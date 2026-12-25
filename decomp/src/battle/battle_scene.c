#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/eft_root.h"
#include "battle/shot.h"
#include "battle/stg_break.h"
#include "game/save_data.h"
#include "gfx/bubble.h"
#include "gfx/screen_tex.h"
#include "gfx/surface.h"
#include "gfx/water.h"
#include "sys/vu0.h"
#include "sys/lib.h"

/* The scene that holds the effects of a battle: its layers, who may move in it and who is drawn. */

#define SCENE_STAGE_CHANGE 1

/* Which layers of `group` exist. */
#define LAYER_14 0x1
#define LAYER_8 0x2
#define LAYER_C 0x4
#define LAYER_10 0x8
#define LAYER_18 0x10

typedef struct {
    void *root;
    EftGroup *group;
    EftTask *unk8;
    EftTask *unkC;
    EftTask *unk10;
    EftTask *unk14;
    EftTask *unk18;
    s32 layers;
    s32 isSecondView;
    u8 isSingleView;
    s32 flags;
} BtlScene; /* 0x2C */

typedef struct {
    u8 unk0[0x58];
    u8 unk58;
} ModelWork;

extern EftClass gBtlSceneGroupClass;
extern EftClass gEftSetsClass;
extern EftClass gEftDemoClass;

void ViewClip_Init(void);
void PicTexList_Init(void);
void PicTexList_Term(void);
void PicTexList_Clear(void);
void PicTexList_Send(void);
void EftHeap_Init(s32 arg0);
void EftHeap_Term(void);
void EftHeap_Reset(s32 arg0);
void EftHeap_SetCur(s32 arg0);
void func_001EBFE8(s32 arg0);
void EftGroup_Update(void *root);
void EftGroup_PostUpdate(void *root);
void EftGroup_Reset(void *root, s32 arg1);
void EftGroup_Draw(void *root);
EftGroup *EftGroup_Create(EftTask *owner, u32 num, u32 workSize);
void EftGroup_Delete(void *root);
EftTask *EftGroup_AddFirst(EftGroup *group, EftClass *cls, void *param);
EftTask *EftGroup_AddFront(EftGroup *group, EftClass *cls, void *param);
void EftTask_Free(EftTask *task);
void EftTex_Init(void);
void EftTex_Term(void);
void EftTex_SendAll(void);
void EftTex_Clear(void);
u8 Side_IsInView(s32 side);
s32 Side_IsHidden(s32 side);
s32 Side_IsFrozen(s32 side);
s32 Side_IsAnyFrozen(); /* no prototype: one call has no argument */
s32 Side_IsOut(s32 side);
s32 Side_IsBattered(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
s32 Side_GetAliveNum(s32 side);
s32 Stage_IsUsed(void);
void Stage_ChangeToNext(void);
ModelWork *FxFade_GetWork(void);

BtlScene *gBtlScene = NULL;
s32 gBtlSceneCharCount = 2;

void BtlScene_Init(s32 layers) {
    gBtlScene = Mem_Alloc(sizeof(BtlScene));
    memset(gBtlScene, 0, sizeof(BtlScene));
    gBtlScene->layers = layers;
    if (layers == 0) {
        gBtlScene->layers = LAYER_8 | LAYER_C | LAYER_10 | LAYER_18;
    }
    if (BtlScene_IsWholeScreen()) {
        gBtlScene->layers = LAYER_14 | LAYER_8 | LAYER_C | LAYER_10;
        if (BtlScene_GetCharCount() >= 5) {
            BtlScene_SetCharCount(8);
        }
        if (BtlScene_GetCharCount() < 3) {
            BtlScene_SetCharCount(2);
        }
    } else {
        BtlScene_SetCharCount(2);
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        BtlScene_SetSingleView(0);
    } else {
        BtlScene_SetSingleView(1);
    }
    EftHeap_Init(0);
    Vu0_Init();
    EftTex_Init();
    ScreenTex_Init();
    EftHit_Init();
    EftCam_Init();
    PicTexList_Init();
    gBtlScene->root = EftGroup_Create(0, 1, 0);
    EftGroup_AddFirst(gBtlScene->root, &gBtlSceneGroupClass, 0);
}

void BtlScene_Term(void) {
    BtlScene_Reset(0);
    EftGroup_Delete(gBtlScene->root);
    PicTexList_Term();
    EftHit_Term();
    EftCam_Term();
    ScreenTex_Term();
    EftTex_Term();
    EftHeap_Term();
    func_001EBFE8(0);
    if (gBtlScene != NULL) {
        Mem_Free(gBtlScene);
        gBtlScene = NULL;
    }
}

void BtlScene_Update(void) {
    Vu0_InitAxisRegs();
    Vu0Cur_Init();
    PicTexList_Clear();
    EftHit_BeginFrame();
    EftCam_Update();
    EftGroup_Update(gBtlScene->root);
}

void BtlScene_PostUpdate(void) {
    EftHit_UpdateResults();
    EftHit_SpawnImpacts();
    EftGroup_PostUpdate(gBtlScene->root);
    BtlScene_UpdateRecords();
}

void BtlScene_Reset(s32 what) {
    EftCam_Clear();
    BtlScene_ClearStageChangeRequest();
    switch (what) {
    case 0:
        EftGroup_Reset(gBtlScene->root, 0);
        break;
    case 1:
        EftGroup_Reset(gBtlScene->root, 0);
        BtlScene_FreeLayers();
        BtlScene_CreateLayers(gBtlScene->group);
        break;
    case 2:
        EftGroup_Reset(gBtlScene->root, 0x800);
        break;
    case 3:
        EftGroup_Reset(gBtlScene->root, 0x1000);
        break;
    case 4:
        EftGroup_Reset(gBtlScene->root, 0x2000);
        break;
    }
}

void BtlScene_Draw(u8 isFirst) {
    gBtlScene->isSecondView = isFirst != 1;
    Vu0_InitAxisRegs();
    Vu0Cur_Init();
    if (isFirst) {
        PicTexList_Send();
        Surface_BuildPalettes();
        if (Stage_IsUsed()) {
            EftTex_SendAll();
        }
        EftTex_Clear();
    }
    ViewClip_Init();
    ScreenTex_Update();
    EftGroup_Draw(gBtlScene->root);
}

/* A part of the file with what all effects share. */
u32 *BtlScene_GetCommonEntry(s32 idx) {
    u32 *file = gBattle->files.unkC;

    return file + (file[idx] >> 2);
}

u32 *BtlScene_GetPackEntry(u32 *pack, s32 idx) {
    return pack + (pack[idx] >> 2);
}

s32 BtlScene_IsTimeStopped(void) {
    s32 isStopped = 0;

    if (gBattle->flags & BATTLE_FLAG_100) {
        isStopped = 1;
    }
    if (!Stage_IsUsed()) {
        isStopped = 1;
    }
    return isStopped;
}

s32 BtlScene_IsSideStopped(s32 side) {
    s32 isStopped = 0;

    if (Side_IsFrozen(side)) {
        isStopped = 1;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        isStopped = 1;
    }
    return isStopped;
}

s32 BtlScene_IsAnyStopped(s32 side) {
    s32 isStopped = 0;

    if (Side_IsAnyFrozen(side)) {
        isStopped = 1;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        isStopped = 1;
    }
    return isStopped;
}

s32 BtlScene_IsWholeScreen(void) {
    return (gBattle->flags & (BATTLE_FLAG_1 | BATTLE_FLAG_SPLIT)) == 0;
}

void BtlScene_SetCharCount(s32 num) {
    gBtlSceneCharCount = num;
}

s32 BtlScene_GetCharCount(void) {
    return gBtlSceneCharCount;
}

s32 BtlScene_IsSecondView(void) {
    return gBtlScene->isSecondView;
}

/* Whether a fighter is drawn in the view that is drawn now. */
s32 BtlScene_IsCharInView(s32 side) {
    if (BtlScene_IsWholeScreen()) {
        return 1;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        if (BtlScene_IsSingleView()) {
            if (EftCam_IsActive()) {
                return 1;
            }
            return Side_IsInView(side);
        }
        return BtlScene_IsSecondView() == side;
    }
    return Side_IsInView(side);
}

s32 func_00126630(void) {
    ModelWork *work;

    if (!(gBattle->flags & (BATTLE_FLAG_1 | BATTLE_FLAG_SPLIT))) {
        return 0;
    }
    if (gBattle->setup.stageLoaded == 3) {
        return 1;
    }
    work = FxFade_GetWork();
    if (work == NULL) {
        return 0;
    }
    return work->unk58 != 0;
}

void BtlScene_SetSingleView(s32 isSingle) {
    gBtlScene->isSingleView = isSingle;
}

s32 BtlScene_IsSingleView(void) {
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        return 1;
    }
    return gBtlScene->isSingleView;
}

void BtlScene_FreeLayer0(void) {
    EftHeap_SetCur(2);
    EftTask_Free(gBtlScene->unk8);
    gBtlScene->unk8 = NULL;
    EftHeap_Reset(2);
}

void BtlScene_CreateLayer0(void) {
    if (gBtlScene->unk8 == NULL) {
        gBtlScene->unk8 = EftGroup_AddFront(gBtlScene->group, &gStageEftClass, 0);
    }
}

EftGroup *BtlScene_GetGroup(void) {
    return gBtlScene->group;
}

/* Whether an effect of a fighter stands still. */
s32 BtlScene_IsEffectStopped(s32 side, s32 kind) {
    s32 isStopped = 0;

    switch (kind) {
    case 0:
        if (BtlScene_IsAnyStopped(side)) {
            isStopped = 1;
        }
        break;
    case 1:
        if (BtlScene_IsSideStopped(side)) {
            isStopped = 1;
        }
        break;
    case 3:
        if (BtlScene_IsTimeStopped()) {
            isStopped = 1;
        }
        break;
    default:
        isStopped = BtlScene_IsTimeStopped() != 0;
        break;
    }
    return isStopped;
}

s32 BtlScene_IsEffectHidden(s32 side, s32 kind) {
    s32 isHidden = 0;

    if (Side_IsHidden(side)) {
        switch (kind) {
        case 0:
            /* The original forgets the argument; `side` happens to be in its register. */
            if (Side_IsAnyFrozen()) {
                isHidden = 1;
            }
            break;
        case 1:
            if (Side_IsFrozen(side)) {
                isHidden = 1;
            }
            break;
        case 3:
            isHidden = 1;
            break;
        default:
            if (Side_IsFrozen(side)) {
                isHidden = 1;
            }
            if (!Stage_IsUsed()) {
                isHidden = 1;
            }
            break;
        }
    }
    return isHidden;
}

void BtlScene_RequestStageChange(void) {
    gBtlScene->flags |= SCENE_STAGE_CHANGE;
}

s32 BtlScene_IsStageChangeRequested(void) {
    if (gBtlScene->flags & SCENE_STAGE_CHANGE) {
        return 1;
    }
    return 0;
}

void BtlScene_ClearStageChangeRequest(void) {
    gBtlScene->flags &= ~SCENE_STAGE_CHANGE;
}

/* An attack that hits hard enough destroys the stage. */
void BtlScene_CheckStageChange(void) {
    s32 isChange = 0;
    EffectWork *work = EftHit_GetList();
    Effect *effect;
    Effect *cur;
    Effect *next;
    s32 single;
    s32 kind;
    s32 isBig;
    s32 other;
    s32 flags;
    s32 state;
    s32 isDown;
    s32 i;

    if (work == NULL) {
        return;
    }
    if (!(gBattle->flags & (BATTLE_FLAG_1 | BATTLE_FLAG_SPLIT))) {
        return;
    }
    if (gSaveData->unk808 & 1) {
        return;
    }
    if (gBattle->setup.mode == 6) {
        return;
    }
    if (gBattle->setup.unk8 != 0 && Battle_GetTimeLeft() < 10) {
        return;
    }
    if (!BattleState_IsPhase3()) {
        return;
    }
    for (i = 0, cur = work->effect; i < work->num; i++) {
        next = cur + 1;
        effect = cur;
        cur = next;
        other = Side_GetOther(effect->side);
        if (!EftHit_HasDefFlag8(effect)) {
            continue;
        }
        flags = EftHit_GetTaskFlags(i);
        state = Side_IsOut(other);
        isBig = flags & 4;
        kind = flags & 3;
        if (state) {
            isChange = 0;
            break;
        }
        single = 1;
        if (!isBig) {
            if (kind != single) {
                continue;
            }
            isDown = Side_GetAliveNum(effect->side);
            state = Side_GetAliveNum(other);
            if (!isDown || !state || !Side_IsBattered(other) || Side_IsOut(other)) {
                continue;
            }
            if (effect->task->hit & 0x4000) {
                if (effect->flags & 0x10) {
                    isChange = 1;
                    effect->flags |= 0xA;
                }
                break;
            }
        }
        isChange = 1;
        effect->flags |= 0xA;
        break;
    }
    if (BtlScene_IsStageChangeRequested()) {
        BtlScene_ClearStageChangeRequest();
        isChange = 1;
    }
    if (isChange) {
        Stage_ChangeToNext();
    }
}

void BtlScene_InitGroup(void *parent) {
    gBtlScene->group = EftTask_MakeGroup(parent, 5, 0);
    BtlScene_CreateLayers(gBtlScene->group);
}

void BtlScene_TermGroup(void) {
}

void BtlScene_UpdateGroup(void) {
}

void BtlScene_CreateLayers(EftGroup *group) {
    if (gBtlScene->layers & LAYER_14) {
        gBtlScene->unk14 = EftTask_Add(gBtlScene->group, &gEftDemoClass, 0);
    }
    if (gBtlScene->layers & LAYER_8) {
        gBtlScene->unk8 = EftTask_Add(gBtlScene->group, &gStageEftClass, 0);
    }
    if (gBtlScene->layers & LAYER_C) {
        gBtlScene->unkC = EftTask_Add(gBtlScene->group, &gShotClass, 0);
    }
    if (gBtlScene->layers & LAYER_10) {
        gBtlScene->unk10 = EftTask_Add(gBtlScene->group, &gEftSetsClass, 0);
    }
    if (gBtlScene->layers & LAYER_18) {
        gBtlScene->unk18 = EftTask_Add(gBtlScene->group, &gStgBreakClass, 0);
    }
}

void BtlScene_FreeLayers(void) {
    if (gBtlScene->layers & LAYER_10) {
        EftTask_Free(gBtlScene->unk10);
        gBtlScene->unk10 = NULL;
    }
    if (gBtlScene->layers & LAYER_C) {
        EftTask_Free(gBtlScene->unkC);
        gBtlScene->unkC = NULL;
    }
    if (gBtlScene->layers & LAYER_8) {
        EftTask_Free(gBtlScene->unk8);
        gBtlScene->unk8 = NULL;
    }
    if (gBtlScene->layers & LAYER_14) {
        EftTask_Free(gBtlScene->unk14);
        gBtlScene->unk14 = NULL;
    }
    if (gBtlScene->layers & LAYER_18) {
        EftTask_Free(gBtlScene->unk18);
        gBtlScene->unk18 = NULL;
    }
}

void BtlScene_UpdateRecords(void) {
    EffectWork *work = EftHit_GetList();
    s32 i;

    if (work == NULL) {
        return;
    }
    for (i = 0; i < work->num; i++) {
        Water_CheckEffect(&work->effect[i]);
        Bubble_Stub(&work->effect[i]);
    }
}
