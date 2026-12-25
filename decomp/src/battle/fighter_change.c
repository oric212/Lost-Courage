#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x86, 0x2E to 0x39 and 0xDA to 0xDF: it is thrown down, takes another shape,
 * changes places with a partner, joins with one, and uses a skill (guess). The table gFighterStates has four functions for
 * each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define HALF_PI 1.5707963f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

/* Bits of the character: 0x20 it touches the ground (guess), 0x40 not. */
#define CHARA_BITS(chara) (((s32 *)(chara))[0xE54 / 4])

#define STEP_ANY 10000.0f /* the speed changes at once */

/* A bit of Fighter.unk8DC in the states 0x32, 0xDC and 0xDD. */
#define STATE_OVER 1

/* The same bit in the states 0x34 to 0x39: the partner comes to this fighter (guess). */
#define JOIN_HERE 1

/* Pictures that the one who changes places is out of sight at least (guess). */
#define CHANGE_WAIT 30

/* What a skill does to a fighter for some time (guess), the parts of Fighter.unkAC4. */
#define SKILL_CHARGE(fighter) (*(f32 *)&(fighter)->unkAC4[0])
#define SKILL_GUARD(fighter) ((fighter)->unkAC4[1])  /* how many hits it guards */
#define SKILL_GUARD2(fighter) ((fighter)->unkAC4[2]) /* the same for another kind */
#define SKILL_NUM(fighter) ((fighter)->unkAC4[3])    /* which skill gave that */
#define SKILL_KI_STEP(fighter) ((fighter)->unkAC4[4]) /* ki in each picture */
#define SKILL_TIME5(fighter) ((fighter)->unkAC4[5])
#define SKILL_TIME6(fighter) ((fighter)->unkAC4[6])
#define SKILL_TIME7(fighter) ((fighter)->unkAC4[7]) /* of the next one */
#define SKILL_VALUE8(fighter) ((fighter)->unkAC4[8])
#define SKILL_TIME9(fighter) ((fighter)->unkAC4[9]) /* of the next one */
#define SKILL_VALUE10(fighter) ((fighter)->unkAC4[10])
#define SKILL_TIME11(fighter) ((fighter)->unkAC4[11])
#define SKILL_IS_ON(fighter, i) (((u8 *)&(fighter)->unkAC4[12])[i]) /* time 5 does not end */

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 unkAF0;
    u8 unkAF4[0xEC];
    f32 unkBE0;
    u8 unkBE4[0x14];
    u16 *unkBF8; /* a motion; [3]: where its root's keys are, in words */
} ActChara;

/* The keys of a part of a motion. */
typedef struct {
    u16 flags; /* 1: turns only */
    u16 num;
    u32 data[1];
} MotionKeys;

extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

f32 sqrtf(f32 x);
f32 cosf(f32 x);

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
void func_001F9E78(Fighter *fighter);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
f32 Side_GetHeight(s32 side);                           /* the height of the fighter */
void Fighter_AskSound(Fighter *fighter, s32 num);       /* a sound */
f32 Angle_Wrap(f32 angle);                  /* brings it between -pi and pi */
s32 func_00212878(void);             /* the fight is of mode 4 */
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void func_00216890(Fighter *fighter, f32 to, f32 step); /* its speed up or down (guess) */
void func_00216970(Fighter *fighter);
s32 Fighter_GetNextWish(Fighter *fighter); /* what it does without a wish (guess) */
s32 CharaInfo_GetFlags30(Fighter *fighter);
f32 Stage_GetInnerRadius(void);        /* radius of the stage */
void Quat_Unpack64(f32 *quat, u64 packed);
void Quat_ToEuler(f32 *angle, f32 *in);
void func_001F9D10(Fighter *fighter, s32 motion); /* mixes a second motion in (guess) */
void func_001F9F90(Fighter *fighter);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
s32 func_001FA2E0(Fighter *fighter); /* the motion has just begun (guess) */
void Fighter_SetBonus0(Fighter *fighter, s32 idx, s32 which, s32 value, s32 isAdded);
void Fighter_SetBonus2(Fighter *fighter, s32 idx, s32 which, s32 value, s32 time);
void Fighter_SetBonus4(Fighter *fighter, s32 idx, s32 which, s32 value, s32 isAdded);
void Fighter_SetBonus6(Fighter *fighter, s32 idx, s32 which, s32 value);
void Fighter_SetBonus8(Fighter *fighter, s32 idx, s32 which, s32 value);
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
void FighterView_StartFlight(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                             s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay,
                             f32 pitch, f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags); /* moves the view */
void FighterView_EndFlight(Fighter *fighter);
s32 func_00203310(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
void func_002037C8(Fighter *fighter, s32 value);          /* gives health (guess) */
void func_00203810(Fighter *fighter, s32 value);          /* gives ki (guess) */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void func_00203A10(Fighter *fighter, s32 value);
void func_00203A48(Fighter *fighter, s32 value);
void func_00203C88(Fighter *fighter, u64 mask);
void func_00206EA0(Fighter *fighter);
void func_00206FE0(Fighter *fighter, s32 motion);
s32 func_00207068(Fighter *fighter);
f32 func_002086B0(s32 side); /* guess: radius of the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
f32 func_00209730(s32 side, f32 *pos);
void func_0020D048(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void func_0020D240(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void func_00210618(Fighter *fighter, s32 id);
void func_00210868(Fighter *fighter, f32 *angle); /* of the other fighter */
f32 func_00210D10(Fighter *fighter);              /* guess: radius of the other fighter */
s32 Fighter_GetOtherSide(Fighter *fighter);       /* side of the other one */
void func_00210FD0(Fighter *fighter, f32 *pos);   /* where to stand next to the other fighter (guess) */
void func_00211418(Fighter *fighter, s32 bits);
void func_00211828(Fighter *fighter); /* keeps the place, to come back to it */
void func_00211898(Fighter *fighter, f32 *pos, f32 *angles, f32 *center); /* the same with a place that is given */
s32 func_00212320(Fighter *fighter); /* which attack it uses */
s32 func_002125D8(Fighter *fighter); /* which shape it takes (guess) */
s32 func_00212638(Fighter *fighter); /* which partner it joins with (guess) */
s32 func_00212690(Fighter *fighter, s32 idx, s32 *chara, s32 *variant); /* looks for that partner */
void func_00212890(s32 time);
void func_00212A70(Fighter *fighter, f32 time);
void Fighter_TurnTo(Fighter *fighter, f32 *pos, f32 max, f32 rate);
s32 func_0023F478(Fighter *fighter, s32 idx);
s32 func_0023F500(Fighter *fighter, s32 idx);
s32 func_0023F980(Fighter *fighter); /* an amount of ki */
s32 func_00241C50(Fighter *fighter, s32 attack); /* the kind of a skill */
s32 func_00241C70(Fighter *fighter, s32 attack); /* what it costs */
s32 Small_GetTime(Fighter *fighter, s32 attack); /* the time that it lasts */
s32 func_00241CD0(Fighter *fighter, s32 attack); /* what it adds to the fighter's four levels, */
s32 func_00241CF0(Fighter *fighter, s32 attack);
s32 func_00241D10(Fighter *fighter, s32 attack);
s32 func_00241D30(Fighter *fighter, s32 attack);
s32 func_00241D50(Fighter *fighter, s32 attack); /* to its health */
s32 func_00241DB0(Fighter *fighter, s32 attack); /* and to its ki */
s32 func_00241E90(Fighter *fighter, s32 attack); /* how long that stays: one of five ways */
s32 func_00241F80(Fighter *fighter, s32 attack); /* bits of what it does */
s32 func_00241FF0(Fighter *fighter, s32 attack);
s32 func_00242010(Fighter *fighter, s32 attack);
void PoseChara_ResetSphere(Chara *chara);
f32 Stage_GetTop(void); /* the stage's highest place */
f32 Stage_GetBottom(void); /* the lowest place of the stage */
s32 Stage_GetStart(s32 side, f32 *pos, f32 *angles, u8 arg3); /* gives the zone */
s32 Stage_GetStartAgain(f32 *pos, f32 *angles);
f32 Vec_Length(f32 *v);
f32 tanf(f32 x);

static inline u16 MotionKeys_IsTurn(MotionKeys *keys) {
    return keys->flags & 1;
}

/* State 0x86: it is thrown down (guess). Begins as the states 0x80 and 0x84 do. */
void func_00238200(Fighter *fighter) {
    u16 *motion;

    Fighter_StartMotion(fighter, 0xA6);
    Fighter_SetBit(fighter, 0, 2, 1);
    if (fighter->unkB55) {
        func_001F9E78(fighter);
    } else {
        func_001F9DF8(fighter, 0.3f);
    }
    motion = ((ActChara *)fighter->chara)->unkBF8;
    if (motion != NULL && motion[3] != 0) {
        MotionKeys *keys = (MotionKeys *)((u32 *)motion + motion[3]);
        f32 yaw = 0.0f;

        s32 num = keys->num;

        if (num > 0) {
            VuVec quat;
            VuVec angles;
            u64 packed;

            if (MotionKeys_IsTurn(keys)) {
                u32 *data = keys->data;

                packed = data[0] + ((u64)data[1] << 32);
            } else {
                u32 *data = keys->data;

                packed = data[4] + ((u64)data[5] << 32);
            }
            Quat_Unpack64(quat, packed);
            Quat_ToEuler(angles, quat);
            yaw = angles[1];
        }
        Fighter_SetAngles(fighter, Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - yaw), 0.0f);
    }
}

/* State 0x86, each picture: held, falling, on the ground. */
void func_00238310(Fighter *fighter) {
    s32 isFalling = 0;

    switch (Fighter_GetMotion(fighter)) {
        case 0xA6:
            Fighter_StepMotionTo(fighter, 0xA9, 1);
            Fighter_SetBit(fighter, 6, 2, 1);
            break;
        case 0xA9:
            Fighter_StepMotionLoop(fighter, 0);
            Fighter_SetBit(fighter, 6, 2, 1);
            Fighter_SetBit(fighter, 1, 0x1000, 1);
            if (!Fighter_IsBit(fighter, 1, 0x200) && Fighter_IsBit(fighter, 0, 4)) {
                Fighter_SetNextMotion(fighter, 0xAA);
                func_00203310(fighter, fighter->unkB80, 0x4000);
            }
            isFalling = 1;
            break;
        case 0xAA:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 8, 13, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    if (isFalling) {
        func_00216890(fighter, 13.888888f, STEP_ANY);
    } else {
        Fighter_Fall(fighter);
    }
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 3, 0xE, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
    Fighter_SetBit(fighter, 1, 0x800, 1);
}

/* State 0x86: the state that follows, or -1. */
s32 func_00238538(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0xA9:
            if (Fighter_IsBit(fighter, 0, 0x20) || (func_00212878() && Fighter_IsBit(fighter, 0, 0x40))) {
                func_001F9DF8(fighter, 0.15f);
                return 0x26;
            }
            break;
        case 0xAA:
            if (Fighter_IsBit(fighter, 2, 1)) {
                if (fighter->unkB54) {
                    Fighter_SetBit(fighter, 2, 0x1000, 1);
                }
                Fighter_SetBit(fighter, 6, 0x10, 1);
                func_0020D048(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.4f);
                func_0020D240(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 0.8f, 0.2f);
                if (func_00203C58(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000)) {
                    Fighter_SetBit(fighter, 0, 0x4000, 1);
                    Fighter_TakeKi(fighter, 100000, 1);
                    func_00203C88(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000);
                }
                return 0xA8;
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x86 ends. */
void func_002386F8(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
}

/* States 0x2E to 0x31: it takes another shape (guess), 0x31 with motions of its own. Begins. */
void func_00238718(Fighter *fighter) {
    s32 motion = 0x18E;
    s32 second = 0x18F;
    VuVec from;
    VuVec look;
    f32 yaw;
    f32 height;

    switch (Fighter_GetState(fighter)) {
        case 0x2E:
        case 0x2F:
        case 0x30:
            motion = 0x18E;
            second = 0x18F;
            break;
        case 0x31:
            motion = 0x1AE;
            second = 0x1AF;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    func_001F9D10(fighter, second);
    Fighter_SetBit(fighter, 12, 1, 0);
    Fighter_SetBit(fighter, 12, 4, 0);
    Fighter_SetBit(fighter, 12, 8, 0);
    Fighter_SetBit(fighter, 12, 0x10, 0);
    func_00211828(fighter);
    Fighter_SetAngles(fighter, Fighter_GetBody(fighter)->unk10[1], 0.0f);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_SetBit(fighter, 9, 0x20, 1);
    func_00211418(fighter, 0x10000000);
    Side_GetNodePos(fighter->side, from, 17);
    sceVu0CopyVector(look, from);
    yaw = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - PI);
    height = Side_GetHeight(fighter->side);
    FighterView_StartFlight(fighter, from, D_00344BE0, look, D_00344BE0, from, D_00344BE0, -1, -1, -1, -1, yaw, 0.0f,
                            0.3f, -0.4f, height * 0.8f, height * 0.4f, 30, 0xC5);
}

/* States 0x2E to 0x31, each picture. */
void func_00238908(Fighter *fighter) {
    if (fighter->unk8CC == 1) {
        Fighter_SetBit(fighter, 12, 1, 1);
        Fighter_AskSound(fighter, 0x54);
        Fighter_Say(fighter, 14);
        if (Fighter_GetState(fighter) != 0x31) {
            FighterFx_SetBits(fighter, 1);
        }
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x18E:
        case 0x1AE:
            if (Fighter_StepMotion(fighter, 0)) {
                func_001F9F90(fighter);
            }
            func_00216970(fighter);
            break;
        case 0x18F:
        case 0x1AF:
            Fighter_StepMotionLoop(fighter, 0);
            if (Fighter_IsBit(fighter, 12, 4)) {
                switch (Fighter_GetState(fighter)) {
                    case 0x2E:
                    case 0x2F:
                    case 0x30:
                        Fighter_SetNextMotion(fighter, 0x190);
                        break;
                    case 0x31:
                        Fighter_SetNextMotion(fighter, 0x1B0);
                        break;
                }
                func_00203A10(fighter, func_0023F478(fighter, func_002125D8(fighter)));
                Fighter_SetBit(fighter, 12, 8, 1);
            }
            func_00216970(fighter);
            break;
        case 0x190:
            if (func_001FA2E0(fighter)) {
                f32 yaw;
                f32 dist;

                FighterFx_SetBits(fighter, 2);
                Fighter_SetBit(fighter, 12, 0x10, 1);
                if (CharaInfo_GetFlags30(fighter) & 0x40000) {
                    Fighter_AskSound(fighter, 0x4C);
                } else {
                    Fighter_AskSound(fighter, 0x53);
                }
                Fighter_Say(fighter, 34);
                yaw = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 + PI);
                dist = Side_GetHeight(fighter->side) * 1.2f;
                FighterView_StartFlight(fighter, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0,
                                        17, 17, 17, 17, yaw, 0.0f, 0.0f, 0.0f, dist,
                                        -Side_GetHeight(fighter->side) * 0.4f, 8, 0xC5);
                FighterView_Shake(fighter, 5.0f, 0.4f);
                Fighter_Shake(fighter, 1.0f, 0.5f);
            } else {
                Fighter_SetBit(fighter, 12, 0x10, 0);
            }
            if (Fighter_StepMotion(fighter, 0)) {
                FighterFx_SetBits(fighter, 4);
                func_00212890(60);
            }
            Fighter_Fall(fighter);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            break;
        case 0x1B0:
            if (func_001FA2E0(fighter)) {
                Fighter_SetBit(fighter, 12, 0x10, 1);
                func_00210618(fighter, 0x3C1F);
            } else {
                Fighter_SetBit(fighter, 12, 0x10, 0);
            }
            Fighter_StepMotion(fighter, 0);
            Fighter_Fall(fighter);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_SetBit(fighter, 9, 0x10000, 1);
    Fighter_SetBit(fighter, 9, 4, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
    fighter->unk1014 = 1;
}

/* States 0x2E to 0x31: the state that follows, or -1. */
s32 func_00238DB0(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x190) || Fighter_IsMotionOver(fighter, 0x1B0)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x2E to 0x31 end. */
void func_00238E18(Fighter *fighter) {
    Fighter_SetBit(fighter, 12, 1, 0);
    Fighter_SetBit(fighter, 12, 4, 0);
    Fighter_SetBit(fighter, 12, 8, 0);
    Fighter_SetBit(fighter, 12, 0x10, 0);
}

/* State 0x32: it leaves and a partner of its team comes back in its place (guess). Begins. */
void func_00238E80(Fighter *fighter) {
    VuVec from;
    VuVec look;
    f32 yaw;

    Fighter_StartMotion(fighter, 0xFF);
    Fighter_SetBit(fighter, 12, 1, 0);
    Fighter_SetBit(fighter, 12, 4, 0);
    Fighter_SetBit(fighter, 12, 8, 0);
    Fighter_SetBit(fighter, 12, 0x10, 0);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SetAngles(fighter, Fighter_GetBody(fighter)->unk10[1], 0.0f);
    func_00211828(fighter);
    if (CharaInfo_GetFlags30(fighter) & 0x1000) {
        func_001F9D10(fighter, 0x1A4);
    } else {
        func_001F9D10(fighter, 0x3B);
    }
    Fighter_SetBit(fighter, 0, 0x800, 0);
    Fighter_GetGauge(fighter)->unk1C = 0;
    Fighter_SetBit(fighter, 16, 0x80000, 1);
    Fighter_SetBit(fighter, 9, 0x10000000, 1);
    Fighter_SetBit(fighter, 9, 0x20, 1);
    func_00211418(fighter, 0x8000000);
    Side_GetNodePos(fighter->side, from, 3);
    sceVu0CopyVector(look, from);
    yaw = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - PI);
    FighterView_StartFlight(fighter, from, D_00344BE0, look, D_00344BE0, D_00344BE0, D_00344BE0, -1, -1, 3, 3, yaw,
                            0.0f, 0.1f, 0.0f, Side_GetHeight(fighter->side) * 1.5f, 0.0f, 1, 0xC5);
}

/* State 0x32, each picture: it leaves, stays away until the other one is ready, and that one lands. */
void func_00239088(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;
    f32 speed = 0.0f;

    if (fighter->unk8CC == 1) {
        Fighter_Say(fighter, 16);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0xFF:
            if (Fighter_StepMotionTo(fighter, 0x41, 0)) {
                Fighter_SetBit(fighter, 2, 0x100, 1);
                func_001F9DF8(fighter, 0.15f);
                Fighter_SetBit(fighter, 12, 1, 1);
            }
            func_00216970(fighter);
            break;
        case 0x41:
            if (Fighter_StepMotion(fighter, 0)) {
                func_001F9F90(fighter);
                func_001F9DF8(fighter, 0.15f);
                if (!(CharaInfo_GetFlags30(fighter) & 0x1000)) {
                    if (CharaInfo_GetFlags30(fighter) & 0x10) {
                        Fighter_AskSound(fighter, 0x1D);
                    } else {
                        Fighter_AskSound(fighter, 0x1C);
                    }
                }
            }
            func_00216970(fighter);
            break;
        case 0x3B:
            Fighter_StepMotionLoop(fighter, 0);
            func_00216890(fighter, -9.259259f, STEP_ANY);
            Fighter_SetBit(fighter, 1, 0x100000, 1);
            FighterFx_SetBits(fighter, 8);
            (*time)++;
            if (*time == 15) {
                FighterFx_SetBits(fighter, 0x2000);
                Fighter_AskSound(fighter, 0x20);
            }
            if (*time > 15) {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
            }
            if (*time > CHANGE_WAIT && Fighter_IsBit(fighter, 12, 4)) {
                Fighter_SetNextMotion(fighter, 0x39);
                Fighter_SetBit(fighter, 12, 8, 1);
                FighterFx_SetBits(fighter, 0x20);
                *time = 0;
            }
            break;
        case 0x1A4:
            Fighter_StepMotionLoop(fighter, 0);
            (*time)++;
            if (*time < CHANGE_WAIT) {
                speed = 0.4629629f;
            }
            if (*time > CHANGE_WAIT && Fighter_IsBit(fighter, 12, 4)) {
                Fighter_SetNextMotion(fighter, 0x39);
                Fighter_SetBit(fighter, 12, 8, 1);
                *time = 0;
            }
            func_00216970(fighter);
            break;
        case 0x39:
            if (*time < 15) {
                (*time)++;
                if (*time == 1) {
                    f32 yaw;

                    Fighter_SetBit(fighter, 12, 0x10, 1);
                    Fighter_SetBit(fighter, 1, 0x20000, 1);
                    yaw = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - PI);
                    FighterView_StartFlight(fighter, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0,
                                            D_00344BE0, 3, 3, 0, 3, yaw, 0.0f, -0.4f, 0.0f,
                                            Side_GetHeight(fighter->side) * 1.5f, 0.0f, 15, 0xC5);
                } else {
                    Fighter_SetBit(fighter, 12, 0x10, 0);
                }
                if (*time == 15) {
                    FighterFx_SetBits(fighter, 0x4000);
                    Fighter_AskSound(fighter, 0x20);
                    Fighter_Say(fighter, 15);
                }
            } else {
                if (Fighter_StepMotionTo(fighter, Fighter_IsBit(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    func_001F9DF8(fighter, 0.15f);
                }
            }
            if (Fighter_GetMotionRate(fighter) < 0.5f) {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
            }
            Fighter_Fall(fighter);
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_GetMotionRate(fighter) > 0.2f) {
                fighter->unk8DC |= STATE_OVER;
            }
            Fighter_Fall(fighter);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_SetBit(fighter, 9, 0x10000, 1);
    Fighter_SetBit(fighter, 9, 4, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 9, 0x8000000, 1);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
    fighter->unk1014 = 1;
}

/* State 0x32: the state that follows, or -1. */
s32 func_00239698(Fighter *fighter) {
    if (fighter->unk8DC & STATE_OVER) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x32 ends. */
void func_002396E8(Fighter *fighter) {
    Fighter_SetBit(fighter, 12, 1, 0);
    Fighter_SetBit(fighter, 12, 4, 0);
    Fighter_SetBit(fighter, 12, 8, 0);
    Fighter_SetBit(fighter, 12, 0x10, 0);
}

/* State 0x33: it is beaten and a partner of its team flies in (guess). Begins; looks for the place from which that one
 * comes: up from its own, away from the other fighter and inside the stage. */
void func_00239750(Fighter *fighter) {
    VuVec pos;
    VuVec otherPos;
    VuVec start;
    VuVec dir;
    f32 top;
    f32 dist;
    f32 len;

    Fighter_StartMotion(fighter, Fighter_IsBit(fighter, 0, 0x100) ? 0xE9 : 0xE7);
    Fighter_SetBit(fighter, 12, 1, 0);
    Fighter_SetBit(fighter, 12, 4, 0);
    Fighter_SetBit(fighter, 12, 8, 0);
    Fighter_SetBit(fighter, 12, 0x10, 0);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SetBit(fighter, 16, 0x80000, 1);
    Fighter_SetBit(fighter, 9, 0x10000000, 1);
    Stage_GetStart(fighter->side, pos, dir, 0);
    Stage_GetStart(Fighter_GetOtherSide(fighter), otherPos, dir, 0);
    top = Stage_GetTop();
    dir[0] = pos[0] - otherPos[0];
    dir[2] = pos[2] - otherPos[2];
    dir[1] = -tanf(0.69813165f) * sqrtf(dir[0] * dir[0] + dir[2] * dir[2]);
    if (Vec_Length(dir) < 0.001f) {
        dir[0] = 0.0f;
        dir[1] = -sinf(0.34906583f);
        dir[2] = cosf(0.34906583f);
    } else {
        sceVu0Normalize(dir, dir);
    }
    dist = (top - pos[1]) / dir[1];
    if (dist > 300.0f) {
        dist = 300.0f;
    }
    start[0] = pos[0] + dir[0] * dist;
    start[1] = pos[1] + dir[1] * dist;
    start[2] = pos[2] + dir[2] * dist;
    dist = Stage_GetInnerRadius() - func_002086B0(fighter->side);
    len = sqrtf(start[0] * start[0] + start[2] * start[2]);
    if (dist < len) {
        dist /= len;
        start[0] *= dist;
        start[2] *= dist;
    }
    func_00211898(fighter, start, D_00344BE0, start);
    if (Fighter_GetBody(fighter)->pos[1] < Stage_GetBottom()) {
        f32 far = Side_GetHeight(fighter->side) * 1.5f;

        FighterView_StartFlight(fighter, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, 3, 3,
                                3, 3, 0.0f, HALF_PI, -0.9f, -0.4f, far, Side_GetHeight(fighter->side) * 0.5f, 60,
                                0xC5);
    } else {
        VuVec place;
        VuVec angles;

        Stage_GetStartAgain(place, angles);
        place[1] -= 5.0f;
        FighterView_StartFlight(fighter, place, D_00344BE0, place, D_00344BE0, place, D_00344BE0, -1, -1, -1, -1, 0.0f,
                                -QUARTER_PI, -0.2f, 0.0f, 100.0f, 0.0f, 60, 0xC5);
    }
}

/* State 0x33, each picture: it lies there, the partner flies in, stops and stands. */
void func_00239B48(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;

    if (fighter->unk8CC == 1) {
        Fighter_SetBit(fighter, 12, 1, 1);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0xE6:
        case 0xE7:
        case 0xE8:
        case 0xE9:
            Fighter_StepMotionLoop(fighter, 0);
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
            Fighter_SetDir(fighter, 7, 0.3f);
            Fighter_Move(fighter, 0.0f, GRAVITY);
            func_00216970(fighter);
            (*time)++;
            if (*time > CHANGE_WAIT && Fighter_IsBit(fighter, 12, 4)) {
                Fighter_SetNextMotion(fighter, 0x24);
                Fighter_SetBit(fighter, 12, 8, 1);
                *time = 0;
            }
            break;
        case 0x24: {
            VuVec pos;
            VuVec angles;

            Stage_GetStart(fighter->side, pos, angles, 0);
            Fighter_StepMotionLoop(fighter, 0);
            if (func_001FA2E0(fighter)) {
                Fighter_TurnTo(fighter, pos, TWO_PI, 1.0f);
            } else {
                Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
            }
            Fighter_SetDir(fighter, 3, 0.3f);
            Fighter_Move(fighter, 23.148146f, GRAVITY);
            func_00216970(fighter);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x800);
            if (func_001FA2E0(fighter)) {
                VuVec from;
                VuVec aim;
                f32 yaw;

                Fighter_SetBit(fighter, 12, 0x10, 1);
                if (CharaInfo_GetFlags30(fighter) & 0x10) {
                    Fighter_AskSound(fighter, 0x1D);
                } else {
                    Fighter_AskSound(fighter, 0x1C);
                }
                Fighter_SetBit(fighter, 1, 0x20000, 1);
                from[0] = pos[0];
                from[1] = pos[1] - Side_GetHeight(fighter->side) * 0.3f;
                from[2] = pos[2];
                aim[0] = from[0];
                aim[1] = from[1] - Side_GetHeight(fighter->side) * 0.5f;
                aim[2] = from[2];
                yaw = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 + PI);
                FighterView_StartFlight(fighter, from, D_00344BE0, from, D_00344BE0, aim, D_00344BE0, -1, -1, -1, 3,
                                        yaw, 0.0f, 0.0f, 0.0f, Side_GetHeight(fighter->side), 0.0f, 15, 0xC5);
            } else {
                Fighter_SetBit(fighter, 12, 0x10, 0);
            }
            if (!func_001FA2E0(fighter)) {
                s32 isOver = 0;
                s32 flags;

                if (Fighter_IsBit(fighter, 0, 4)) {
                    isOver = 1;
                }
                flags = CHARA_BITS(fighter->chara);
                if (flags & 0x20) {
                    if (!(flags & 0x40)) {
                        isOver = 1;
                    }
                }
                if (isOver) {
                    f32 yaw;

                    Fighter_SetNextMotion(fighter, 0x39);
                    Fighter_SetBit(fighter, 0, 2, 0);
                    FighterFx_SetBits(fighter, 0x4000000000);
                    Fighter_AskSound(fighter, 0x25);
                    Fighter_Say(fighter, 15);
                    Fighter_GetBody(fighter)->unkC0 = 0.0f;
                    Fighter_SetAngles(fighter, Fighter_GetBody(fighter)->unk10[1], 0.0f);
                    yaw = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 + PI);
                    FighterView_StartFlight(fighter, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0,
                                            D_00344BE0, 17, 17, 17, 17, yaw, 0.0f, 0.0f, 0.0f,
                                            Side_GetHeight(fighter->side) * 1.5f, 0.0f, 1, 0xC5);
                    FighterView_Shake(fighter, 3.0f, 0.7f);
                    Fighter_Shake(fighter, 1.0f, 0.5f);
                    *time = 0;
                }
            }
            break;
        }
        case 0x39:
            Fighter_StepMotionTo(fighter, 0, 0);
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
            Fighter_SetDir(fighter, 7, 0.3f);
            Fighter_Move(fighter, 0.0f, GRAVITY);
            Fighter_Fall(fighter);
            break;
        case 0:
            Fighter_StepMotionLoop(fighter, 0);
            (*time)++;
            if (*time > CHANGE_WAIT) {
                Fighter_SetBit(fighter, 11, 0x80, 1);
                Fighter_SetBit(fighter, 12, 1, 0);
                Fighter_SetBit(fighter, 12, 4, 0);
                Fighter_SetBit(fighter, 12, 8, 0);
                Fighter_SetBit(fighter, 12, 0x10, 0);
            }
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
            Fighter_SetDir(fighter, 7, 0.3f);
            Fighter_Move(fighter, 0.0f, GRAVITY);
            Fighter_Fall(fighter);
            break;
    }
    Fighter_SetBit(fighter, 9, 0x10000, 1);
    Fighter_SetBit(fighter, 9, 4, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
    fighter->unk1014 = 1;
    {
        FighterBody *body = Fighter_GetBody(fighter);

        body->unkD4 = Fighter_GetBody(fighter)->unkB0;
    }
}

/* State 0x33: no state follows by itself. */
s32 func_0023A248(Fighter *fighter) {
    return STATE_NONE;
}

/* State 0x33 ends. */
void func_0023A250(Fighter *fighter) {
}

/* States 0x34 to 0x39: it joins with a partner of its team, one of three (guess); in the first three states the partner
 * comes to it. Begins. */
void func_0023A258(Fighter *fighter) {
    VuVec from;
    VuVec look;
    f32 yaw;

    switch (Fighter_GetState(fighter)) {
        case 0x34:
        case 0x35:
        case 0x36:
            fighter->unk8DC |= JOIN_HERE;
            break;
        case 0x37:
        case 0x38:
        case 0x39:
            break;
    }
    Fighter_StartMotion(fighter, 0x2B);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SetAngles(fighter, Fighter_GetBody(fighter)->unk10[1], 0.0f);
    func_00211828(fighter);
    func_001F9D10(fighter, 0x3B);
    Fighter_SetBit(fighter, 9, 0x20, 1);
    fighter->unk990 = Fighter_GetCurMember(fighter)->chara;
    func_00212690(fighter, func_00212638(fighter), &fighter->unk994, NULL);
    Fighter_SetBit(fighter, 12, 0x20, 0);
    Fighter_SetBit(fighter, 12, 0x40, 0);
    Fighter_SetBit(fighter, 12, 0x80, 0);
    Fighter_SetBit(fighter, 12, 0x100, 0);
    Fighter_SetBit(fighter, 12, 0x200, 0);
    Fighter_SetBit(fighter, 12, 0x400, 0);
    Fighter_SetBit(fighter, 12, 0x800, 0);
    Side_GetNodePos(fighter->side, from, 3);
    sceVu0CopyVector(look, from);
    yaw = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - PI + 0.5f);
    FighterView_StartFlight(fighter, from, D_00344BE0, look, D_00344BE0, D_00344BE0, D_00344BE0, -1, -1, 3, 3, yaw,
                            0.0f, -0.8f, 0.0f, Side_GetHeight(fighter->side) * 2.0f, 0.0f, 1, 0xC5);
}

/* States 0x34 to 0x39, each picture: it flies up, joins with the partner, and the new fighter shows itself. */
void func_0023A490(Fighter *fighter) {
    if (fighter->unk8CC == 1) {
        Fighter_SetBit(fighter, 12, 0x20, 1);
        Fighter_AskSound(fighter, 0x31);
        FighterFx_SetBits(fighter, 0x100000000000000);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x2B:
            Fighter_StepMotionTo(fighter, 0x2C, 0);
            if (Fighter_GetMotionRate(fighter) < 0.5f) {
                func_00216970(fighter);
            } else {
                func_00216890(fighter, -9.259259f, STEP_ANY);
            }
            break;
        case 0x2C:
            if (Fighter_StepMotion(fighter, 0)) {
                func_00216890(fighter, 0.0f, STEP_ANY);
                if (Fighter_IsBit(fighter, 12, 0x40)) {
                    if (fighter->unk8DC & JOIN_HERE) {
                        Fighter_SetNextMotion(fighter, 0x1B5);
                        Fighter_SetBit(fighter, 14, 2, 1);
                    } else {
                        Fighter_SetNextMotion(fighter, 0x1B6);
                        Fighter_SetBit(fighter, 14, 4, 1);
                    }
                    Fighter_SetBit(fighter, 9, 0x4000, 1);
                    Fighter_SetBit(fighter, 9, 0x400000, 1);
                    Fighter_SetBit(fighter, 1, 0x20000, 1);
                    Fighter_SetBit(fighter, 12, 0x80, 1);
                }
            } else {
                func_00216890(fighter, -9.259259f, STEP_ANY);
            }
            Fighter_SetBit(fighter, 1, 0x100000, 1);
            break;
        case 0x1B5:
        case 0x1B6:
            if (func_001FA2E0(fighter)) {
                Fighter_SetBit(fighter, 12, 0x100, 1);
                func_00206FE0(fighter, Fighter_GetMotion(fighter));
            }
            if (Fighter_StepMotion(fighter, 0) && Fighter_IsBit(fighter, 12, 0x200)) {
                Fighter_SetNextMotion(fighter, 0x1B7);
                func_00203A10(fighter, func_0023F500(fighter, func_00212638(fighter)));
                Fighter_SetBit(fighter, 12, 0x400, 1);
            }
            func_00207068(fighter);
            func_00216970(fighter);
            break;
        case 0x1B7:
            if (func_001FA2E0(fighter)) {
                Fighter_SetBit(fighter, 12, 0x800, 1);
                func_00206EA0(fighter);
                Fighter_SetBit(fighter, 14, 8, 1);
                FighterFx_SetBits(fighter, 0x200000000000000);
                if (fighter->unk8DC & JOIN_HERE) {
                    func_00210618(fighter, 0x3C21);
                } else {
                    func_00210618(fighter, 0x3C23);
                }
            } else {
                Fighter_SetBit(fighter, 12, 0x800, 0);
            }
            if (Fighter_IsMotionAtRate(fighter, 0.3f)) {
                Fighter_Say(fighter, 34);
            }
            if (Fighter_StepMotion(fighter, 0)) {
                Fighter_SetBit(fighter, 9, 0x800000, 1);
                Fighter_SetBit(fighter, 3, 0x1000, 1);
                Fighter_SetBit(fighter, 1, 0x20000, 1);
                Fighter_SetBit(fighter, 14, 1, 1);
                FighterView_EndFlight(fighter);
                Fighter_SetBit(fighter, 14, 0x40, 1);
            }
            Fighter_Fall(fighter);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_SetBit(fighter, 9, 0x10000, 1);
    Fighter_SetBit(fighter, 9, 4, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
    FighterFx_SetBits(fighter, 0x10000);
}

/* States 0x34 to 0x39: the state that follows, or -1. */
s32 func_0023A9A0(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x1B7)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x34 to 0x39 end. */
void func_0023A9F8(Fighter *fighter) {
    Fighter_SetBit(fighter, 12, 0x20, 0);
    Fighter_SetBit(fighter, 12, 0x40, 0);
    Fighter_SetBit(fighter, 12, 0x80, 0);
    Fighter_SetBit(fighter, 12, 0x100, 0);
    Fighter_SetBit(fighter, 12, 0x200, 0);
    Fighter_SetBit(fighter, 12, 0x400, 0);
    Fighter_SetBit(fighter, 12, 0x800, 0);
}

/* Does what the skill in use gives (guess): guards, ki, health, higher levels, each for some time or at once. */
void func_0023AAA0(Fighter *fighter) {
    s32 skill = func_00212320(fighter);
    s32 which = skill != 0;
    s32 kind = func_00241C50(fighter, skill);
    s32 flags = func_00241F80(fighter, skill);
    s32 cost = func_00241C70(fighter, skill);
    s32 health = func_00241D50(fighter, skill);
    s32 ki = func_00241DB0(fighter, skill);
    s32 time = Small_GetTime(fighter, skill);
    s32 way = func_00241E90(fighter, skill);
    s32 level0 = func_00241CD0(fighter, skill);
    s32 level1 = func_00241D10(fighter, skill);
    s32 level2 = func_00241CF0(fighter, skill);
    s32 level3 = func_00241D30(fighter, skill);
    s32 value8 = func_00241FF0(fighter, skill);
    s32 value10 = func_00242010(fighter, skill);
    s32 isAdded = (flags >> 8) & 1;

    switch (kind) {
        case 10:
        case 0xBF:
            SKILL_GUARD(fighter) = 1;
            SKILL_NUM(fighter) = skill;
            break;
        case 0xC0:
            SKILL_GUARD(fighter) = 3;
            SKILL_NUM(fighter) = skill;
            break;
        case 0xC4:
            SKILL_GUARD2(fighter) = 1;
            SKILL_NUM(fighter) = skill;
            break;
        case 20: {
            FighterGauge *gauge = Fighter_GetGauge(fighter);
            s32 part = 5;

            health = -gauge->health / part;
            break;
        }
        case 0x16:
        case 0x17:
            Fighter_SetBit(fighter, 8, 1, 1);
            Fighter_SetBit(fighter, 8, 2, 1);
            ki = func_0023F980(fighter);
            if (time > 0) {
                SKILL_KI_STEP(fighter) = ki / time;
            }
            break;
    }
    if (flags & 0x200) {
        ki = func_0023F980(fighter);
        func_00203A48(fighter, 30000);
        Fighter_SetBit(fighter, 0, 0x800, 1);
        Fighter_SetBit(fighter, 13, 1, 1);
    }
    if (flags & 0x800000) {
        Fighter_SetBit(fighter, 0, 0x1000, 1);
    }
    if (flags & 0x800) {
        switch (way) {
            case 0:
                break;
            case 1:
                SKILL_TIME5(fighter) = time;
                break;
            case 2:
                SKILL_IS_ON(fighter, 0) = 1;
                break;
            case 3:
                SKILL_IS_ON(fighter, 1) = 1;
                break;
            case 4:
                break;
        }
    }
    if (flags & 0x400) {
        SKILL_TIME6(fighter) = time;
    }
    if (flags & 0x1000) {
        SKILL_TIME11(fighter) = time;
        ki = -func_0023F980(fighter);
        if (Fighter_IsBit(fighter, 0, 0x400)) {
            Fighter_SetBit(fighter, 1, 0x4000000, 1);
        }
    }
    if (health > 0) {
        func_002037C8(fighter, health);
    }
    if (health < 0) {
        func_00203310(fighter, -health, 0x1F);
    }
    if (ki > 0) {
        func_00203810(fighter, ki);
        if (ki == Fighter_GetGauge(fighter)->kiMax) {
            Fighter_SetBit(fighter, 13, 0x20, 1);
        }
    }
    if (ki < 0) {
        Fighter_TakeKi(fighter, -ki, 1);
    }
    switch (way) {
        case 0:
            Fighter_SetBonus0(fighter, 0, which, level0, isAdded);
            Fighter_SetBonus0(fighter, 1, which, level1, isAdded);
            Fighter_SetBonus0(fighter, 2, which, level2, isAdded);
            Fighter_SetBonus0(fighter, 3, which, level3, isAdded);
            break;
        case 1:
            Fighter_SetBonus2(fighter, 0, which, level0, time);
            Fighter_SetBonus2(fighter, 1, which, level1, time);
            Fighter_SetBonus2(fighter, 2, which, level2, time);
            Fighter_SetBonus2(fighter, 3, which, level3, time);
            break;
        case 2:
            Fighter_SetBonus4(fighter, 0, which, level0, isAdded);
            Fighter_SetBonus4(fighter, 1, which, level1, isAdded);
            Fighter_SetBonus4(fighter, 2, which, level2, isAdded);
            Fighter_SetBonus4(fighter, 3, which, level3, isAdded);
            break;
        case 3:
            Fighter_SetBonus6(fighter, 0, which, level0);
            Fighter_SetBonus6(fighter, 1, which, level1);
            Fighter_SetBonus6(fighter, 2, which, level2);
            Fighter_SetBonus6(fighter, 3, which, level3);
            break;
        case 4:
            Fighter_SetBonus8(fighter, 0, which, level0);
            Fighter_SetBonus8(fighter, 1, which, level1);
            Fighter_SetBonus8(fighter, 2, which, level2);
            Fighter_SetBonus8(fighter, 3, which, level3);
            break;
    }
    if (value8 > 0) {
        SKILL_VALUE8(fighter) = value8;
        SKILL_TIME7(fighter) = time;
    }
    if (value10 > 0) {
        SKILL_VALUE10(fighter) = value10;
        SKILL_TIME9(fighter) = time;
    }
    Fighter_GetGauge(fighter)->unk30[skill]++;
    func_00203A10(fighter, func_00241C70(fighter, skill));
}

/* Counts the times of the skills in each picture (guess). */
void func_0023B0C8(Fighter *fighter) {
    s32 time;
    s32 time6;
    s32 time11;

    SKILL_TIME7(fighter)--;
    if (SKILL_TIME7(fighter) < 0) {
        SKILL_TIME7(fighter) = 0;
        SKILL_VALUE8(fighter) = 0;
    }
    SKILL_TIME9(fighter)--;
    if (SKILL_TIME9(fighter) < 0) {
        SKILL_TIME9(fighter) = 0;
        SKILL_VALUE10(fighter) = 0;
    }
    time = SKILL_TIME5(fighter) - 1;
    if (time < 0) {
        time = 0;
    }
    SKILL_TIME5(fighter) = time;
    if (SKILL_IS_ON(fighter, 0)) {
        SKILL_TIME5(fighter) = 1;
    }
    if (SKILL_IS_ON(fighter, 1)) {
        SKILL_TIME5(fighter) = 1;
    }
    time6 = SKILL_TIME6(fighter) - 1;
    if (time6 < 0) {
        time6 = 0;
    }
    SKILL_TIME6(fighter) = time6;
    time11 = SKILL_TIME11(fighter) - 1;
    if (time11 < 0) {
        time11 = 0;
    }
    SKILL_TIME11(fighter) = time11;
    if (Fighter_GetGauge(fighter)->ki > 0) {
        SKILL_TIME11(fighter) = 0;
    }
    if (Fighter_IsBit(fighter, 1, 1)) {
        SKILL_TIME11(fighter) = 0;
    }
    if (Fighter_IsBit(fighter, 8, 4)) {
        SKILL_TIME11(fighter) = 0;
    }
}

/* States 0xDA and 0xDB: it uses its first or second skill (guess). Begins. */
void func_0023B1B8(Fighter *fighter) {
    s32 motion = 0x11A;

    switch (Fighter_GetState(fighter)) {
        case 0xDA:
            FighterFx_SetBits(fighter, 0x8000000000000);
            Fighter_SetBit(fighter, 15, 0x400, 1);
            break;
        case 0xDB:
            motion = 0x11B;
            FighterFx_SetBits(fighter, 0x10000000000000);
            Fighter_SetBit(fighter, 15, 0x800, 1);
            break;
    }
    Fighter_StartMotion(fighter, motion);
    if (!(func_00241F80(fighter, func_00212320(fighter)) & 0x80)) {
        func_0023AAA0(fighter);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        if (func_00241F80(fighter, func_00212320(fighter)) & 2) {
            Fighter_Turn(fighter, 1, 13, TWO_PI, 0.0f);
        }
        if (func_00241F80(fighter, func_00212320(fighter)) & 4) {
            Fighter_Turn(fighter, 1, 13, TWO_PI, 1.0f);
        }
    }
    fighter->unkA30[0][0] = 0.0f;
    fighter->unk8D0 = SKILL_CHARGE(fighter);
    func_00211418(fighter, 0x40000);
}

/* States 0xDA and 0xDB, each picture. */
void func_0023B330(Fighter *fighter) {
    f32 *start = &fighter->unk8D0;
    s32 skill = func_00212320(fighter);

    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    if (func_00241F80(fighter, skill) & 0x1000000) {
        Fighter_SetBit(fighter, 3, 1, 1);
    }
    if (func_00241F80(fighter, skill) & 0x2000000) {
        Fighter_SetBit(fighter, 3, 2, 1);
    }
    if (func_00241F80(fighter, skill) & 0x4000000) {
        Fighter_SetBit(fighter, 3, 4, 1);
    }
    if (func_00241F80(fighter, skill) & 0x8000000) {
        Fighter_SetBit(fighter, 3, 8, 1);
    }
    if (func_00241F80(fighter, skill) & 0x10000000) {
        Fighter_SetBit(fighter, 3, 0x20, 1);
    }
    switch (func_00241C50(fighter, skill)) {
        case 1:
            if (Fighter_IsMotionAtRate(fighter, 0.5f)) {
                Fighter_SetBit(fighter, 3, 0x80000, 1);
            }
            Fighter_SetBit(fighter, 9, 0x20000000, 1);
            break;
        case 0xD2:
            SKILL_CHARGE(fighter) = *start + Fighter_GetMotionRate(fighter);
            if (SKILL_CHARGE(fighter) >= 3.0f) {
                SKILL_CHARGE(fighter) = 3.0f;
            }
            break;
    }
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0xDA and 0xDB: the state that follows, or -1. Some skills work only now. */
s32 func_0023B5C0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        if (func_00241F80(fighter, func_00212320(fighter)) & 0x80) {
            func_0023AAA0(fighter);
        }
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xDA and 0xDB end. */
void func_0023B648(Fighter *fighter) {
    switch (func_00241C50(fighter, func_00212320(fighter))) {
        case 0x16:
        case 0x17:
            if (!Fighter_IsBit(fighter, 8, 1)) {
                ((ActChara *)fighter->chara)->unkAF0 &= 0xFF00FFFF;
                ((ActChara *)fighter->chara)->unkAF0 |= 0x10000;
            }
            break;
    }
}

/* States 0xDC and 0xDD: it uses a skill that takes it to the other fighter (guess). Begins. */
void func_0023B6D0(Fighter *fighter) {
    s32 motion = 0x11A;
    s32 skill;

    switch (Fighter_GetState(fighter)) {
        case 0xDC:
            FighterFx_SetBits(fighter, 0x8000000000000);
            Fighter_SetBit(fighter, 15, 0x400, 1);
            break;
        case 0xDD:
            motion = 0x11B;
            FighterFx_SetBits(fighter, 0x10000000000000);
            Fighter_SetBit(fighter, 15, 0x800, 1);
            break;
    }
    Fighter_StartMotion(fighter, motion);
    skill = func_00212320(fighter);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_GetGauge(fighter)->unk30[skill]++;
    func_00203A10(fighter, func_00241C70(fighter, skill));
    func_00211418(fighter, 0x40000);
}

/* States 0xDC and 0xDD, each picture: after the motion it vanishes and stands behind the other fighter. */
void func_0023B7E8(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;

    if (!Fighter_IsBit(fighter, 2, 1)) {
        Fighter_StepMotion(fighter, 0);
        if (Fighter_IsMotionAtRate(fighter, 0.8f)) {
            FighterFx_SetBits(fighter, 0x2000);
            Fighter_AskSound(fighter, 0x20);
            func_00212A70(fighter, 0.2f);
        }
        Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 7, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
        Fighter_Fall(fighter);
    } else {
        Fighter_SetBit(fighter, 3, 0xF, 1);
        Fighter_SetBit(fighter, 1, 0x4000000, 1);
        Fighter_GetBody(fighter)->unkC0 = 0.0f;
        BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
        switch ((*time)++) {
            case 5:
                if (Fighter_IsBit(fighter, 0, 1)) {
                    VuVec from;
                    VuVec to;
                    VuVec move;

                    func_00209730(fighter->side, from);
                    func_00210FD0(fighter, to);
                    sceVu0SubVector(move, to, from);
                    sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, move);
                    PoseChara_ResetSphere(fighter->chara);
                    Fighter_SetBit(fighter, 3, 0x800, 1);
                    Fighter_SetBit(fighter, 14, 0x20, 1);
                    Fighter_SetBit(fighter, 15, 0x20, 1);
                    Fighter_SetBit(fighter, 1, 0x20000, 1);
                }
                break;
            case 6:
                if (Fighter_IsBit(fighter, 0, 1)) {
                    VuVec angle;
                    VuVec move;
                    f32 dist = 0.0f;

                    dist += func_002086B0(fighter->side);
                    dist += func_00210D10(fighter);
                    func_00210868(fighter, angle);
                    move[0] = -sinf(angle[1]) * dist;
                    move[1] = 0.0f;
                    move[2] = -cosf(angle[1]) * dist;
                    move[3] = 0.0f;
                    sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, move);
                    Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
                    Fighter_SetDir(fighter, 3, 1.0f);
                    Fighter_SetBit(fighter, 3, 0x800, 1);
                    FighterFx_SetBits(fighter, 0x4000);
                    Fighter_SetBit(fighter, 14, 0x20, 1);
                    Fighter_SetBit(fighter, 15, 0x20, 1);
                    Fighter_SetBit(fighter, 1, 0x20000, 1);
                }
                break;
            case 7:
                if (Fighter_IsBit(fighter, 0, 1)) {
                    Fighter_SetBit(fighter, 14, 0x40, 1);
                    Fighter_SetBit(fighter, 9, 0x200, 1);
                }
                break;
            case 11:
                fighter->unk8DC |= STATE_OVER;
                break;
        }
        if (*time < 9) {
            Fighter_SetBit(fighter, 9, 0x4000, 1);
        }
    }
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
}

/* States 0xDC and 0xDD: the state that follows, or -1. */
s32 func_0023BBD8(Fighter *fighter) {
    if (fighter->unk8DC & STATE_OVER) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xDC and 0xDD end. */
void func_0023BC28(Fighter *fighter) {
}

/* States 0xDE and 0xDF: they last one picture, the skill works at once (guess). Begins. */
void func_0023BC30(Fighter *fighter) {
    func_0023AAA0(fighter);
    func_00211418(fighter, 0x40000);
}

/* States 0xDE and 0xDF, each picture. */
void func_0023BC60(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
}

/* States 0xDE and 0xDF: the state that follows. */
s32 func_0023BCF8(Fighter *fighter) {
    func_001F9DF8(fighter, 0.15f);
    return Fighter_GetNextWish(fighter);
}

/* States 0xDE and 0xDF end. */
void func_0023BD28(Fighter *fighter) {
}
