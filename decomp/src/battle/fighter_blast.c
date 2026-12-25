#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * The large attacks with ki of a fighter, the states 0xAC to 0xBA, 0xBE to 0xC0 and 0xCD to 0xD5 (guess). Each group
 * has a state for each of three attacks, whose motions are alike: the first begins with 0x11C, the second with 0x13E,
 * the third with 0x160, all of them after 0x182 when that one is played in front. The table at 0x3438E0 has four
 * functions for each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STEP_ANY 10000.0f  /* the speed changes at once */
#define LEAN_MAX 1.0995573f /* 63 degrees */
#define STATE_NONE -1
#define CHARGE_MAX 151 /* pictures that a motion is held at most */

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

/* Two parts of Fighter.unkA30: how far the attack is charged, 0 to 1, and pictures that are left after it (guess). */
#define CHARGE(fighter) ((fighter)->unkA30[0][0])
#define REST(fighter) (*(s32 *)&(fighter)->unkA30[0][1])

/* Sums over the motions of an attack. */
#define RUSH(fighter, idx) (*(s32 *)&(fighter)->unkA90[idx])

/* The second motion's data in the character: halfwords, the second is its length (guess). */
#define MOTION_DATA(chara) (*(u16 **)&(chara)->coord.unk54[0x208])

/* Bits of what an attack can do, func_002411E0. */
#define ATTACK_NO_FX 0x10

/* Bits of Fighter.unk8DC in the states 0xB8 to 0xC0 and 0xD0 to 0xD5: the second kind of them. */
#define KIND_SECOND 1

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 asked;
} BlastChara;

#define CHARA(fighter) ((BlastChara *)(fighter)->chara)

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
void func_001F9E78(Fighter *fighter);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 func_001FA2E0(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionFrame(Fighter *fighter); /* the picture of the motion */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
f32 Fighter_GetMotionLength(Fighter *fighter); /* its length (guess) */
void func_001FA360(Fighter *fighter, f32 speed);
void FighterView_EndFlight(Fighter *fighter);
s32 func_00203310(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void func_00203C88(Fighter *fighter, u64 mask);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
s32 FighterPad_GetButtons(Fighter *fighter, s32 action); /* the buttons of an action */
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void func_00210868(Fighter *fighter, f32 *angle); /* of the other fighter */
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void func_00210FD0(Fighter *fighter, f32 *pos); /* where to stand next to the other fighter (guess) */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
void func_00211418(Fighter *fighter, s32 bits);
void func_002118F0(Fighter *fighter, f32 *center);
s32 func_00212320(Fighter *fighter); /* which attack it uses, 2 to 4 for the three of these states (guess) */
void func_00212890(s32 time);
void func_00212A18(Fighter *fighter, f32 power, f32 time);
void func_00212A70(Fighter *fighter, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                        f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void func_002171C0(Fighter *fighter, f32 step, f32 scale);
s32 Fighter_GetState(Fighter *fighter);
void func_002177A8(Fighter *fighter, s32 motionDown, s32 motionUp, u8 isNew);
void func_002181F0(Fighter *fighter, f32 far);
s32 func_0023C710(Fighter *fighter); /* what it does without a wish (guess) */
f32 func_00240ED8(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 func_00240F18(Fighter *fighter, s32 idx); /* an angle */
s32 func_00241170(Fighter *fighter, s32 attack);
s32 func_002411E0(Fighter *fighter, s32 attack); /* bits of what the attack can do (guess) */
f32 func_00241218(Fighter *fighter, s32 attack); /* seconds that it lasts (guess) */
s32 func_00241250(Fighter *fighter, s32 attack); /* pictures of rest after it (guess) */
s32 func_002412A0(Fighter *fighter, s32 attack, u8 arg2); /* the damage of an attack */
s32 func_00241718(Fighter *fighter, s32 attack); /* its ki */
s32 func_00241778(Fighter *fighter, s32 attack);
f32 func_00241AE8(Fighter *fighter, s32 attack); /* seconds to charge it (guess) */
f32 func_00241B90(Fighter *fighter, s32 attack); /* the speed of a flight with it (guess) */
s32 func_0025FD60(Chara *chara, s64 marks, s32 arg2, s32 arg3);
f32 Vec_Length(f32 *v); /* length */
void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void func_001F9D10(Fighter *fighter, s32 motion); /* mixes a second motion in (guess) */
s32 Fighter_IsMotionAtFrame(Fighter *fighter, f32 frame);
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
void func_001FC880(Fighter *fighter, s32 idx);
void func_0020D048(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void func_0020D240(f32 *pos, f32 near, f32 far, f32 power, f32 time);
s32 func_00240FA0(Fighter *fighter, s32 attack); /* values of its attacks */
s32 func_00241050(Fighter *fighter, s32 attack);
s32 func_0025FBE8(Chara *chara, s64 mark);
void func_0026A2B0(Chara *chara, f32 *dir, f32 max);

/* The view of a blast (guess): each of the three attacks has its own. */
void func_00230BB0(Fighter *fighter, s32 attack) {
    s32 view = 0;

    if (!Fighter_IsBit(fighter, 7, 0x20000)) {
        switch (attack) {
            case 2:
                view = 0;
                break;
            case 3:
                view = 1;
                break;
            case 4:
                view = 2;
                break;
        }
        func_001FC880(fighter, view);
    }
}

/* The view of the other kind of blast (guess). */
void func_00230C48(Fighter *fighter) {
    func_001FC880(fighter, 3);
}

/* The bits of a fighter that fires a blast (guess): what cannot hit it. */
void func_00230C60(Fighter *fighter, u8 isFiring) {
    if (!Fighter_IsBit(fighter, 7, 0x20000)) {
        if (isFiring) {
            Fighter_SetBit(fighter, 3, 0xA, 1);
            Fighter_SetBit(fighter, 9, 0x20000, 1);
        } else {
            Fighter_SetBit(fighter, 3, 0xF, 1);
            Fighter_SetBit(fighter, 9, 0x10000, 1);
            Fighter_SetBit(fighter, 15, 0x100000, 1);
        }
        Fighter_SetBit(fighter, 9, 0x200000, 1);
    }
}

/* Shakes the view and the controller, when a blast begins (step 0) and while it lasts (step 1). */
void func_00230D30(Fighter *fighter, s32 attack, s32 step) {
    switch (step) {
        case 0:
            if (func_002411E0(fighter, attack) & 0x800000) {
                s32 num = func_0025FD60(fighter->chara, 0x400, 0, 2);

                if (num == 1) {
                    s32 frame = func_0025FD60(fighter->chara, 0x400, 0, 0) - 4;

                    if (frame < 0) {
                        frame = 0;
                    }
                    if (Fighter_IsMotionAtFrame(fighter, frame)) {
                        if (func_002411E0(fighter, attack) & 0x4000000) {
                            func_0020D048(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 10.0f, 0.2f);
                            func_0020D240(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
                        } else {
                            FighterView_Shake(fighter, 10.0f, 0.2f);
                            Fighter_Shake(fighter, 1.0f, 0.3f);
                        }
                    }
                } else if (num >= 2) {
                    if (func_0025FBE8(fighter->chara, 0x400)) {
                        if (func_002411E0(fighter, attack) & 0x4000000) {
                            func_0020D048(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 10.0f, 0.1f);
                            func_0020D240(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 1.0f, 0.2f);
                        } else {
                            FighterView_Shake(fighter, 10.0f, 0.1f);
                            Fighter_Shake(fighter, 1.0f, 0.2f);
                        }
                    }
                }
            }
            break;
        case 1:
            if (func_002411E0(fighter, attack) & 0x1000000) {
                if (func_002411E0(fighter, attack) & 0x4000000) {
                    func_0020D048(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.1f);
                    func_0020D240(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 1.0f, 0.1f);
                } else {
                    FighterView_Shake(fighter, 3.0f, 0.1f);
                    Fighter_Shake(fighter, 1.0f, 0.1f);
                }
            }
            break;
    }
}

/* The wind of a blast blows the parts of the model backwards (guess): of some kinds as long as the blast lasts, of
 * others only while it begins. */
void func_002310B8(Fighter *fighter, s32 attack, s32 step) {
    s32 isOn = 0;

    switch (func_00240FA0(fighter, attack)) {
        case 0:
        case 7:
            isOn = 1;
            break;
        case 1:
        case 2:
        case 3:
        case 6:
            isOn = step == 0;
            break;
        case 4:
        case 5:
            break;
    }
    if (isOn) {
        VuVec dir;

        dir[0] = -sinf(Fighter_GetBody(fighter)->unk10[1]);
        dir[1] = 0.0f;
        dir[2] = -cosf(Fighter_GetBody(fighter)->unk10[1]);
        sceVu0ScaleVector(dir, dir, 0.5f);
        func_0026A2B0(fighter->chara, dir, 4.0f);
    }
}

/* Mixes in one of the motions of a rush attack (guess) and adds up its hits and its length. */
void func_00231188(Fighter *fighter, s32 attack, s32 idx) {
    if (idx < func_00241050(fighter, attack)) {
        if (idx == 0) {
            RUSH(fighter, 0) = 0;
            RUSH(fighter, 6) = 0;
            RUSH(fighter, 7) = 0;
        }
        func_001F9D10(fighter, idx + attack * 34 + 0xEF);
        if (MOTION_DATA(fighter->chara) != NULL) {
            RUSH(fighter, 0) += func_0025FD60(fighter->chara, 0x200000000, 1, 2);
            if (func_0025FD60(fighter->chara, 0x20000, 1, 2) > 0) {
                RUSH(fighter, 6) += func_0025FD60(fighter->chara, 0x20000, 1, 0);
            } else {
                RUSH(fighter, 6) += MOTION_DATA(fighter->chara)[1] + 1.0f;
            }
            if (func_0025FD60(fighter->chara, 0x40000, 1, 2) > 0) {
                RUSH(fighter, 7) += func_0025FD60(fighter->chara, 0x40000, 1, 1);
            } else {
                RUSH(fighter, 7) += MOTION_DATA(fighter->chara)[1] + 1.0f;
            }
        }
    }
}

/* States 0xAC to 0xAE: a blast (guess), one state for each of three attacks. Begins and takes the ki. */
void func_00231300(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xAC:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xAD:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xAE:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            func_00211418(fighter, 0x100000);
            break;
    }
    attack = func_00212320(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, func_00241718(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->unk30[attack]++;
    fighter->unkA30[0][0] = 0.0f;
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xAC to 0xAE, each picture. Each of the attacks has the same motions: it begins, gathers, fires, the blast
 * lasts, it ends. */
void func_002314F8(Fighter *fighter) {
    s32 isAimed = 0;
    s32 *time = &fighter->unk8C0;
    s32 isBent = 1;
    s32 attack = func_00212320(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (func_001FA2E0(fighter)) {
                func_00230C48(fighter);
            }
            func_00230C60(fighter, 0);
            if (!Fighter_IsBit(fighter, 7, 0x20000)) {
                Fighter_SetBit(fighter, 9, 4, 1);
            }
            isBent = 0;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            if (Fighter_IsBit(fighter, 7, 0x20000)) {
                f32 len = Fighter_GetMotionLength(fighter);

                if (len > 30.0f) {
                    func_001FA360(fighter, len / 30.0f * 2.0f);
                }
            }
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (func_001FA2E0(fighter)) {
                func_00230BB0(fighter, attack);
            }
            func_00230C60(fighter, 0);
            if (!Fighter_IsBit(fighter, 7, 0x20000)) {
                Fighter_SetBit(fighter, 9, 4, 1);
            }
            isAimed = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161: {
            Fighter_StepMotionLoop(fighter, 0);
            func_00212A18(fighter, 0.8f, 0.1f);
            (*time)++;
            if (Fighter_IsBit(fighter, 7, 0x20000)) {
                s32 isOver = 0;

                if (*time >= 31) {
                    isOver = 1;
                }
                if (!FighterPad_IsHeld(fighter, 1)) {
                    isOver = 1;
                }
                if (isOver) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                    *time = 0;
                }
            } else {
                if (*time >= 151) {
                    Fighter_SetBit(fighter, 7, 1, 1);
                }
                if (Fighter_IsBit(fighter, 7, 1)) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                    *time = 0;
                }
            }
            func_00230C60(fighter, 0);
            if (!Fighter_IsBit(fighter, 7, 0x20000)) {
                Fighter_SetBit(fighter, 9, 4, 1);
            }
            isAimed = 1;
            break;
        }
        case 0x11E:
        case 0x140:
        case 0x162: {
            f32 frame;

            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (func_002411E0(fighter, func_00212320(fighter)) & 0x400) {
                    func_00203310(fighter, Fighter_GetGauge(fighter)->health - 1, 0x5B);
                    Fighter_SetBit(fighter, 6, 0x10, 1);
                }
                if (func_00203310(fighter, func_00241778(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
            }
            frame = Fighter_GetMotionFrame(fighter);
            if (frame < func_0025FD60(fighter->chara, 0x400, 0, 0)) {
                func_00230C60(fighter, 1);
            }
            if (func_001FA2E0(fighter)) {
                FighterView_EndFlight(fighter);
            }
            func_00230D30(fighter, attack, 0);
            func_002310B8(fighter, attack, 0);
            if (func_00241170(fighter, attack)) {
                isAimed = 1;
            }
            break;
        }
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            func_00230D30(fighter, attack, 1);
            func_002310B8(fighter, attack, 1);
            (*time)++;
            if (*time >= 151) {
                Fighter_SetBit(fighter, 7, 2, 1);
            }
            if (Fighter_IsBit(fighter, 7, 2)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                *time = 0;
            }
            if (func_00241170(fighter, attack)) {
                isAimed = 1;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isBent && !(func_002411E0(fighter, attack) & 0x400000)) {
        func_002177A8(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isAimed);
    }
    if (isAimed) {
        Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 2, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 6, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(func_002411E0(fighter, attack) & 0x10)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0xAC to 0xAE: the state that follows, or -1. */
s32 func_00231B58(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x4000000)) {
        func_001F9DF8(fighter, 0.15f);
        switch (func_00212320(fighter)) {
            case 2:
                return 0xCD;
            case 3:
                return 0xCE;
            case 4:
                return 0xCF;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_002411E0(fighter, func_00212320(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0xAC to 0xAE end. */
void func_00231C90(Fighter *fighter) {
    if (func_002411E0(fighter, func_00212320(fighter)) & 0x40000) {
        fighter->unkAC4[0] = 0;
    }
    *(s32 *)&fighter->unkA30[0][1] = func_00241250(fighter, func_00212320(fighter));
    fighter->unk14FC[5] = 0;
    if (!Fighter_IsBit(fighter, 4, 0x4000000)) {
        func_00203C88(fighter, 0x8000000);
        if (func_00203C58(fighter, 0x10000000)) {
            Fighter_SetBit(fighter, 0, 0x4000, 1);
        }
    }
}

/* States 0xAF to 0xB1: an attack that is charged as long as the button is held, up to a limit (guess). Begins. */
void func_00231D48(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xAF:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xB0:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xB1:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            func_00211418(fighter, 0x100000);
            break;
    }
    attack = func_00212320(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, func_00241718(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->unk30[attack]++;
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xAF to 0xB1, each picture. */
void func_00231F40(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;
    s32 *held = &fighter->unk8C4;
    s32 isCharging = 0;
    s32 canSteer = 0;
    s32 isShown = 1;
    s32 attack = func_00212320(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            if (Fighter_StepMotionTo(fighter, 0x160, 0)) {
                FighterView_EndFlight(fighter);
            }
            if (func_001FA2E0(fighter)) {
                func_00230C48(fighter);
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isShown = 0;
            canSteer = 1;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            if (Fighter_IsBit(fighter, 7, 0x20000)) {
                f32 length = Fighter_GetMotionLength(fighter);

                if (length > 30.0f) {
                    func_001FA360(fighter, length / 30.0f * 2.0f);
                }
            }
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            isCharging = 1;
            canSteer = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionLoop(fighter, 0);
            func_00212A18(fighter, 0.8f, 0.1f);
            (*held)++;
            if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            } else {
                CHARGE(fighter) += 1.0f / (func_00241AE8(fighter, attack) * 30.0f);
                if (CHARGE(fighter) > 1.0f) {
                    CHARGE(fighter) = 1.0f;
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                }
            }
            isCharging = 1;
            canSteer = 1;
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (func_00203310(fighter, func_00241778(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
            }
            if (Fighter_GetMotionFrame(fighter) < func_0025FD60(fighter->chara, 0x400, 0, 0)) {
                isCharging = 1;
            } else {
                isCharging = func_00241170(fighter, attack) != 0;
            }
            func_00230D30(fighter, attack, 0);
            func_002310B8(fighter, attack, 0);
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            func_00230D30(fighter, attack, 1);
            func_002310B8(fighter, attack, 1);
            isCharging = func_00241170(fighter, attack) != 0;
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 2, 1);
            }
            if (Fighter_IsBit(fighter, 7, 2)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                *time = 0;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isCharging) {
        if (!FighterPad_IsHeld(fighter, 8)) {
            Fighter_SetBit(fighter, 7, 0x100000, 1);
        }
        if (Fighter_IsBit(fighter, 7, 0x100000)) {
            func_002171C0(fighter, 0.10471975f, 0.23561942f);
        }
    }
    if (isShown) {
        if (!(func_002411E0(fighter, attack) & 0x400000)) {
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isCharging);
        }
    }
    if (isCharging) {
        Fighter_Turn(fighter, 3, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 2, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 6, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    if (!(func_002411E0(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    Fighter_SetBit(fighter, 15, 0x40, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (canSteer) {
        switch (FighterPad_GetButtons(fighter, 1)) {
            case 0x2000:
                Fighter_SetBit(fighter, 15, 0x8000, 1);
                break;
            case 0x4000:
                Fighter_SetBit(fighter, 15, 0x10000, 1);
                break;
            case 0x1000:
                Fighter_SetBit(fighter, 15, 0x20000, 1);
                break;
            case 0x8000:
                Fighter_SetBit(fighter, 15, 0x40000, 1);
                break;
        }
    }
}

/* States 0xAF to 0xB1: the state that follows, or -1. */
s32 func_00232638(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x4000000)) {
        func_001F9DF8(fighter, 0.15f);
        switch (func_00212320(fighter)) {
            case 2:
                return 0xCD;
            case 3:
                return 0xCE;
            case 4:
                return 0xCF;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_002411E0(fighter, func_00212320(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0xAF to 0xB1 end. */
void func_00232770(Fighter *fighter) {
    REST(fighter) = func_00241250(fighter, func_00212320(fighter));
    fighter->unk14FC[5] = 0;
    func_00203C88(fighter, 0x8000000);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xB2 to 0xB4: an attack that goes on by itself after a while (guess). Begins. */
void func_002327E8(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xB2:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xB3:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xB4:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            func_00211418(fighter, 0x100000);
            break;
    }
    attack = func_00212320(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, func_00241718(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->unk30[attack]++;
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xB2 to 0xB4, each picture. */
void func_002329E0(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;
    s32 isCharging = 0;
    s32 isShown = 1;
    s32 attack = func_00212320(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (func_001FA2E0(fighter)) {
                func_00230C48(fighter);
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isShown = 0;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (func_001FA2E0(fighter)) {
                func_00230BB0(fighter, attack);
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionLoop(fighter, 0);
            func_00212A18(fighter, 0.8f, 0.1f);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 1, 1);
            }
            if (Fighter_IsBit(fighter, 7, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (func_00203310(fighter, func_00241778(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
            }
            if (func_001FA2E0(fighter)) {
                FighterView_EndFlight(fighter);
            }
            func_00230C60(fighter, 1);
            func_00230D30(fighter, attack, 0);
            func_002310B8(fighter, attack, 0);
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            func_00230D30(fighter, attack, 1);
            func_002310B8(fighter, attack, 1);
            func_00230C60(fighter, 1);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 2, 1);
            }
            if (Fighter_IsBit(fighter, 7, 2)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            break;
        case 0x120:
        case 0x142:
        case 0x164:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            break;
        case 0x121:
        case 0x143:
        case 0x165:
            Fighter_StepMotionLoop(fighter, 0);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 8, 1);
            }
            if (Fighter_IsBit(fighter, 7, 8)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isShown) {
        if (!(func_002411E0(fighter, attack) & 0x400000)) {
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isCharging);
        }
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(func_002411E0(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0xB2 to 0xB4: the state that follows, or -1. */
s32 func_00232ED0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_002411E0(fighter, func_00212320(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0xB2 to 0xB4 end. */
void func_00232F90(Fighter *fighter) {
    REST(fighter) = func_00241250(fighter, func_00212320(fighter));
    fighter->unk14FC[5] = 0;
    func_00203C88(fighter, 0x8000000);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xB5 to 0xB7: an attack that is shot again with each press of the button, up to ten times (guess). Begins. */
void func_00233008(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xB5:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xB6:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xB7:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            func_00211418(fighter, 0x100000);
            break;
    }
    attack = func_00212320(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, func_00241718(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->unk30[attack]++;
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xB5 to 0xB7, each picture. */
void func_00233200(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;
    s32 *shots = &fighter->unk8C4;
    s32 isOver;
    s32 isCharging = 0;
    s32 canSteer = 0;
    s32 isShown = 1;
    s32 attack = func_00212320(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (func_001FA2E0(fighter)) {
                func_00230C48(fighter);
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isShown = 0;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (func_001FA2E0(fighter)) {
                func_00230BB0(fighter, attack);
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionLoop(fighter, 0);
            func_00212A18(fighter, 0.8f, 0.1f);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 1, 1);
            }
            if (Fighter_IsBit(fighter, 7, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (func_00203310(fighter, func_00241778(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
                (*shots)++;
            }
            if (func_001FA2E0(fighter)) {
                FighterView_EndFlight(fighter);
            }
            func_00230D30(fighter, attack, 0);
            func_002310B8(fighter, attack, 0);
            (*time)++;
            canSteer = 1;
            isCharging = 1;
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            isOver = 0;
            Fighter_StepMotionLoop(fighter, 0);
            func_00230D30(fighter, attack, 1);
            func_002310B8(fighter, attack, 1);
            (*time)++;
            canSteer = 1;
            isCharging = 1;
            if (*time >= (s32)(func_00241218(fighter, attack) * 30.0f) - 1) {
                isOver = 1;
            } else if (Fighter_GetGauge(fighter)->health == 1) {
                isOver = 1;
            } else if (*shots == 10) {
                isOver = 1;
            } else {
                if (FighterPad_IsPressed(fighter, 1) && *time >= 16) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) - 1);
                    func_001F9DF8(fighter, 0.15f);
                    *time = 0;
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 0) ||
                    FighterPad_IsPressed(fighter, 2)) {
                    isOver = 1;
                }
            }
            if (isOver) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                *time = 0;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isShown) {
        func_002171C0(fighter, 0.10471975f, 0.23561942f);
        if (!(func_002411E0(fighter, attack) & 0x400000)) {
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isCharging);
        }
        Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(func_002411E0(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (canSteer && Fighter_GetGauge(fighter)->health >= 2) {
        switch (FighterPad_GetButtons(fighter, 1)) {
            case 0x2000:
                Fighter_SetBit(fighter, 15, 1, 1);
                break;
            case 0x4000:
                Fighter_SetBit(fighter, 15, 2, 1);
                break;
            case 0x1000:
                Fighter_SetBit(fighter, 15, 4, 1);
                break;
            case 0x8000:
                Fighter_SetBit(fighter, 15, 8, 1);
                break;
        }
    }
}

/* States 0xB5 to 0xB7: the state that follows, or -1. The states 0xAC to 0xAE never come here. */
s32 func_002338B8(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x4000000)) {
        func_001F9DF8(fighter, 0.15f);
        switch (Fighter_GetState(fighter)) {
            case 0xAC:
                return 0xCD;
            case 0xAD:
                return 0xCE;
            case 0xAE:
                return 0xCF;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_002411E0(fighter, func_00212320(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0xB5 to 0xB7 end. */
void func_002339F0(Fighter *fighter) {
    if (func_002411E0(fighter, func_00212320(fighter)) & 0x40000) {
        fighter->unkAC4[0] = 0;
    }
    REST(fighter) = func_00241250(fighter, func_00212320(fighter));
    fighter->unk14FC[5] = 0;
    func_00203C88(fighter, 0x8000000);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xCD to 0xCF: the attack has met the other fighter and deals its damage bit by bit (guess). Begins. */
void func_00233A90(Fighter *fighter) {
    s32 motion = 0;
    s32 attack;

    switch (Fighter_GetState(fighter)) {
        case 0xCD:
            motion = 0x131;
            break;
        case 0xCE:
            motion = 0x153;
            break;
        case 0xCF:
            motion = 0x175;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    attack = func_00212320(fighter);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SetBit(fighter, 7, 0x20, 1);
    if (!(func_002411E0(fighter, attack) & 0x8000000)) {
        s32 unit;
        s32 rest;
        s32 damage = func_002412A0(fighter, attack, 0);

        if (Fighter_IsBit(fighter, 0, 0x800) && attack != 4) {
            damage += damage / 5;
        }
        fighter->unk9C4 = damage;
        fighter->unk9C8 = damage;
        fighter->unk9D0 = func_0025FD60(fighter->chara, 0x200000000, 0, 2);
        fighter->unk9CC = fighter->unk9C4 / (fighter->unk9D0 + 5);
        fighter->unk9D4 = 0x8000;
        switch (attack) {
            case 2:
                fighter->unk9D4 = 0x8200;
                break;
            case 3:
                fighter->unk9D4 = 0x8400;
                break;
            case 4:
                fighter->unk9D4 = 0x8800;
                break;
        }
        if (func_00203C58(fighter, 0x8000000)) {
            fighter->unk9D4 |= 1;
        }
        unit = 10;
        rest = fighter->unk9CC % unit;
        if (rest) {
            fighter->unk9CC = fighter->unk9CC - rest + unit;
        }
    }
    if (func_002411E0(fighter, attack) & 0x40) {
        VuVec pos;
        VuVec angle;

        func_00210868(fighter, angle);
        Fighter_SetAngles(fighter, angle[1], 0.0f);
        Fighter_SetBit(fighter, 7, 0x100, 1);
        func_00210FD0(fighter, pos);
        func_002118F0(fighter, pos);
        Fighter_SetBit(fighter, 3, 0x1000, 1);
        Fighter_SetBit(fighter, 1, 0x20000, 1);
        func_001F9E78(fighter);
    }
    CHARGE(fighter) = 0.0f;
}

/* States 0xCD to 0xCF, each picture. */
void func_00233D20(Fighter *fighter) {
    s32 attack = func_00212320(fighter);

    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 3, 0xE, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(func_002411E0(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (fighter->unkAB9) {
        Fighter_SetBit(fighter, 5, 0x20, 1);
        Fighter_SetBit(fighter, 1, 0x2000, 1);
    }
}

/* States 0xCD to 0xCF: the state that follows, or -1. */
s32 func_00233EF8(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_SetBit(fighter, 5, 0x100, 1);
        func_001F9DF8(fighter, 0.15f);
        func_00212890(90);
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0xCD to 0xCF end. */
void func_00233F70(Fighter *fighter) {
    REST(fighter) = func_00241250(fighter, func_00212320(fighter));
    fighter->unk14FC[5] = 0;
    func_00203C88(fighter, 0x8000000);
    if (func_00203C58(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xD0 to 0xD5: this fighter is the one that is met, or is grabbed; in the last three the motion is repeated
 * until something ends it (guess). Begins. */
void func_00233FE8(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0xD0:
            motion = 0x132;
            break;
        case 0xD1:
            motion = 0x154;
            break;
        case 0xD2:
            motion = 0x176;
            break;
        case 0xD3:
            motion = 0x132;
            fighter->unk8DC |= KIND_SECOND;
            break;
        case 0xD4:
            motion = 0x154;
            fighter->unk8DC |= KIND_SECOND;
            break;
        case 0xD5:
            motion = 0x176;
            fighter->unk8DC |= KIND_SECOND;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    func_001F9E78(fighter);
    if (fighter->unk8DC & KIND_SECOND) {
        Fighter_AskSound(fighter, 0x12);
    }
    if (fighter->unkABA) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
}

/* States 0xD0 to 0xD5, each picture. */
void func_002340F0(Fighter *fighter) {
    if (fighter->unk8DC & KIND_SECOND) {
        Fighter_StepMotionLoop(fighter, 0);
    } else {
        Fighter_StepMotion(fighter, 0);
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    if (fighter->unk8DC & KIND_SECOND) {
        Fighter_SetBit(fighter, 3, 0xA, 1);
    } else {
        Fighter_SetBit(fighter, 3, 0xE, 1);
    }
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    if (fighter->unkAB9) {
        Fighter_SetBit(fighter, 6, 2, 1);
        Fighter_SetBit(fighter, 1, 0x1000, 1);
    }
}

/* States 0xD0 to 0xD5: the state that follows, or -1. Fighter.unkAB4 says how it is thrown off (guess). */
s32 func_002342B8(Fighter *fighter) {
    s32 isOver = Fighter_IsBit(fighter, 2, 1) != 0;

    if (fighter->unk8DC & KIND_SECOND) {
        if (!Fighter_IsBit(fighter, 10, 0x10)) {
            isOver = 1;
        }
    }
    if (isOver) {
        s32 next = 0x20;

        Fighter_SetBit(fighter, 2, 0x100, 1);
        switch (fighter->unkAB4) {
            case 0:
                next = 0x20;
                break;
            case 1:
                next = 0x21;
                break;
            case 2:
                next = 0x97;
                break;
            case 3:
                next = 0x98;
                break;
            case 4:
                next = 0x99;
                break;
            case 5:
                next = Fighter_GetState(fighter) + 3;
                break;
            case 6:
                next = 0x9A;
                break;
            case 7:
                next = 0xA6;
                break;
            case 8:
                func_001F9DF8(fighter, 0.15f);
                return 6;
        }
        Fighter_SetBit(fighter, 1, 0x40000, 1);
        Fighter_SetBit(fighter, 1, 0x80000, 1);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        if (func_00203C58(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000)) {
            Fighter_SetBit(fighter, 0, 0x4000, 1);
            Fighter_TakeKi(fighter, 100000, 1);
            func_00203C88(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000);
        }
        if (fighter->unkAB8) {
            VuVec angle;
            f32 turn;
            f32 yaw;
            f32 pitch;

            Fighter_SetBit(fighter, 6, 1, 1);
            func_00210868(fighter, angle);
            turn = angle[1];
            yaw = fighter->unkABC;
            pitch = fighter->unkAC0;
            if (fighter->unkB54) {
                fighter->unkB64 = Angle_Wrap(turn + yaw);
                fighter->unkB68 = pitch;
            } else {
                fighter->unkB64 = Angle_Wrap(Angle_Wrap(turn + yaw) + PI);
                fighter->unkB68 = -pitch;
            }
        }
        return next;
    }
    return STATE_NONE;
}

/* States 0xD0 to 0xD5 end. */
void func_002344E8(Fighter *fighter) {
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0: an attack in which the fighter itself flies at the other one; the second three
 * follow another state (guess). Begins. */
void func_002344F0(Fighter *fighter) {
    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
        Fighter_SetDir(fighter, 3, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xB8:
        case 0xBE:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xB9:
        case 0xBF:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            func_00211418(fighter, 0x80000);
            break;
        case 0xBA:
        case 0xC0:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            func_00211418(fighter, 0x100000);
            break;
    }
    switch (Fighter_GetState(fighter)) {
        case 0xBE:
        case 0xBF:
        case 0xC0:
            fighter->unk8DC |= KIND_SECOND;
            break;
    }
    Fighter_AskSound(fighter, 0x2B);
    Fighter_SetBit(fighter, 0, 2, 1);
    if (func_002411E0(fighter, func_00212320(fighter)) & 0x20000) {
        if (!Fighter_IsBit(fighter, 8, 1)) {
            CHARA(fighter)->asked &= 0xFF00FFFF;
            CHARA(fighter)->asked |= 0x40000;
        }
    }
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0, each picture. */
void func_00234720(Fighter *fighter) {
    s32 *still = &fighter->unk8C0;
    s32 *time = &fighter->unk8C4;
    s32 isFlying = 0;
    s32 attack = func_00212320(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (func_001FA2E0(fighter)) {
                func_00230C48(fighter);
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (func_001FA2E0(fighter)) {
                func_00230BB0(fighter, attack);
            }
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            func_00230C60(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (func_001FA2E0(fighter)) {
                Fighter_Shake(fighter, 0.8f, 0.3f);
                Fighter_SetBit(fighter, 14, 0x200, 1);
                FighterView_EndFlight(fighter);
            }
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x80000000000);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            if (fighter->unk8DC & KIND_SECOND) {
                Fighter_SetBit(fighter, 3, 0x200, 1);
            }
            isFlying = 1;
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            isFlying = 1;
            Fighter_SetBit(fighter, 3, 0x200, 1);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x80000000000);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            func_00212A70(fighter, 0.1f);
            if (Vec_Length(Fighter_GetBody(fighter)->unk50) < 0.9259258f) {
                (*still)++;
                if (*still >= 16) {
                    isFlying = 0;
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                    Fighter_GetBody(fighter)->unkC0 = 0.0f;
                }
            } else {
                *still = 0;
            }
            (*time)++;
            if (*time > func_00241218(fighter, attack) * 30.0f) {
                isFlying = 0;
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                Fighter_GetBody(fighter)->unkC0 = 0.0f;
            }
            if (!Fighter_IsBit(fighter, 0, 1)) {
                isFlying = 0;
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
            }
            if (Fighter_IsBit(fighter, 4, 0x1000000)) {
                isFlying = 0;
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                Fighter_GetBody(fighter)->unkC0 = 0.0f;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isFlying) {
        f32 speed = func_00241B90(fighter, attack);

        if (fighter->unk8DC & KIND_SECOND) {
            Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
        } else {
            Fighter_TurnAround(fighter, speed, func_00240ED8(fighter, 3), func_00240ED8(fighter, 4),
                               func_00240F18(fighter, 3), func_00240F18(fighter, 4), QUARTER_PI, 0.2f, 1);
        }
        Fighter_SetDir(fighter, 3, 0.3f);
        Fighter_Move(fighter, speed, STEP_ANY);
    } else {
        Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 7, 0.3f);
        Fighter_Move(fighter, 0.0f, 1.8518518f);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    if (!(func_002411E0(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (fighter->unk8DC & KIND_SECOND) {
        Fighter_SetBit(fighter, 1, 0x40, 1);
    }
    if (Fighter_IsBit(fighter, 0, 1) && !(func_002411E0(fighter, attack) & 0x80000000)) {
        f32 part = 0.0f;
        f32 pitch;

        switch (Fighter_GetMotion(fighter)) {
            case 0x11C:
            case 0x11D:
            case 0x13E:
            case 0x13F:
            case 0x160:
            case 0x161:
            case 0x182:
                part = 0.0f;
                break;
            case 0x11E:
            case 0x140:
            case 0x162:
                part = Fighter_GetMotionRate(fighter);
                break;
            case 0x11F:
            case 0x141:
            case 0x163:
                part = 1.0f;
                break;
            case 0x122:
            case 0x144:
            case 0x166:
                part = 1.0f - Fighter_GetMotionRate(fighter);
                break;
        }
        pitch = Fighter_GetBody(fighter)->unkB0;
        if (pitch < -LEAN_MAX) {
            pitch = -LEAN_MAX;
        }
        if (pitch > LEAN_MAX) {
            pitch = LEAN_MAX;
        }
        Fighter_GetBody(fighter)->unkD4 = pitch * part;
        func_002181F0(fighter, 10.0f);
    }
    func_00231188(fighter, attack, fighter->unk8CC);
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0: the state that follows, or -1. */
s32 func_00234D78(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x2000000)) {
        Fighter_SetBit(fighter, 2, 0x800, 1);
        return 0x97;
    }
    if (Fighter_IsBit(fighter, 4, 0x800000)) {
        FighterFx_SetBits(fighter, 0x20);
        switch (Fighter_GetState(fighter)) {
            case 0xB8:
            case 0xBE:
                return 0xC1;
            case 0xB9:
            case 0xBF:
                return 0xC2;
            case 0xBA:
            case 0xC0:
                return 0xC3;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_002411E0(fighter, func_00212320(fighter)) & 0x40000000) {
            return 0x21;
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0 end. */
void func_00234E90(Fighter *fighter, s32 next) {
    REST(fighter) = func_00241250(fighter, func_00212320(fighter));
    fighter->unk14FC[5] = 0;
    switch (next) {
        case 0xC1:
        case 0xC2:
        case 0xC3:
            break;
        default:
            if (func_002411E0(fighter, func_00212320(fighter)) & 0x20000) {
                if (!Fighter_IsBit(fighter, 8, 1)) {
                    CHARA(fighter)->asked &= 0xFF00FFFF;
                    CHARA(fighter)->asked |= 0x10000;
                }
            }
            break;
    }
}
