#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Creates the set of every effect of the battle.
 */

/* EftSetEntry.flags */
#define SET_IN_SPLIT 0x1 /* when the screen is divided */
#define SET_IN_WHOLE 0x2 /* when it is not */
#define SET_IN_DEMO 0x4  /* the same, when func_001F4588 says so; no entry has it */

typedef struct {
    EftClass *cls;
    s32 flags;
} EftSetEntry;

typedef struct {
    EftGroup *group;
} EftSets;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void EftHeap_Reset(s32 heap);
void EftHeap_SetCur(s32 heap);
s32 EftHeap_GetCur(void);
s32 func_001F4588(void);

void EftSets_Update(EftTask *task);
void EftSets_Init(EftTask *task, void *param);
void EftSets_Term(EftTask *task);
void EftSets_Reset(EftTask *task);

extern EftClass gVanishMainClass;
extern EftClass gSolarFlareSetClass;
extern EftClass gKiBlastSetClass;
extern EftClass gPowerFxSetClass;
extern EftClass gChargeFxSetClass;
extern EftClass gBlastObjSetClass;
extern EftClass gEftShockSetClass;
extern EftClass gBodyRingClass;
extern EftClass gCharaSparkClass;
extern EftClass gStruggleSetClass;
extern EftClass gEftRayBundleGroupClass;
extern EftClass gEftRayGroupClass;
extern EftClass gBodySparkClass;
extern EftClass gBladeMainClass;
extern EftClass gGatherBallClass;
extern EftClass gBodyFxClass;
extern EftClass gFlatBeamMainClass;
extern EftClass gThrownSetClass;
extern EftClass gLimbFxSetClass;
extern EftClass gTwinFxSetClass;
extern EftClass gNodeSwarmMainClass;
extern EftClass gSideSwarmSetClass;
extern EftClass gKiDiscSetClass;
extern EftClass gShotHitSetClass;
extern EftClass gShotRaySetClass;
extern EftClass gRopeSetClass;
extern EftClass gRibbonSetClass;
extern EftClass gOrbSetClass;
extern EftClass gRushBallSetClass;
extern EftClass gLightTailSetClass;
extern EftClass gDashSetClass;
extern EftClass gAuraSetClass;
extern EftClass gLightningSetClass;
extern EftClass gPicFxMainClass;
extern EftClass gCharaBurstSetClass;
extern EftClass gBackPuffClass;
extern EftClass gStageFxClass;
extern EftClass gEftStreakClass;
extern EftClass gParticleSetClass;
extern EftClass gHitSparkClass;
extern EftClass gFlashSetClass;
extern EftClass gTrailSetClass;
extern EftClass gStreakSetClass;
extern EftClass gCometMainClass;
extern EftClass gSwarmMainClass;
extern EftClass gArcSetClass;
extern EftClass gJetSetClass;
extern EftClass gSpiralSetClass;
extern EftClass gEmitSetClass;
extern EftClass gWhirlSetClass;
extern EftClass gCoronaMainClass;
extern EftClass gGlowMainClass;
extern EftClass gSwirlSetMainClass;
extern EftClass gSwirlMainClass;
extern EftClass gLightFxSetClass;
extern EftClass gFocusSetClass;
extern EftClass gViewVeilClass;
extern EftClass gScreenFlashSetClass;
extern EftClass gSeRepeatMainClass;

EftClass gEftSetsClass = { EftSets_Update, EftSets_Init, EftSets_Term, NULL, EftSets_Reset, NULL };

EftSetEntry gEftSetTable[] = {
    { &gVanishMainClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gSolarFlareSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gKiBlastSetClass, SET_IN_SPLIT },
    { &gPowerFxSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gChargeFxSetClass, SET_IN_SPLIT },
    { &gBlastObjSetClass, SET_IN_SPLIT },
    { &gEftShockSetClass, SET_IN_SPLIT },
    { &gBodyRingClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gCharaSparkClass, SET_IN_SPLIT },
    { &gStruggleSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gEftRayBundleGroupClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gEftRayGroupClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gBodySparkClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gBladeMainClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gGatherBallClass, SET_IN_SPLIT },
    { &gBodyFxClass, SET_IN_SPLIT },
    { &gFlatBeamMainClass, SET_IN_SPLIT },
    { &gThrownSetClass, SET_IN_SPLIT },
    { &gLimbFxSetClass, SET_IN_SPLIT },
    { &gTwinFxSetClass, SET_IN_SPLIT },
    { &gNodeSwarmMainClass, SET_IN_SPLIT },
    { &gSideSwarmSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gKiDiscSetClass, SET_IN_SPLIT },
    { &gShotHitSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gShotRaySetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gRopeSetClass, SET_IN_SPLIT },
    { &gOrbSetClass, SET_IN_SPLIT },
    { &gRushBallSetClass, SET_IN_SPLIT },
    { &gLightTailSetClass, SET_IN_SPLIT },
    { &gDashSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gAuraSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gLightningSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gPicFxMainClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gRibbonSetClass, SET_IN_SPLIT },
    { &gCharaBurstSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gBackPuffClass, SET_IN_SPLIT },
    { &gStageFxClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gEftStreakClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gParticleSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gHitSparkClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gFlashSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gTrailSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gStreakSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gCometMainClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gSwarmMainClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gArcSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gJetSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gSpiralSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gEmitSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gWhirlSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gCoronaMainClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gGlowMainClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gSwirlSetMainClass, SET_IN_SPLIT },
    { &gSwirlMainClass, SET_IN_SPLIT },
    { &gLightFxSetClass, SET_IN_SPLIT },
    { &gFocusSetClass, SET_IN_SPLIT | SET_IN_WHOLE },
    { &gViewVeilClass, SET_IN_SPLIT },
    { &gScreenFlashSetClass, SET_IN_SPLIT },
    { &gSeRepeatMainClass, SET_IN_SPLIT },
};

#define EFT_SET_NUM (s32)(sizeof(gEftSetTable) / sizeof(gEftSetTable[0]))

EftSets *gEftSets = NULL;

void EftSets_Init(EftTask *task, void *param) {
    s32 i;

    EftHeap_SetCur(1);
    gEftSets = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftSets));
    gEftSets->group = NULL;
    gEftSets->group = func_001F3048(task, EFT_SET_NUM, 0);
    for (i = 0; i < EFT_SET_NUM; i++) {
        if (!BtlScene_IsWholeScreen()) {
            if (gEftSetTable[i].flags & SET_IN_SPLIT) {
                func_001F3398(gEftSets->group, gEftSetTable[i].cls, NULL);
            }
        } else {
            if (gEftSetTable[i].flags & SET_IN_WHOLE) {
                func_001F3398(gEftSets->group, gEftSetTable[i].cls, NULL);
            }
            if (gEftSetTable[i].flags & SET_IN_DEMO) {
                if (func_001F4588()) {
                    func_001F3398(gEftSets->group, gEftSetTable[i].cls, NULL);
                }
            }
        }
    }
}

void EftSets_Term(EftTask *task) {
    EftHeap_SetCur(1);
    EftHeap_Free(EftHeap_GetCur(), gEftSets);
    gEftSets = NULL;
    EftHeap_Reset(1);
}

void EftSets_Update(EftTask *task) {
}

void EftSets_Reset(EftTask *task) {
}
