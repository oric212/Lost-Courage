#ifndef BATTLE_BATTLE_SCENE_H
#define BATTLE_BATTLE_SCENE_H

#include "battle/eft_task.h"

void BtlScene_Init(s32 layers); /* 0: the usual ones */
void BtlScene_Term(void);
void BtlScene_Update(void);
void BtlScene_PostUpdate(void);
void BtlScene_Reset(s32 what);
void BtlScene_Draw(u8 isFirst);
u32 *BtlScene_GetCommonEntry(s32 idx);
u32 *BtlScene_GetPackEntry(u32 *pack, s32 idx);
s32 BtlScene_IsTimeStopped(void);
s32 BtlScene_IsSideStopped(s32 side);
s32 BtlScene_IsAnyStopped(s32 side);
s32 BtlScene_IsWholeScreen(void);
void BtlScene_SetCharCount(s32 num);
s32 BtlScene_GetCharCount(void);
s32 BtlScene_IsSecondView(void);
s32 BtlScene_IsCharInView(s32 side);
s32 func_00126630(void);
void BtlScene_SetSingleView(s32 isSingle);
s32 BtlScene_IsSingleView(void);
void BtlScene_FreeLayer0(void);
void BtlScene_CreateLayer0(void);
EftGroup *BtlScene_GetGroup(void);
s32 BtlScene_IsEffectStopped(s32 side, s32 kind);
s32 BtlScene_IsEffectHidden(s32 side, s32 kind);
void BtlScene_RequestStageChange(void);
s32 BtlScene_IsStageChangeRequested(void);
void BtlScene_ClearStageChangeRequest(void);
void BtlScene_CheckStageChange(void);
void BtlScene_InitGroup(void *parent);
void BtlScene_CreateLayers(EftGroup *group);
void BtlScene_FreeLayers(void);
void BtlScene_UpdateRecords(void);

/* The camera cut of an attack. */
typedef struct {
    s32 anim;
    s32 side; /* -1: none */
    s32 unk8;
} EftCamArg;

void EftCam_Init(void);
void EftCam_Term(void);
void EftCam_Clear(void);
void EftCam_Start(EftCamArg *arg);
void EftCam_SetHold(s32 isHold);
void EftCam_SetPaused(u8 isPaused);
s32 EftCam_IsPaused(void);
s32 EftCam_IsActive(void);
void EftCam_Stop(void);
void EftCam_Update(void);

#endif
