#ifndef BATTLE_BATTLE_HUD_H
#define BATTLE_BATTLE_HUD_H

#include "types.h"

/* Picture archives, parts of one file. */
typedef struct {
    u32 *unk0;
    u32 *unk4;
    u32 *unk8;
    u32 *unkC;
    u32 *unk10;
    u32 *unk14; /* the only one in mode 6 */
} BattleHudFiles; /* 0x18 */

typedef struct {
    u8 unk0[0x3E40];
} BattleHudSide; /* 0x3E40 */

typedef struct {
    u8 unk0[0x3C];
} BattleHudAnim; /* 0x3C */

typedef struct {
    BattleHudAnim center;
    BattleHudAnim fight; /* guess */
    BattleHudAnim unk78;
    u8 unkB4[0x1C];
    u8 unkD0[0xEA0];
    u8 unkF70[0x150];
    u8 unk10C0[0x290];
    s32 (*centerFunc)(void); /* these four return 1 when they are over */
    s32 (*fightFunc)(void);
    s32 unk1358;
    s32 (*unkF70Func)(void);
    s32 (*unkD0Func)(void);
    u8 unk1364[0xC];
    BattleHudFiles files;
    u8 unk1388[8];
    BattleHudSide side[2];
    u8 unk9010[0x1E0];
    s32 unk91F0;
    s32 unk91F4;
    u8 unk91F8[8];
} BattleHud; /* 0x9200 */

void BattleHud_Reset(void);
void BattleHud_Init(void);
void BattleHud_Exit(void);
void BattleHud_Update(void);
void BattleHud_Draw(void);
void BattleHud_DrawBars(void);
s32 BattleHud_GetUnk91F0(s32 idx);
BattleHud *BattleHud_GetWork(void);
BattleHudFiles *BattleHud_GetFiles(void);
BattleHudSide *BattleHud_GetSides(void);
BattleHudSide *BattleHud_GetSide(s32 side);
void BattleHud_ShowReady(void);
void BattleHud_ShowFight(void);
void BattleHud_ShowKo(void);
void BattleHud_ShowKo2(void);
void BattleHud_ShowTimeUp(void);
void BattleHud_ShowRingOut(void);
void BattleHud_ShowWin(void);
void BattleHud_ShowLose(void);
void BattleHud_ShowUnk119630(void);
void BattleHud_StartUnkF70(void);
void BattleHud_StartUnkD0(void);
void BattleHud_StopUnkF70(void);
void BattleHud_StopUnkD0(void);

#endif
