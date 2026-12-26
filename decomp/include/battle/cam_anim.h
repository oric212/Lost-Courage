#ifndef BATTLE_CAM_ANIM_H
#define BATTLE_CAM_ANIM_H

#include "battle/cam_shake.h"
#include "battle/chara.h"
#include "gfx/camera.h"

typedef struct {
    s32 flags; /* CAM_KEY_HOLD */
    f32 time;
    f32 value;
    u8 unkC[0x14];
} CamKey; /* 0x20 */

#define CAM_KEY_HOLD 0x10 /* keeps its value until the next one */

typedef struct {
    s32 channel; /* which value of CamValues */
    CamKey *key; /* in the file: an offset */
    s32 keyNum;
    s32 unkC;
} CamTrack; /* 0x10 */

typedef struct {
    f32 pos[3];
    f32 angle[3]; /* 0xC */
    s32 keyTime;  /* 0x18: the time of the last key that was hit exactly */
    f32 unk1C;
} CamValues; /* 0x20 */

/* A recorded camera. */
typedef struct {
    s32 unk0;
    s32 hasOffsets; /* not turned into addresses yet */
    CamTrack *track;
    s32 trackNum;
    s32 unk10;
    f32 end; /* 0x14: length */
    CamValues *start; /* 0x18 */
    void *unk1C;
    s32 version; /* 0x20 (guess) */
} CamAnim;

typedef struct {
    Camera camera;
    VuMtx parent; /* 0x250: what the recording moves with */
    CamValues values; /* 0x290 */
    CamAnim *anim; /* 0x2B0 */
    u8 unk2B4[0xC];
    VuVec pos; /* 0x2C0: of a camera without recording */
    VuVec angle; /* 0x2D0 */
    f32 time; /* 0x2E0 */
    f32 oldTime;
    s32 unk2E8;
    s32 unk2EC;
    Chara *chara;     /* 0x2F0: goes along with the first part of its model, */
    Chara *charaRoot; /* or with the place that it stands at (guess) */
    s32 flags;        /* 0x2F8 */
    CamShake shake;   /* 0x2FC */
    u8 isFixed;       /* 0x31C: `pos` and `angle` instead of the recording */
    u8 isScaled;      /* the height follows the size of the fighter */
} CamAnimWork; /* 0x320 */

#define CAM_ANIM_ON 0x1
#define CAM_ANIM_OFF 0x2  /* ends with this picture */
#define CAM_ANIM_AUTO 0x4 /* the time goes on by itself */
#define CAM_ANIM_ONCE 0x8 /* ends with the recording */

void CamAnim_Reset(void);
void CamAnim_Init(void);
void CamAnim_Term(void);
void CamAnim_Set(CamAnim *anim);
s32 CamAnim_Update(void);
void CamAnim_SetParent(VuMtx mtx);
f32 CamAnim_GetEnd(void);
f32 CamAnim_GetTime(void);
void CamAnim_SetTime(f32 time);
s32 CamAnim_CheckOn(void);
s32 CamAnim_IsSet(void);
void CamAnim_Show(void);
void CamAnim_Play(void);
void CamAnim_PlayOnce(void);
void CamAnim_Stop(void);
void CamAnim_Follow(Chara *chara);
void CamAnim_FollowRoot(Chara *chara);
void CamAnim_Shake(f32 time);
void CamAnim_SetFixed(f32 *pos, f32 *angle);
void CamAnim_GetFixed(f32 *pos, f32 *angle);
void CamAnim_SetScaled(u8 isOn);
void CamAnim_ClearFixed(void);
void CamAnim_PlayChara(s32 side, s32 idx);
void CamAnim_PlayFusionHere(s32 side);
void CamAnim_PlayFusionThere(s32 side);
void CamAnim_PlayFusionEnd(s32 side);
s32 CamAnim_PlayStage(s32 idx);

#endif
