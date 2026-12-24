#ifndef BATTLE_BATTLE_HUD_H
#define BATTLE_BATTLE_HUD_H

#include "gfx/sprite.h"
#include "types.h"

/* Picture archives, parts of one file. */
typedef struct {
    u32 *unk0;
    u32 *unk4;
    u32 *unk8; /* clock, health, energy */
    u32 *unkC;
    u32 *unk10;
    u32 *unk14; /* the only one in mode 6 */
} BattleHudFiles; /* 0x18 */

/* The sprites of one side. In a bar, every third sprite ends a list: shape, picture, end. */
typedef struct {
    u8 unk0[0xA20];
    Sprite health[29]; /* frame, two bars, seven lamps for the bars left, the same lit */
    u8 unk1500[0x5A0];
    Sprite ki[61]; /* five bars of 11, five lights and the end */
    u8 unk3180[0xCC0];
} BattleHudSide; /* 0x3E40 */

typedef struct {
    BattleHudSide side[2];
    Sprite clock[5]; /* frame, three digits, the end */
} BattleHudSprites; /* 0x7E60 */

typedef struct {
    f32 power;
    f32 x;
    f32 y;
} HudShake;

/* What the display of one side remembers from frame to frame. */
typedef struct {
    u8 unk0[0x690];
    s32 unk690[3];
    s32 healthState; /* 0: nothing lost lately, 1: being hit, 2: the lost part runs out */
    s32 healthShown;
    s32 healthLast;
    s32 lampAlpha[7];
    s32 kiState;
    s32 kiShown;
    s32 kiLast;
    s32 kiWait;
    s32 lightAlpha[5];
    s32 lightState[5];
    s32 unk6FC;
    s32 unk700;
    s32 unk704;
    u8 unk708[0x48];
} BattleHudState; /* 0x750 */

typedef struct {
    u8 unk0[0x3C];
} BattleHudAnim; /* 0x3C */

typedef struct {
    BattleHudAnim center;
    BattleHudAnim fight; /* guess */
    BattleHudAnim unk78;
    u8 unkB4[0x1C];
    BattleHudState state[2];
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
    BattleHudSprites sprites;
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
BattleHudSprites *BattleHud_GetSides(void);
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
