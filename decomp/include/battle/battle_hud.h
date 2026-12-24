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
    Sprite team[3];
    Sprite face[2]; /* the fighter to change to */
    Sprite frame[20]; /* frame, five signs; 7: red light; 9: ten for the flames */
    Sprite portrait[2];
    Sprite health[29]; /* frame, two bars, seven lamps for the bars left, the same lit */
    Sprite blast[15]; /* number, four signs, number lit twice, bar */
    Sprite ki[61]; /* five bars of 11, five lights and the end */
    Sprite sign[12]; /* two bars and a light */
    Sprite arrow[3];
    Sprite radar[12];
    Sprite warning[7];
} BattleHudSide; /* 0x3E40 */

typedef struct {
    BattleHudSide side[2];
    Sprite clock[5]; /* frame, three digits, the end */
} BattleHudSprites; /* 0x7E60 */

typedef struct {
    s32 x;
    s32 y;
} HudPos;

typedef struct {
    f32 power;
    f32 x;
    f32 y;
} HudShake;

/* Goes from one value to another in a given time. */
typedef struct {
    s32 unk0;
    s32 unk4;
    f32 frames;
    f32 step;
    f32 value;
    f32 end;
} HudTimer;

/* What the display of one side remembers from frame to frame. */
typedef struct {
    HudShake shake;
    u8 unkC[8];
    HudTimer healthTimer;
    HudTimer kiTimer;
    HudTimer blastTimer;
    u8 unk5C[0x18];
    HudTimer signTimer;
    u8 unk8C[0x604];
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
    s32 flameAlpha;
    s32 blastAlpha;
    s32 blastNum;
    HudPos signPos[4];
    s32 teamLeft; /* fighters who can still fight */
    s32 isTeamShown;
    s32 teamX;
    s32 signStep;
    f32 faceAngle;
    s32 unk73C;
    f32 unk740;
    s32 isShown;
    s32 slideX;
    s32 unk74C;
} BattleHudState; /* 0x750 */

/* One large message in the middle. */
typedef struct {
    s32 step;
    HudTimer timer;
    HudTimer timer2;
    Vec2 pos;
} BattleHudAnim; /* 0x3C */

/* A sign that appears beside a fighter. */
typedef struct {
    u8 isCircle; /* an arrow that turns, instead of a sign */
    s32 kind;
    s32 isShown;
    s32 alpha;
    u32 count;
    s32 num; /* of the picture */
    HudTimer timer;
    Vec2 pos;
} HudWarning; /* 0x38 */

typedef struct {
    s32 step;
    HudTimer timer;
} HudPulse;

/* A picture that slides in, stays and slides out. */
typedef struct {
    s32 kind;
    s32 step;
    s32 fighter;
    s32 side;
    HudTimer timer;
    Vec2 pos;
} HudMessage; /* 0x30 */

/* The counters beside a fighter, and the message above them. */
typedef struct {
    u8 isHitsShown;
    u8 isDamageShown;
    u8 isUnk2Shown;
    s32 hits;
    s32 unk8;
    Vec2 pos;
    Vec2 hitsPos;
    Vec2 damagePos;
    Vec2 unk24;
    HudTimer hitsTimer;
    HudTimer unk44;
    HudTimer damageTimer;
    HudMessage message;
    s32 (*messageFunc)(Sprite *dst, HudMessage *msg); /* returns 1 when it is over */
} HudCombo; /* 0xA8 */

/* A ring that grows around a point of the radar. */
typedef struct {
    f32 radius;
    f32 end;
    s32 isShown;
    s32 pos[2];
    u32 color;
} HudRadarRing; /* 0x18 */

typedef struct {
    f32 range;
    f32 far;
    f32 border;
    f32 near;
    f32 unk10; /* radius of the battlefield, guess */
    f32 zoom; /* 0: near, 1: far */
    HudRadarRing enemy;
    HudRadarRing item;
    HudRadarRing own;
    f32 pulse;
    u8 unk64[0xC];
    f32 mtx[4][4] __attribute__((aligned(16)));
    f32 view[4][4];
    f32 scale;
    u8 unkF4[0xC];
    f32 pos[4];
} HudRadar; /* 0x110 */

typedef struct {
    BattleHudAnim center;
    BattleHudAnim fight; /* guess */
    BattleHudAnim unk78;
    HudPulse pause;
    BattleHudState state[2];
    HudCombo combo[2];
    HudWarning warning[2];
    HudRadar radar[2];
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
