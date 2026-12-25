#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "sys/lib.h"

/* The camera cut of an attack: plays a recorded camera along with the fighter. */

typedef struct {
    EftCamArg arg;
    u8 isActive;
    u8 isPaused;
    u8 isHold; /* stays on the last picture */
    s32 side;
} EftCam; /* 0x14 */

typedef struct {
    u8 unk0[0x18580];
} CharFile;

typedef struct {
    CharFile *file;
} CharFiles;

extern CharFiles *gCharaModels;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
f32 Side_GetSceneTime(s32 side);
s32 Side_IsUsingBlast(s32 side);
void CamAnim_Set(void *anim);
f32 CamAnim_GetEnd(void); /* length */
f32 CamAnim_GetTime(void); /* time */
void CamAnim_SetTime(f32 time);
void CamAnim_Show(void);
void CamAnim_Stop(void);
void CamAnim_FollowRoot(CharFile *file);

EftCam *gEftCam = NULL;

void EftCam_Init(void) {
    gEftCam = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftCam));
    memset(gEftCam, 0, sizeof(EftCam));
}

void EftCam_Term(void) {
    EftHeap_Free(EftHeap_GetCur(), gEftCam);
    gEftCam = NULL;
}

void EftCam_Clear(void) {
    if (gEftCam != NULL) {
        memset(gEftCam, 0, sizeof(EftCam));
    }
}

void EftCam_Start(EftCamArg *arg) {
    gEftCam->arg = *arg;
    CamAnim_Set(arg->anim);
    if (arg->side != -1) {
        CamAnim_FollowRoot(&gCharaModels->file[arg->side]);
    }
    CamAnim_SetTime(0.0f);
    CamAnim_Show();
    gEftCam->side = arg->side;
    gEftCam->isActive = 1;
    gEftCam->isHold = 0;
}

void EftCam_SetHold(s32 isHold) {
    gEftCam->isHold = isHold;
}

void EftCam_SetPaused(u8 isPaused) {
    if (gEftCam->isActive) {
        gEftCam->isPaused = isPaused;
    }
}

s32 EftCam_IsPaused(void) {
    return gEftCam->isPaused;
}

s32 EftCam_IsActive(void) {
    return gEftCam->isActive;
}

void EftCam_Stop(void) {
    if (gEftCam->isActive) {
        CamAnim_Stop();
        gEftCam->isActive = 0;
    }
}

void EftCam_Update(void) {
    f32 time = 0.0f;

    if (!gEftCam->isActive || gEftCam->isPaused || (gBattle->flags & BATTLE_FLAG_100)) {
        return;
    }
    if (gEftCam->side != -1) {
        if (Side_IsUsingBlast(gEftCam->side)) {
            if (gEftCam->arg.unk8 == 0x61) {
                time = Side_GetSceneTime(gEftCam->side) + 1.0f;
            } else {
                time += Side_GetSceneTime(gEftCam->side);
            }
        }
    } else {
        time = CamAnim_GetTime() + 2.0f;
    }
    if (CamAnim_GetEnd() < time) {
        CamAnim_SetTime(CamAnim_GetEnd());
        if (!gEftCam->isHold) {
            CamAnim_Stop();
            gEftCam->isActive = 0;
        }
    } else {
        CamAnim_SetTime(time);
    }
}
