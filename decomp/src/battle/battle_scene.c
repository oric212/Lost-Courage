#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "game/save_data.h"
#include "sys/lib.h"

/* The scene that holds the effects of a battle: its layers, who may move in it and who is drawn. */

#define SCENE_STAGE_CHANGE 1

typedef struct EftTask EftTask;

/* Which layers of `group` exist. */
#define LAYER_14 0x1
#define LAYER_8 0x2
#define LAYER_C 0x4
#define LAYER_10 0x8
#define LAYER_18 0x10

typedef struct {
    void *root;
    EftTask *group;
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

extern s32 D_0033FFE0[];
extern s32 D_00340070[];
extern s32 D_003400E0[];
extern s32 D_00340230[];
extern s32 D_00342A28[];
extern s32 D_00343600[];

void func_00128758(void);
void func_00128E90(void);
void func_00128EC0(void);
void func_0012B9C0(void);
void func_0012E888(void);
void func_0012E8C8(void);
void func_0012E900(void);
void func_0012F2C0(Effect *effect);
void func_00138640(void);
void func_0013BE90(Effect *effect);
void func_001E4C08(void);
void func_001E4C40(void);
void func_001E4C70(void);
void func_001E4ED0(void);
void func_001EBDC8(s32 arg0);
void func_001EBE68(void);
void func_001EBF90(s32 arg0);
void func_001EBFC8(s32 arg0);
void func_001EBFE8(s32 arg0);
void func_001F2D30(void *root);
void func_001F2DE0(void *root);
void func_001F2E60(void *root, s32 arg1);
void func_001F2F90(void *root);
EftTask *func_001F3048(void *parent, s32 arg1, s32 arg2);
void *func_001F30A8(s32 arg0, s32 arg1, s32 arg2);
void func_001F3288(void *root);
void func_001F3308(void *root, s32 *kind, s32 arg2);
EftTask *func_001F3358(EftTask *parent, s32 *kind, s32 arg2);
EftTask *func_001F3398(EftTask *parent, s32 *kind, s32 arg2);
void func_001F3660(EftTask *task);
void func_001F3768(void);
void func_001F37C0(void);
void func_001F3D10(void);
void func_001F3D98(void);
u8 func_00209888(s32 side);
s32 func_0020A508(s32 side);
s32 func_0020A658(s32 side);
s32 func_0020A6A0(); /* no prototype: one call has no argument */
s32 func_0020AE40(s32 side);
s32 func_0020B2B8(s32 side);
s32 func_0020B3D0(s32 side); /* the other side */
s32 func_0020C688(s32 side);
s32 func_00271FB0(void);
void func_00274E48(void);
ModelWork *func_00282498(void);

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
    func_001EBDC8(0);
    func_00128E90();
    func_001F3768();
    func_0012E888();
    EftHit_Init();
    EftCam_Init();
    func_001E4C08();
    gBtlScene->root = func_001F30A8(0, 1, 0);
    func_001F3308(gBtlScene->root, D_0033FFE0, 0);
}

void BtlScene_Term(void) {
    BtlScene_Reset(0);
    func_001F3288(gBtlScene->root);
    func_001E4C40();
    EftHit_Term();
    EftCam_Term();
    func_0012E8C8();
    func_001F37C0();
    func_001EBE68();
    func_001EBFE8(0);
    if (gBtlScene != NULL) {
        Mem_Free(gBtlScene);
        gBtlScene = NULL;
    }
}

void BtlScene_Update(void) {
    func_00128758();
    func_00128EC0();
    func_001E4C70();
    EftHit_BeginFrame();
    EftCam_Update();
    func_001F2D30(gBtlScene->root);
}

void BtlScene_PostUpdate(void) {
    EftHit_UpdateResults();
    EftHit_SpawnImpacts();
    func_001F2DE0(gBtlScene->root);
    BtlScene_UpdateRecords();
}

void BtlScene_Reset(s32 what) {
    EftCam_Clear();
    BtlScene_ClearStageChangeRequest();
    switch (what) {
    case 0:
        func_001F2E60(gBtlScene->root, 0);
        break;
    case 1:
        func_001F2E60(gBtlScene->root, 0);
        BtlScene_FreeLayers();
        BtlScene_CreateLayers(gBtlScene->group);
        break;
    case 2:
        func_001F2E60(gBtlScene->root, 0x800);
        break;
    case 3:
        func_001F2E60(gBtlScene->root, 0x1000);
        break;
    case 4:
        func_001F2E60(gBtlScene->root, 0x2000);
        break;
    }
}

void BtlScene_Draw(u8 isFirst) {
    gBtlScene->isSecondView = isFirst != 1;
    func_00128758();
    func_00128EC0();
    if (isFirst) {
        func_001E4ED0();
        func_00138640();
        if (func_00271FB0()) {
            func_001F3D10();
        }
        func_001F3D98();
    }
    func_0012B9C0();
    func_0012E900();
    func_001F2F90(gBtlScene->root);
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
    if (!func_00271FB0()) {
        isStopped = 1;
    }
    return isStopped;
}

s32 func_001264F0(s32 side) {
    s32 isStopped = 0;

    if (func_0020A658(side)) {
        isStopped = 1;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        isStopped = 1;
    }
    return isStopped;
}

s32 func_00126528(s32 side) {
    s32 isStopped = 0;

    if (func_0020A6A0(side)) {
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
            return func_00209888(side);
        }
        return BtlScene_IsSecondView() == side;
    }
    return func_00209888(side);
}

s32 func_00126630(void) {
    ModelWork *work;

    if (!(gBattle->flags & (BATTLE_FLAG_1 | BATTLE_FLAG_SPLIT))) {
        return 0;
    }
    if (gBattle->setup.stageLoaded == 3) {
        return 1;
    }
    work = func_00282498();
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
    func_001EBFC8(2);
    func_001F3660(gBtlScene->unk8);
    gBtlScene->unk8 = NULL;
    func_001EBF90(2);
}

void BtlScene_CreateLayer0(void) {
    if (gBtlScene->unk8 == NULL) {
        gBtlScene->unk8 = func_001F3358(gBtlScene->group, D_00340070, 0);
    }
}

EftTask *BtlScene_GetGroup(void) {
    return gBtlScene->group;
}

/* Whether an effect of a fighter stands still. */
s32 BtlScene_IsEffectStopped(s32 side, s32 kind) {
    s32 isStopped = 0;

    switch (kind) {
    case 0:
        if (func_00126528(side)) {
            isStopped = 1;
        }
        break;
    case 1:
        if (func_001264F0(side)) {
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

    if (func_0020A508(side)) {
        switch (kind) {
        case 0:
            /* The original forgets the argument; `side` happens to be in its register. */
            if (func_0020A6A0()) {
                isHidden = 1;
            }
            break;
        case 1:
            if (func_0020A658(side)) {
                isHidden = 1;
            }
            break;
        case 3:
            isHidden = 1;
            break;
        default:
            if (func_0020A658(side)) {
                isHidden = 1;
            }
            if (!func_00271FB0()) {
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
        other = func_0020B3D0(effect->side);
        if (!EftHit_HasDefFlag8(effect)) {
            continue;
        }
        flags = EftHit_GetTaskFlags(i);
        state = func_0020AE40(other);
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
            isDown = func_0020C688(effect->side);
            state = func_0020C688(other);
            if (!isDown || !state || !func_0020B2B8(other) || func_0020AE40(other)) {
                continue;
            }
            if (effect->task->flags & 0x4000) {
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
        func_00274E48();
    }
}

void func_00126AD0(void *parent) {
    gBtlScene->group = func_001F3048(parent, 5, 0);
    BtlScene_CreateLayers(gBtlScene->group);
}

void func_00126B00(void) {
}

void func_00126B08(void) {
}

void BtlScene_CreateLayers(EftTask *group) {
    if (gBtlScene->layers & LAYER_14) {
        gBtlScene->unk14 = func_001F3398(gBtlScene->group, D_00343600, 0);
    }
    if (gBtlScene->layers & LAYER_8) {
        gBtlScene->unk8 = func_001F3398(gBtlScene->group, D_00340070, 0);
    }
    if (gBtlScene->layers & LAYER_C) {
        gBtlScene->unkC = func_001F3398(gBtlScene->group, D_00340230, 0);
    }
    if (gBtlScene->layers & LAYER_10) {
        gBtlScene->unk10 = func_001F3398(gBtlScene->group, D_00342A28, 0);
    }
    if (gBtlScene->layers & LAYER_18) {
        gBtlScene->unk18 = func_001F3398(gBtlScene->group, D_003400E0, 0);
    }
}

void BtlScene_FreeLayers(void) {
    if (gBtlScene->layers & LAYER_10) {
        func_001F3660(gBtlScene->unk10);
        gBtlScene->unk10 = NULL;
    }
    if (gBtlScene->layers & LAYER_C) {
        func_001F3660(gBtlScene->unkC);
        gBtlScene->unkC = NULL;
    }
    if (gBtlScene->layers & LAYER_8) {
        func_001F3660(gBtlScene->unk8);
        gBtlScene->unk8 = NULL;
    }
    if (gBtlScene->layers & LAYER_14) {
        func_001F3660(gBtlScene->unk14);
        gBtlScene->unk14 = NULL;
    }
    if (gBtlScene->layers & LAYER_18) {
        func_001F3660(gBtlScene->unk18);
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
        func_0013BE90(&work->effect[i]);
        func_0012F2C0(&work->effect[i]);
    }
}
