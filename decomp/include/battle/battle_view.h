#ifndef BATTLE_BATTLE_VIEW_H
#define BATTLE_BATTLE_VIEW_H

#include "battle/battle_work.h"
#include "gfx/camera.h"

/* What one half of the screen shows. */
typedef struct {
    Camera camera;
    s32 idx;    /* 0x250 */
    s32 side;   /* 0x254: the fighter that it follows */
    s32 isHalf; /* 0x258: half of the screen */
    s32 unk25C;
    s32 order; /* 0x260: the larger one gets the whole screen (guess) */
    u8 unk264[0xC];
    VuVec pos;   /* 0x270 */
    VuVec angle; /* 0x280 */
    VuVec unk290;
    u8 unk2A0[0x20];
    u8 isShaken; /* 0x2C0: `shakenPos` instead of `pos` (guess) */
    f32 unk2C4;
    u8 unk2C8[8];
    VuVec shakenPos; /* 0x2D0 */
    u8 unk2E0[0x20];
} BattleView; /* 0x300 */

typedef struct {
    BattleView view[BATTLE_SIDES];
    BattleView *cur; /* 0x600 */
} BattleViewWork; /* 0x610 */

extern BattleViewWork *gBattleView;

void BattleView_SetProj(BattleView *view, u8 isLeft);
void BattleView_InitAll(void);

/* The matrix of a camera at `pos` with the angles `angle`. */
void Camera_SetView(Camera *camera, f32 *pos, f32 *angle);

void BattleView_Reset(void);
void BattleView_Init(void);
void BattleView_Term(void);
void BattleView_Select(s32 side);
void BattleView_Use(void);
void BattleView_SetHalf(s32 isHalf);
s32 BattleView_GetWhole(void);
void BattleView_Load(void);
void BattleView_Update(s32 side);
s32 BattleView_GetFirst(void);

#endif
