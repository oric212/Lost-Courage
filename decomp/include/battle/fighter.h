#ifndef BATTLE_FIGHTER_H
#define BATTLE_FIGHTER_H

#include "battle/battle_work.h"
#include "battle/chara.h"
#include "sys/vu0.h"

/* The fighters in play, see src/battle/fighter.c. */

/* The strength of a fighter. */
typedef struct {
    s32 health;
    s32 healthMax;
    s32 unk8;
    s32 ki; /* guess */
    s32 kiMax;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    u8 unk28;
    u8 unk29;
    u8 unk2A;
    u8 unk2B;
    u8 unk2C;
    s32 unk30[5];
    u8 unk44[4];
} FighterGauge; /* 0x48 */

/* A fighter of the team. */
typedef struct {
    s32 chara; /* the number of the character and its costume (guess) */
    s32 variant;
    u8 unk8;
    u8 unk9;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s64 unk28;
    s32 unk30;
    s32 unk34;
    FighterGauge gauge; /* 0x38 */
} FighterMember; /* 0x80 */

/* What is added to one of its levels, twice of each kind. */
typedef struct {
    s8 unk0[2];
    s8 unk2[2]; /* until its time is over */
    s8 unk4[2];
    s8 unk6[2];
    s8 unk8[2];
    s8 unkA;
    s32 time[2]; /* 0xC */
} FighterBonus; /* 0x14 */

/* Where it is and how it moves; the last two states are kept. */
typedef struct {
    VuVec pos;
    VuVec unk10;
    VuVec unk20;
    VuVec unk30;
    VuVec unk40;
    VuVec unk50;
    u8 unk60[0x34];
    f32 unk94;
    u8 unk98[8];
    VuVec unkA0; /* pushes it, weaker each time */
    f32 unkB0;
    f32 unkB4;
    u8 unkB8[4];
    f32 unkBC;
    f32 unkC0;
    u8 unkC4[0x10]; /* an f32 first */
    f32 unkD4;
    f32 unkD8;
    s32 unkDC;
} FighterBody; /* 0xE0 */

/* Attacks, counted by the kind of their number. */
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
} FighterHitCount; /* 0x28 */

typedef struct {
    s32 unk0[17]; /* words of bits, see Fighter_IsBit */
    s32 unk44[17]; /* which of them were set or cleared in this picture */
    s64 unk88;
    u8 unk90[0x10];
    u8 unkA0[0x10];
    s32 unkB0;
    s32 unkB4;
    s32 unkB8;
    s32 unkBC;
    s32 unkC0;
} FighterInput; /* 0xC8 */

typedef struct {
    f32 unk0[6]; /* three pairs */
    u8 unk18[0xC];
    f32 unk24[6]; /* the same one picture ago (guess) */
    u8 unk3C[0x100];
    u8 unk13C[0x14];
    f32 unk150;
    u8 unk154[8];
    f32 unk15C;
    u8 unk160[8];
    f32 unk168; /* its angle seen from the camera when state 0x42 began (guess) */
    u8 unk16C[4];
    f32 unk170;
    u8 unk174[0xC];
    VuVec unk180;
    VuVec unk190;
    VuVec unk1A0;
    VuVec unk1B0;
    VuVec unk1C0;
    u8 unk1D0[0x20];
    f32 unk1F0;
    f32 unk1F4;
    u8 unk1F8;
    u8 unk1F9[0xB];
    s32 unk204;
    u8 unk208;
    u8 unk209[0xA7];
    FighterInput input; /* 0x2B0 */
    FighterInput prevInput;
    FighterInput oldInput; /* two pictures ago */
    u8 unk508[8];
    FighterBody body[3]; /* 0x510 */
    VuVec oldPos[8]; /* 0x7B0: the last one is the newest */
    VuVec oldDir[8];
    s32 oldMask; /* 0x8B0: one bit for each that is set */
    u8 unk8B4[0xC];
    s32 unk8C0; /* up to 0x8DF: its state's own, cleared when one begins; first the step */
    s32 unk8C4; /* pictures of the step */
    s32 unk8C8; /* a motion */
    s32 unk8CC; /* pictures since the motion began (guess) */
    f32 unk8D0;
    f32 unk8D4;
    f32 unk8D8;
    s32 unk8DC; /* bits of its state (guess) */
    s32 motion; /* 0x8E0 */
    s32 nextMotion;
    s32 oldMotion; /* guess */
    s32 unk8EC;
    f32 unk8F0;
    u8 unk8F4[12]; /* one bit for each part of the model */
    f32 unk900;
    u8 unk904[4];
    u8 unk908;
    u8 unk909[7];
    u8 unk910[0x40];
    VuVec startPos; /* 0x950 */
    VuVec startDir;
    VuVec unk970;
    u8 unk980[4];
    s32 delay; /* 0x984 */
    s32 nextDelay;
    s32 unk98C;
    s32 unk990;
    s32 unk994;
    s32 unk998; /* the next of the ten hits in a row (guess), see func_00218948 */
    s32 unk99C; /* the next of the five kicks in a row (guess), see func_0021A888 */
    s32 unk9A0;
    s32 unk9A4;
    s32 unk9A8;
    s32 unk9AC;
    f32 unk9B0;
    s32 unk9B4;
    f32 unk9B8; /* the angle of the view of state 0x6F */
    s32 unk9BC; /* which view it has: 0 or 1 */
    s32 unk9C0; /* the button that ended the last charge (guess) */
    s32 unk9C4;
    s32 unk9C8; /* damage that it deals bit by bit (guess): what is left */
    s32 unk9CC; /* each time */
    s32 unk9D0; /* how often */
    s32 unk9D4;
    s32 unk9D8;
    s32 unk9DC; /* the same for health that goes over to this fighter, */
    s32 unk9E0;
    s32 unk9E4;
    s32 unk9E8; /* and for ki (guess) */
    s32 unk9EC;
    s32 unk9F0; /* the last picture of the motion that counted */
    u8 unk9F4[0xC];
    VuVec unkA00;
    VuVec unkA10;
    s32 unkA20;
    u8 unkA24[0xC];
    VuVec unkA30[2];
    VuVec unkA50; /* where it is put next, and its angles */
    VuVec unkA60;
    s32 unkA70;
    s32 unkA74;
    s32 unkA78;
    s32 unkA7C;
    s32 unkA80;
    u8 unkA84;
    u8 unkA85;
    f32 unkA88;
    f32 unkA8C;
    f32 unkA90[8];
    s32 unkAB0;
    s32 unkAB4;
    u8 unkAB8;
    u8 unkAB9;
    u8 unkABA;
    f32 unkABC;
    f32 unkAC0;
    s32 unkAC4[13];
    FighterBonus bonus[4]; /* 0xAF8 */
    s32 unkB48;
    s32 unkB4C;
    s32 unkB50; /* which of several alike motions comes next */
    u8 unkB54;
    u8 unkB55;
    f32 unkB58;
    f32 unkB5C;
    f32 unkB60;
    f32 unkB64;
    f32 unkB68;
    f32 unkB6C;
    f32 unkB70;
    s32 unkB74;
    s32 unkB78;
    s32 unkB7C;
    s32 unkB80;
    s32 unkB84;
    u8 unkB88[4];
    s32 unkB8C;
    s32 unkB90;
    u8 unkB94[0x40];
    u8 unkBD4;
    u8 unkBD5[0xB];
    VuVec unkBE0;
    s32 unkBF0;
    s32 unkBF4;
    u8 unkBF8[8];
    s32 unkC00;
    s32 unkC04;
    s32 unkC08;
    s32 unkC0C;
    s32 unkC10[256]; /* what it did before; a ring */
    s32 unk1010; /* where the next one goes */
    u8 unk1014; /* the state is not left (guess) */
    s32 unk1018;
    f32 unk101C;
    f32 unk1020;
    u8 unk1024[0x140];
    s32 unk1164;
    s32 unk1168;
    s32 unk116C;
    s32 unk1170;
    s32 unk1174;
    s32 unk1178;
    u8 unk117C[4];
    s32 unk1180;
    s32 memberNum;
    s32 unk1188;
    s32 unk118C;
    FighterMember member[BATTLE_TEAM_MAX]; /* 0x1190 */
    s32 order[BATTLE_TEAM_MAX]; /* 0x1410 */
    s32 unk1424[2];
    s32 unk142C;
    s32 unk1430;
    u8 unk1434;
    u8 unk1435[3];
    s32 unk1438; /* up to 0x1466: what it did in this battle (guess) */
    s32 unk143C;
    s32 unk1440;
    s32 unk1444;
    s32 unk1448;
    s32 unk144C;
    s32 unk1450;
    s32 unk1454;
    s32 unk1458;
    s32 unk145C;
    s32 unk1460;
    u8 unk1464;
    u8 unk1465;
    u8 unk1466[2];
    s32 unk1468;
    s32 unk146C;
    s32 unk1470;
    s32 unk1474;
    s32 unk1478;
    s32 unk147C[10];
    s32 unk14A4;
    s32 unk14A8;
    FighterHitCount hitCount[2]; /* 0x14AC: its attacks (guess), those that hit it */
    s32 unk14FC[6];
    s32 unk1514[6];
    Chara *baseChara; /* 0x152C */
    Chara *chara;
    s32 side;
    s32 unk1538;
    s32 unk153C;
    u32 *unk1540[3];
    u8 unk154C[4];
} Fighter; /* 0x1550 */

typedef struct {
    Fighter *fighter;
    s32 num;
    s32 flags;
    f32 unkC;
    f32 unk10; /* the last random number, 0 to 1 */
    u32 *unk14; /* parts of the battle's archive */
    s32 unk18;
    u32 *unk1C;
    s32 frame; /* 0x20 */
    s32 wait;
    u8 unk28[8];
    u8 unk30[0x40];
} FighterSys; /* 0x70 */

extern FighterSys *gFighterSys;

s32 func_001F91F8(Fighter *fighter);
s32 Fighter_GetMotion(Fighter *fighter);
s32 Motion_GetFlags(s32 motion); /* its flags */
FighterMember *Fighter_GetMember(Fighter *fighter, s32 idx);
FighterMember *Fighter_GetCurMember(Fighter *fighter); /* the one in play */
FighterMember *func_00202DD8(Fighter *fighter, s32 chara);
FighterGauge *Fighter_GetMemberGauge(Fighter *fighter, s32 idx);
FighterGauge *Fighter_GetGauge(Fighter *fighter); /* of the one in play */
s32 func_00203C58(Fighter *fighter, u64 mask);
s32 func_0020A658(s32 side);
s32 Fighter_GetNum(void); /* how many there are */
Fighter *Fighter_Get(s32 side);
FighterBody *Fighter_GetBody(Fighter *fighter);
s32 Fighter_IsBit(Fighter *fighter, s32 word, s32 bit);
void Fighter_SetBit(Fighter *fighter, s32 word, s32 bit, s32 isOn);
s32 Fighter_GetState(Fighter *fighter); /* what it does */

#endif
