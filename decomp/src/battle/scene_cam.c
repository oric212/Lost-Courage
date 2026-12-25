#include "common.h"
#include "battle/cam_anim.h"
#include "sys/file.h"

/* The camera of the scripted scenes: a file with up to 16 recordings, and what the script's commands call. */

#define SCENE_CAMS 16

typedef struct {
    s32 *file; /* a number, then the offsets of the recordings */
    CamAnim *anim[SCENE_CAMS];
    s32 unk44;
} SceneCam; /* 0x48 */

extern SceneCam D_00388A00;
extern u8 gBattleFlagA8;

Chara *SceneModel_Get(u16 idx, u16 unused); /* a model of the scene */

void SceneCam_LoadFile(u8 restart, u16 id);
void SceneCam_FindAnims(void);
CamAnim *SceneCam_GetAnim(s32 idx);

void SceneCam_Load(u16 id) {
    SceneCam_LoadFile(gBattleFlagA8, id);
    if (gBattleFlagA8) {
        gBattleFlagA8 = 0;
    }
}

void SceneCam_FinishLoad(void) {
    SceneCam_FindAnims();
}

void SceneCam_Play(s32 idx, s32 stays) {
    CamAnim_Set(SceneCam_GetAnim(idx));
    CamAnim_SetTime(0.0f);
    if (!stays) {
        CamAnim_PlayOnce();
    } else {
        CamAnim_Play();
    }
}

void SceneCam_Stop(void) {
    CamAnim_Stop();
}

void SceneCam_Follow(u16 idx, u16 unused) {
    CamAnim_Follow(SceneModel_Get(idx, unused));
}

s32 SceneCam_CheckOn(void) {
    return CamAnim_CheckOn();
}

s32 SceneCam_IsOver(void) {
    return CamAnim_GetEnd() == CamAnim_GetTime();
}

s32 SceneCam_Shake(f32 time) {
    CamAnim_Shake(time);
    return 1;
}

f32 SceneCam_GetTime(void) {
    return CamAnim_GetTime();
}

void SceneCam_SetFixed(f32 *pos, f32 *angle) {
    CamAnim_SetFixed(pos, angle);
}

void SceneCam_GetFixed(f32 *pos, f32 *angle) {
    CamAnim_GetFixed(pos, angle);
}

void SceneCam_Init(void) {
    memset(&D_00388A00, 0, sizeof(SceneCam));
}

void SceneCam_Term(void) {
}

void SceneCam_LoadFile(u8 restart, u16 id) {
    if (D_00388A00.file != NULL) {
        Mem_Free(D_00388A00.file);
        D_00388A00.file = NULL;
    }
    D_00388A00.file = File_QueueAdd(id, NULL, restart != 0);
}

void SceneCam_FindAnims(void) {
    s32 i;

    for (i = 0; i < SCENE_CAMS; i++) {
        D_00388A00.anim[i] = (CamAnim *)(D_00388A00.file + ((u32)D_00388A00.file[i + 1] >> 2));
    }
}

CamAnim *SceneCam_GetAnim(s32 idx) {
    return D_00388A00.anim[idx];
}

void SceneCam_Free(void) {
    CamAnim_Reset();
    if (D_00388A00.file != NULL) {
        Mem_Free(D_00388A00.file);
        D_00388A00.file = NULL;
    }
}
