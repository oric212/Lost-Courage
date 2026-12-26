#ifndef BATTLE_BATTLE_WORK_H
#define BATTLE_BATTLE_WORK_H

#include "types.h"

#define BATTLE_SIDES 2
#define BATTLE_TEAM_MAX 5

/* One fighter of a team, as chosen before the battle. */
typedef struct {
    u32 chara;
    s32 unk4;
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s64 unk38;
    s32 unk40;
    s32 unk44;
    s32 unk48;
    void *face;     /* the picture in use */
    void *faceFile; /* the one loaded from the disc */
    void *faceWork;
} BattleMember; /* 0x58 */

typedef struct {
    s32 memberNum;
    BattleMember member[BATTLE_TEAM_MAX];
    s32 current;
    u8 unk1C4;
    u8 isCpu; /* guess */
    s32 chara;
    s32 charaLoaded; /* differs from `chara` until the new fighter is loaded */
} BattleSide; /* 0x1D0 */

typedef struct {
    u32 mode;
    s32 bgm;
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 stage; /* guess */
    s32 unk18;
    s32 stageLoaded; /* differs from `stage` until the new one is loaded */
    s32 flags;
    s32 unk24;
} BattleSetup; /* 0x28 */

typedef struct {
    u32 frame;
    s16 hour;
    s16 minute;
    s16 second;
    s16 msec;
    s16 left; /* seconds until the time is up */
} BattleTime; /* 0x10 */

typedef struct {
    s32 flags;  /* bit 0, 1: that side has won */
    s32 flags2; /* why the battle ended: 1, 4, 8 */
    s64 unk8[2]; /* one for each side */
    u8 unk18[0x18];
    f32 unk30[2]; /* decides the winner when the time is up */
    BattleTime time;
    s32 unk48[2]; /* the first, above 0: a further item for the winner */
} BattleResult; /* 0x50 */

/* Files that stay loaded over all battles. */
typedef struct {
    void *unk0; /* file 0x542 */
    void *unk4; /* file 0x3C2C */
    void *unk8; /* file 0x3C29 */
    void *unkC; /* file 0x3C2A */
    u8 unk10[0x10];
} BattleFiles; /* 0x20 */

typedef struct {
    u32 *archive;
    void *unk4;
    u8 unk8[4];
    void *unkC;
    void *unk10; /* sound files while they are sent to the sound processor */
    void *unk14;
    void *unk18;
    void *unk1C;
    u8 unk20[4];
    void *unk24;
    u8 unk28[4];
    void *unk2C;
    void *unk30;
    u8 unk34[0x3C];
    BattleFiles files;
    s64 unk90[2];
    s64 unkA0; /* one for each side */
    s64 unkA8;
    u32 *unkB0; /* parts 2 and 4 of `archive` */
    u32 *unkB4;
    BattleSetup setup;
    BattleSide side[BATTLE_SIDES];
    BattleResult result;
    u8 isReady;
    s64 flags;
    s32 flags2;
} BattleWork; /* 0x4E8 */

#define BATTLE_FLAG_1 0x1
#define BATTLE_FLAG_SPLIT 0x2 /* both players on their own half of the screen */
#define BATTLE_FLAG_100 0x100 /* guess: the fight stands still */
#define BATTLE_FLAG_RETRY 0x8000 /* start again with the same fighters */

extern BattleWork *gBattle;

BattleSide *Battle_GetSide(s32 side);

#endif
