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
    s32 stock; /* of the blasts; 100000 is one of them */
    s32 stockMax;
    s32 maxPower; /* up to 30000; runs out while it is at full power */
    s32 healthToAdd; /* given to it when it enters */
    s32 kiToAdd;
    u8 isBattered; /* at half its health; chooses the voices */
    u8 isWeak; /* little health; chooses its idle motion */
    u8 unk2A;
    u8 unk2B;
    u8 isBodyChanged;
    s32 techCount[5]; /* how often each technique was used */
    u8 unk44[4];
} FighterGauge; /* 0x48 */

/* A fighter of the team. */
typedef struct {
    s32 chara; /* the number of the character and its costume (guess) */
    s32 variant;
    u8 isUsed;
    u8 unk9;
    s32 kiLevel;
    s32 attackLevel;
    s32 defenseLevel;
    s32 speedLevel;
    s32 stockLevel;
    s32 blastLevel;
    s32 ultimateLevel;
    s64 itemFlags; /* what its items do */
    s32 unk30;
    s32 comLevel; /* strength of the computer */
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
    VuVec angle;
    VuVec dir;
    VuVec moveDir;
    VuVec step;
    VuVec move;
    u8 unk60[0x34];
    f32 unk94;
    u8 unk98[8];
    VuVec push; /* pushes it, weaker each time */
    f32 pitch;
    f32 yaw;
    u8 unkB8[4];
    f32 unkBC;
    f32 speed;
    u8 unkC4[0x10]; /* an f32 first */
    f32 lean;
    f32 aimPitch;
    s32 airTime;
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
    s64 fxBits;
    u8 unk90[0x10];
    u8 unkA0[0x10];
    s32 unkB0;
    s32 unkB4;
    s32 unkB8;
    s32 soundStep;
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
    s32 step; /* up to 0x8DF: its state's own, cleared when one begins; first the step */
    s32 unk8C4; /* pictures of the step */
    s32 unk8C8; /* a motion */
    s32 stateTime; /* pictures since the state began */
    f32 unk8D0;
    f32 unk8D4;
    f32 unk8D8;
    s32 stateFlags; /* bits of its state, cleared when one begins */
    s32 motion; /* 0x8E0 */
    s32 nextMotion;
    s32 oldMotion; /* guess */
    s32 mixMotion;
    f32 blendTime;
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
    s32 fusionChara;
    s32 fusionPartner;
    s32 comboNum; /* the next of the ten hits in a row, see FighterCombo_Begin */
    s32 rowNum; /* the next hit of the rows in the states 0x59 and 0x6F */
    s32 longDashNum; /* long dashes that followed a smash */
    s32 longDashMax;
    s32 vanishNum; /* vanishing hits that followed a smash */
    s32 vanishMax;
    f32 chargeRate; /* 0 to 1: how far the last attack was charged */
    s32 powerUp; /* 0 to 100000: gained by hits, makes the row of hits faster */
    f32 comboViewYaw; /* the angle of the view of state 0x6F */
    s32 comboViewKind; /* which view it has: 0 or 1 */
    s32 cancelButton; /* the button that ended the last charge (guess) */
    s32 hitDamage; /* whole damage of a throw or a caught blast */
    s32 hitDamageLeft; /* damage that it deals bit by bit (guess): what is left */
    s32 hitDamageStep; /* each time */
    s32 hitsLeft; /* how often */
    s32 hitDamageBits;
    s32 healthSteal;
    s32 healthStealLeft; /* the same for health that goes over to this fighter, */
    s32 healthStealStep;
    s32 kiSteal;
    s32 kiStealLeft; /* and for ki (guess) */
    s32 kiStealStep;
    s32 unk9F0; /* the last picture of the motion that counted */
    u8 unk9F4[0xC];
    VuVec shotDir; /* direction of a ki shot */
    VuVec unkA10;
    s32 shotNode; /* part of the model that shoots */
    u8 unkA24[0xC];
    VuVec unkA30[2];
    VuVec unkA50; /* where it is put next, and its angles */
    VuVec unkA60;
    s32 rushSlot; /* the rush that met; its scene */
    s32 rushMotionNum;
    s32 rushEndReact;
    s32 rushLoadStep;
    s32 rushFile;
    u8 rushHasAngle;
    u8 unkA85;
    f32 rushYaw;
    f32 rushPitch;
    f32 unkA90[8];
    s32 blastSlot; /* the same for the blast that caught it */
    s32 blastEndReact;
    u8 blastHasAngle;
    u8 unkAB9;
    u8 unkABA;
    f32 blastYaw;
    f32 blastPitch;
    s32 unkAC4[13];
    FighterBonus bonus[4]; /* 0xAF8 */
    s32 react; /* kind of its reaction to a hit; 1: none */
    s32 throwReact;
    s32 unkB50; /* which of several alike motions comes next */
    u8 isHitBehind;
    u8 unkB55;
    f32 reactForce;
    f32 hitYaw;
    f32 reactSpeed;
    f32 askedYaw; /* taken before a state begins when bit 1 of word 6 is set */
    f32 askedPitch;
    f32 thrownYaw;
    f32 thrownPitch;
    s32 stunTime; /* it cannot act while this runs */
    s32 unkB78;
    s32 hitShakeTime;
    s32 unkB80;
    s32 unkB84;
    s32 unkB88;
    s32 dazzledTime; /* it cannot look for the other (guess) */
    s32 blindTime; /* of a blinding skill */
    u8 unkB94[0x40];
    u8 unkBD4;
    u8 unkBD5[0xB];
    VuVec unkBE0;
    s32 hitSide; /* whom its attack hits in this picture, or -1 */
    s32 unkBF4;
    u8 unkBF8[8];
    s32 state;
    s32 unkC04;
    s32 nextState;
    s32 subState;
    s32 oldState[256]; /* what it did before; a ring */
    s32 oldStateNum; /* where the next one goes */
    u8 unk1014; /* the state is not left (guess) */
    s32 unk1018;
    f32 searchAngle; /* half the width of its view, and the length */
    f32 searchDist;
    u8 unk1024[0x140];
    s32 evadeWindow; /* times in which a button answers an attack: from near, */
    s32 evadeEffectWindow; /* a technique, */
    s32 counterWindow; /* up and attack while being hit, */
    s32 deflectWindow; /* ki blasts, */
    s32 throwEscapeWindow; /* a throw, */
    s32 evadeRushWindow; /* a rush */
    u8 unk117C[4];
    s32 curMember; /* place in the team */
    s32 memberNum;
    s32 switchGauge; /* 100000 when the member may change */
    s32 nextMember;
    FighterMember member[BATTLE_TEAM_MAX]; /* 0x1190 */
    s32 order[BATTLE_TEAM_MAX]; /* 0x1410 */
    s32 unk1424[2];
    s32 modelIdx;
    s32 modelChara;
    u8 hasModel;
    u8 unk1435[3];
    s32 unk1438; /* up to 0x1466: what it did in this battle (guess) */
    s32 landedNum; /* attacks that hit, and that were stopped */
    s32 stoppedNum;
    s32 unk1444;
    s32 unk1448;
    s32 throwTryNum;
    s32 throwNum;
    s32 unk1454;
    s32 unk1458;
    s32 mostDamage;
    s32 mostHits;
    u8 unk1464;
    u8 isLessonDone;
    u8 unk1466[2];
    s32 lessonBits;
    s32 unk146C;
    s32 blastsTaken; /* blasts of the other: that hit it, that it guarded, that it sent back */
    s32 blastsGuarded;
    s32 blastsDeflected;
    s32 unk147C[10];
    s32 unk14A4;
    s32 unk14A8;
    FighterHitCount hitCount[2]; /* 0x14AC: attacks that hit it, attacks that it stopped */
    s32 unk14FC[6];
    s32 unk1514[6];
    Chara *baseChara; /* 0x152C */
    Chara *chara;
    s32 side;
    s32 viewIdx;
    s32 port;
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

s32 Fighter_ClearBonuses(Fighter *fighter);
s32 Fighter_GetMotion(Fighter *fighter);
s32 Motion_GetFlags(s32 motion); /* its flags */
FighterMember *Fighter_GetMember(Fighter *fighter, s32 idx);
FighterMember *Fighter_GetCurMember(Fighter *fighter); /* the one in play */
FighterMember *Fighter_FindMember(Fighter *fighter, s32 chara);
FighterGauge *Fighter_GetMemberGauge(Fighter *fighter, s32 idx);
FighterGauge *Fighter_GetGauge(Fighter *fighter); /* of the one in play */
s32 Fighter_HasItemFlag(Fighter *fighter, u64 mask);
s32 Side_IsFrozen(s32 side);
s32 Fighter_GetNum(void); /* how many there are */
Fighter *Fighter_Get(s32 side);
FighterBody *Fighter_GetBody(Fighter *fighter);
s32 Fighter_IsBit(Fighter *fighter, s32 word, s32 bit);
void Fighter_SetBit(Fighter *fighter, s32 word, s32 bit, s32 isOn);
s32 Fighter_GetState(Fighter *fighter); /* what it does */

#endif
