#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x2D (it gathers ki), 0x3A to 0x41 (guard, guess), 0x42 (it looks for the other
 * fighter), 0x03 to 0x05 and 0x43 to 0x48. The table gFighterStates has four functions for each state: begin, each
 * picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define HALF_PI 1.5707963f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define KI_MAX 100000

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

/* Bits of Fighter.unk8DC in the states 0x3A to 0x40. */
#define GUARD_IDLE 1
#define GUARD_STRONG 2 /* guess: it costs ki */

/* The same in the state 0x43. */
#define PARRY_OTHER 1 /* the other of its two motions comes next */
#define PARRY_AGAIN 2

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
s32 func_001FA2E0(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
void func_00203810(Fighter *fighter, s32 value); /* gives ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void func_00203968(Fighter *fighter, s32 value);
s32 func_002039E0(Fighter *fighter, s32 value);
void func_00203A10(Fighter *fighter, s32 value);
void func_00203A48(Fighter *fighter, s32 value);
s32 func_00203B88(Fighter *fighter);
s32 func_00203BB8(Fighter *fighter);
s32 func_00203C08(Fighter *fighter); /* no ki left */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
f32 func_00210BB0(Fighter *fighter);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
void func_00211418(Fighter *fighter, s32 bits);
void func_00212A18(Fighter *fighter, f32 power, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
s32 Fighter_GetOldState(Fighter *fighter); /* the state before this one */
s32 Fighter_GetNextState(Fighter *fighter); /* the state that is asked for, or -1 */
s32 func_002179A8(Fighter *fighter, f32 angle); /* widens the field in which it sees the other one */
s32 func_00217A78(Fighter *fighter); /* the other one is in that field */
s32 func_00217BD0(Fighter *fighter); /* whether it stands on something */
void func_002181F0(Fighter *fighter, f32 far);
s32 func_00218580(Fighter *fighter, f32 time, f32 bigTime); /* what comes at it within a time */
s32 Fighter_GetWish(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter); /* what it does without a wish (guess) */
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);
s32 func_0023F7F0(Fighter *fighter);
s32 CharaInfo_GetKiGain(Fighter *fighter); /* ki in each picture (guess) */
s32 CharaInfo_GetKiGainFast(Fighter *fighter); /* the same while bit 0x100 is set */
s32 CharaInfo_GetGuardKi(Fighter *fighter); /* ki in each picture of the strong guard (guess) */
s32 func_0023FBD8(Fighter *fighter);
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
f32 Move_GetTurn(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 Move_GetAngle(Fighter *fighter, s32 idx); /* an angle */
void CharaSway_Push(Chara *chara, f32 *dir, f32 max);
f32 Vec_Length(f32 *v); /* length */

/* State 0x2D: it gathers ki. Begins. */
void func_00223A90(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x40);
}

/* State 0x2D, each picture. Three motions: it begins, gathers, and the gauge is full. */
void func_00223AA8(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x40:
            if (Fighter_StepMotionTo(fighter, 0x41, 1)) {
                if (func_0023F430(fighter) & 0x100) {
                    Fighter_AskSound(fighter, 0x3E);
                } else {
                    Fighter_AskSound(fighter, 0x15);
                }
                Fighter_Say(fighter, 0xD);
                func_00211418(fighter, 0x100);
            }
            break;
        case 0x41: {
            s32 ki;

            Fighter_StepMotionLoop(fighter, 0);
            if (func_0023F430(fighter) & 0x100) {
                Fighter_AskSound(fighter, 0x3F);
            } else {
                Fighter_AskSound(fighter, 0x16);
            }
            FighterFx_SetBits(fighter, 0x40);
            if (Fighter_IsBit(fighter, 0, 0x100)) {
                ki = CharaInfo_GetKiGainFast(fighter);
            } else {
                ki = CharaInfo_GetKiGain(fighter);
            }
            if (Fighter_IsBit(fighter, 0, 0x1000)) {
                ki /= 2;
            }
            func_00203810(fighter, ki);
            func_00212A18(fighter, 0.8f, 0.1f);
            if (func_0023F430(fighter) != 0x80) {
                VuVec way;

                way[0] = -sinf(Fighter_GetBody(fighter)->unk10[1]);
                way[1] = -1.0f;
                way[2] = -cosf(Fighter_GetBody(fighter)->unk10[1]);
                sceVu0ScaleVector(way, way, 0.1f);
                CharaSway_Push(fighter->chara, way, 3.0f);
            }
            if (Fighter_IsBit(fighter, 0, 4)) {
                FighterFx_SetBits(fighter, 0x8000000000);
            }
            if (func_00203B88(fighter)) {
                if (func_002039E0(fighter, KI_MAX)) {
                    func_00203A48(fighter, func_0023FBD8(fighter));
                    Fighter_SetBit(fighter, 13, 1, 1);
                }
                Fighter_SetBit(fighter, 0, 0x1000, 0);
            }
            if (func_00203BB8(fighter)) {
                Fighter_SetNextMotion(fighter, 0x42);
                FighterFx_SetBits(fighter, 0x100);
                func_00203A10(fighter, KI_MAX);
                if (func_0023F430(fighter) & 0x100) {
                    Fighter_AskSound(fighter, 0x40);
                } else {
                    Fighter_AskSound(fighter, 0x17);
                }
                Fighter_Say(fighter, 0x13);
                Fighter_SetBit(fighter, 0, 0x800, 1);
                FighterView_Shake(fighter, 4.0f, 0.3f);
                Fighter_Shake(fighter, 0.8f, 0.4f);
                Fighter_SetBit(fighter, 16, 0x40000, 1);
                func_00211418(fighter, 0x200);
            }
            break;
        }
        case 0x42:
            Fighter_StepMotion(fighter, 0);
            if (!(CharaInfo_GetFlags30(fighter) & 0x10) && Fighter_IsMotionAtRate(fighter, 0.25f)) {
                Fighter_SetBit(fighter, 3, 0x10000, 1);
            }
            Fighter_SetBit(fighter, 13, 1, 1);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 1, 0x400, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
}

/* State 0x2D: the state that follows, or -1. */
s32 func_00223F00(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) != 0x42 && !Fighter_IsBit(fighter, 0, 0x800)) {
        s32 next = Fighter_GetWish(fighter, 0x63407C2);

        if (next != STATE_NONE) {
            func_001F9DF8(fighter, 0.15f);
            return next;
        }
        if (!FighterPad_IsHeld(fighter, 7)) {
            func_001F9DF8(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    if (Fighter_IsMotionOver(fighter, 0x42)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x2D ends. */
void func_00224000(Fighter *fighter) {
}

/* The motion of the guard: four buttons choose where it is held (guess). */
static inline s32 GetGuardMotion(Fighter *fighter) {
    if (FighterPad_IsHeld(fighter, 12)) {
        return 0x102;
    }
    if (FighterPad_IsHeld(fighter, 13)) {
        return 0x104;
    }
    if (FighterPad_IsHeld(fighter, 14)) {
        return 0x106;
    }
    if (FighterPad_IsHeld(fighter, 15)) {
        return 0x108;
    }
    return 0x100;
}

/* States 0x3A to 0x40: guard (guess). Begins; all but the first come from a hit that it stops. */
void func_00224008(Fighter *fighter) {
    s32 motion = 0x100;

    switch (Fighter_GetState(fighter)) {
        case 0x3A:
            motion = GetGuardMotion(fighter);
            break;
        case 0x3B:
            motion = 0xFD;
            break;
        case 0x3E:
            motion = 0x107;
            break;
        case 0x3F:
            motion = 0x109;
            break;
        case 0x3C:
            motion = 0x103;
            break;
        case 0x3D:
            motion = 0x105;
            break;
        case 0x40:
            motion = 0x101;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    if (Fighter_IsBit(fighter, 0, 1) && Fighter_GetOldState(fighter) != 0x41) {
        Fighter_Turn(fighter, 1, 12, PI, 0.0f);
    }
}

/* States 0x3A to 0x40, each picture. Each place has two motions: it holds the guard, and it is hit there. */
void func_00224130(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;
    s32 next;

    fighter->unk8DC &= ~GUARD_IDLE;
    switch (Fighter_GetMotion(fighter)) {
        case 0x100:
        case 0x102:
        case 0x104:
        case 0x106:
        case 0x108:
            Fighter_StepMotionLoop(fighter, 0);
            fighter->unk8DC |= GUARD_IDLE;
            fighter->unk8DC &= ~GUARD_STRONG;
            (*time)++;
            switch (Fighter_GetMotion(fighter)) {
                case 0x100:
                    if (!FighterPad_IsHeld(fighter, 8)) {
                        *time = 0;
                    }
                    break;
                case 0x102:
                    if (FighterPad_IsHeld(fighter, 12)) {
                        *time = 0;
                    }
                    break;
                case 0x104:
                    if (FighterPad_IsHeld(fighter, 13)) {
                        *time = 0;
                    }
                    break;
                case 0x106:
                    if (FighterPad_IsHeld(fighter, 14)) {
                        *time = 0;
                    }
                    break;
                case 0x108:
                    if (FighterPad_IsHeld(fighter, 15)) {
                        *time = 0;
                    }
                    break;
            }
            if (*time >= 3) {
                Fighter_SetNextMotion(fighter, GetGuardMotion(fighter));
                func_001F9DF8(fighter, 0.15f);
                *time = 0;
            } else if (fighter->unk8CC > 0 && FighterPad_IsPressed(fighter, 1)) {
                func_001F9DF8(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x191);
                Fighter_Say(fighter, 0xC);
            }
            break;
        case 0x101:
        case 0x103:
        case 0x105:
        case 0x107:
        case 0x109:
            if (Fighter_IsBit(fighter, 4, 0x200)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter));
            } else if (Fighter_IsBit(fighter, 4, 0x200)) { /* never: 0x400 was meant (guess) */
                Fighter_SetNextMotion(fighter, 0x10B);
            } else if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) - 1, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            Fighter_SetBit(fighter, 6, 4, 1);
            break;
        case 0x10B:
            if (Fighter_StepMotionTo(fighter, 0x100, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            Fighter_SetBit(fighter, 6, 4, 1);
            break;
        case 0xFD:
            Fighter_StepMotion(fighter, 0);
            break;
        case 0x191:
            Fighter_StepMotionTo(fighter, 0x192, 1);
            fighter->unk8DC &= ~GUARD_STRONG;
            Fighter_TakeKi(fighter, CharaInfo_GetGuardKi(fighter), 0);
            Fighter_SetBit(fighter, 13, 8, 1);
            break;
        case 0x192:
            Fighter_StepMotionLoop(fighter, 0);
            fighter->unk8DC |= GUARD_STRONG;
            Fighter_TakeKi(fighter, CharaInfo_GetGuardKi(fighter), 0);
            Fighter_SetBit(fighter, 13, 8, 1);
            func_00212A18(fighter, 0.7f, 0.1f);
            if (!FighterPad_IsHeld(fighter, 1)) {
                func_001F9DF8(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x100);
            }
            if (func_00203C08(fighter)) {
                func_001F9DF8(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x100);
            }
            break;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x100:
        case 0x102:
        case 0x104:
        case 0x106:
        case 0x108:
            next = Fighter_GetMotion(fighter) + 1;
            break;
        default:
            next = Fighter_GetMotion(fighter);
            break;
    }
    if (Fighter_IsBit(fighter, 4, 0x200)) {
        Fighter_SetNextMotion(fighter, next);
        Fighter_SetBit(fighter, 6, 4, 1);
        *time = 0;
    } else if (Fighter_IsBit(fighter, 4, 0x400)) {
        Fighter_SetNextMotion(fighter, 0x10B);
        Fighter_SetBit(fighter, 6, 4, 1);
        Fighter_Say(fighter, 0x1B);
        *time = 0;
    } else if (Fighter_IsBit(fighter, 4, 0x100000)) {
        Fighter_SetNextMotion(fighter, next);
        *time = 0;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x40, 1);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 3, 0x2000, 1);
    Fighter_SetBit(fighter, 1, 0x400, 1);
    if (Fighter_IsBit(fighter, 0, 4) && Vec_Length(Fighter_GetBody(fighter)->unk50) > 1.8518516f) {
        FighterFx_SetBits(fighter, 0x800000000);
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (fighter->unk8DC & GUARD_STRONG) {
        Fighter_SetBit(fighter, 3, 0x200000, 1);
    }
}

/* States 0x3A to 0x40: the state that follows, or -1. */
s32 func_002247D8(Fighter *fighter) {
    s32 next;

    if (Fighter_IsBit(fighter, 4, 0x2000)) {
        return 0x9D;
    }
    next = Fighter_GetWish(fighter, 0x6000000);
    if (next != STATE_NONE) {
        func_001F9DF8(fighter, 0.15f);
        return next;
    }
    if ((fighter->unk8DC & GUARD_IDLE) && !Fighter_IsBit(fighter, 4, 0x100600) &&
        !Fighter_IsBit(fighter, 2, 0x10) && !FighterPad_IsHeld(fighter, 2)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsMotionOver(fighter, 0xFD)) {
        func_001F9DF8(fighter, 0.1f);
        return 0x49;
    }
    return STATE_NONE;
}

/* States 0x3A to 0x40 end. */
void func_002248D8(Fighter *fighter) {
}

/* State 0x41 begins. */
void func_002248E0(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xFF);
    if (Fighter_IsBit(fighter, 0, 1) && Fighter_IsBit(fighter, 1, 1)) {
        Fighter_Say(fighter, 0x1E);
    }
}

/* State 0x41, each picture. */
void func_00224950(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0xFF) {
        Fighter_StepMotion(fighter, 0);
    }
    Fighter_Turn(fighter, 2, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x41: the state that follows, or -1. */
s32 func_00224A28(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x41 ends. */
void func_00224AA8(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
}

/* State 0x42: it looks for the other fighter. Begins; some characters have a motion in front of it. */
void func_00224AC8(Fighter *fighter) {
    if (func_0023F7F0(fighter)) {
        Fighter_StartMotion(fighter, 0x198);
    } else {
        Fighter_StartMotion(fighter, 0x197);
    }
    fighter->unk168 = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - fighter->unk150);
}

/* State 0x42, each picture: its field of view widens until the other fighter is in it. */
void func_00224B30(Fighter *fighter) {
    s32 isLooking = 0;

    switch (Fighter_GetMotion(fighter)) {
        case 0x198:
            if (Fighter_StepMotionTo(fighter, 0x197, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            if (Fighter_GetMotionRate(fighter) > 0.4f) {
                isLooking = 1;
            }
            break;
        case 0x197:
            Fighter_StepMotionLoop(fighter, 0);
            isLooking = 1;
            break;
    }
    if (isLooking && func_002179A8(fighter, HALF_PI)) {
        Fighter_Say(fighter, 0x26);
    }
    if (func_00217A78(fighter)) {
        Fighter_SetBit(fighter, 0, 1, 1);
        Fighter_Turn(fighter, 1, 12, PI, 0.0f);
        Fighter_Say(fighter, 0x27);
        Fighter_AskSound(fighter, 0x2C);
        func_00211418(fighter, 4);
        if (!Fighter_IsBit(fighter, 0, 0x400)) {
            FighterFx_SetBits(fighter, 0x20000);
        }
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 1, 0x400, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x42: the state that follows, or -1. */
s32 func_00224D20(Fighter *fighter) {
    if (!FighterPad_IsHeld(fighter, 6)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x42 ends: the field of view is as before. */
void func_00224DB0(Fighter *fighter) {
    fighter->unk101C = 0.5f;
    fighter->unk1020 = 500.0f;
}

/* State 0x03 begins. */
void func_00224DD0(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x199);
}

/* State 0x03, each picture. */
void func_00224DE8(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x199:
            Fighter_StepMotionTo(fighter, 0x19A, 0);
            break;
        case 0x19A:
            Fighter_StepMotionLoop(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
}

/* State 0x03: the state that follows, or -1. */
s32 func_00224EA0(Fighter *fighter) {
    return Fighter_IsBit(fighter, 11, 2) ? 6 : STATE_NONE;
}

/* State 0x03 ends. */
void func_00224ED0(Fighter *fighter) {
}

/* State 0x04 begins. */
void func_00224ED8(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x19B);
    Fighter_SetBit(fighter, 9, 0x1000000, 1);
    Fighter_SetBit(fighter, 1, 0x20000, 1);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    fighter->unkB74 = 0;
}

/* State 0x04, each picture. */
void func_00224F48(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x19B:
            Fighter_StepMotionTo(fighter, 0x19C, 0);
            break;
        case 0x19C:
            Fighter_StepMotionLoop(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 9, 0x10000, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 9, 4, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
}

/* State 0x04: the state that follows, or -1. */
s32 func_00225098(Fighter *fighter) {
    return Fighter_IsBit(fighter, 11, 8) ? 6 : STATE_NONE;
}

/* State 0x04 ends. */
void func_002250C8(Fighter *fighter) {
}

/* State 0x05 begins. */
void func_002250D0(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x19D);
    Fighter_SetBit(fighter, 9, 0x1000000, 1);
    Fighter_SetBit(fighter, 1, 0x20000, 1);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* State 0x05, each picture. */
void func_00225138(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0x19D) {
        Fighter_StepMotion(fighter, 0);
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 9, 0x10000, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 9, 4, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
}

/* State 0x05: the state that follows, or -1. */
s32 func_00225258(Fighter *fighter) {
    return Fighter_IsBit(fighter, 11, 0x20) ? 6 : STATE_NONE;
}

/* State 0x05 ends. */
void func_00225288(Fighter *fighter) {
}

/* State 0x43: it knocks blasts away (guess), again and again. Begins. */
void func_00225290(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10F);
}

/* State 0x43, each picture. Two motions take turns while the button is pressed in time. */
void func_002252A8(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x10F:
        case 0x110:
            if (func_001FA2E0(fighter)) {
                Fighter_Say(fighter, 5);
            }
            if (fighter->unk8DC & PARRY_AGAIN) {
                if (Fighter_StepMotionTo(fighter, fighter->unk8DC & PARRY_OTHER ? 0x10F : 0x110, 0)) {
                    fighter->unk8DC ^= PARRY_OTHER;
                    fighter->unk8DC &= ~PARRY_AGAIN;
                }
            } else {
                if (Fighter_StepMotionTo(fighter, Fighter_IsBit(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    func_001F9DF8(fighter, 0.3f);
                }
            }
            if (FighterPad_IsPressed(fighter, 2)) {
                s32 kind = func_00218580(fighter, 10.0f, 0.0f);

                if (kind == 1 || kind == 2) {
                    fighter->unk8DC |= PARRY_AGAIN;
                }
            }
            Fighter_SetBit(fighter, 3, 0x40, 1);
            Fighter_SetBit(fighter, 3, 0x80, 1);
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 1);
            if (FighterPad_IsPressed(fighter, 2)) {
                s32 kind = func_00218580(fighter, 10.0f, 0.0f);

                if (kind == 1 || kind == 2) {
                    Fighter_SetNextMotion(fighter, fighter->unk8DC & PARRY_OTHER ? 0x10F : 0x110);
                    fighter->unk8DC ^= PARRY_OTHER;
                }
            }
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x43: the state that follows, or -1. */
s32 func_00225508(Fighter *fighter) {
    s32 next = Fighter_GetWish(fighter, 0x71E);

    if (next != STATE_NONE) {
        func_001F9DF8(fighter, 0.15f);
        return next;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0:
        case 0x32:
            if (!Fighter_IsBit(fighter, 2, 0x200)) {
                func_001F9DF8(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x43 ends. */
void func_002255B8(Fighter *fighter) {
}

/* State 0x44 begins. */
void func_002255C0(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x113);
    Fighter_Say(fighter, 5);
}

/* State 0x44, each picture. */
void func_002255F0(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 3, 0x100, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x44: the state that follows, or -1. */
s32 func_002256B8(Fighter *fighter) {
    s32 next = Fighter_GetWish(fighter, 0x71E);

    if (next != STATE_NONE) {
        func_001F9DF8(fighter, 0.15f);
        return next;
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x44 ends. */
void func_00225750(Fighter *fighter) {
}

/* State 0x45: a flight to the other fighter. Begins. */
void func_00225758(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x111);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_Say(fighter, 5);
}

/* State 0x45, each picture. Two motions: it flies, and it comes to a stop. */
void func_002257A0(Fighter *fighter) {
    s32 isFlying = 0;
    f32 speed;
    f32 flight;

    if (Fighter_IsBit(fighter, 0, 0x100)) {
        speed = Move_GetSpeed(fighter, 5);
        flight = speed;
    } else {
        speed = Move_GetSpeed(fighter, 4);
        flight = speed;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x111:
            isFlying = 1;
            Fighter_StepMotionTo(fighter, 0x19, 0);
            Fighter_SetBit(fighter, 3, 0x40, 1);
            Fighter_SetBit(fighter, 3, 0x80, 1);
            break;
        case 0x19:
            Fighter_StepMotion(fighter, 0);
            if (func_00217BD0(fighter)) {
                Fighter_GetBody(fighter)->unkC0 = 0.0f;
            }
            speed = 0.0f;
            break;
    }
    if (isFlying) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            f32 yawStep = Move_GetTurn(fighter, 0);
            f32 yawMax = Move_GetAngle(fighter, 0);

            Fighter_TurnAround(fighter, flight, yawStep, 0.0f, yawMax, 0.0f, QUARTER_PI, 0.3f, 1);
        } else {
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        }
    } else {
        Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 1) && Fighter_IsBit(fighter, 0, 2)) {
        f32 rate = 0.0f;
        f32 rise;

        switch (Fighter_GetMotion(fighter)) {
            case 0x111:
                rate = 1.0f;
                break;
            case 0x19:
                rate = 1.0f - Fighter_GetMotionRate(fighter);
                break;
        }
        rise = func_00210BB0(fighter);
        if (rise > 0.0f) {
            rise *= 0.5f;
        }
        Fighter_GetBody(fighter)->unkD4 = rise * rate;
        func_002181F0(fighter, 10.0f);
    }
}

/* State 0x45: the state that follows, or -1. */
s32 func_00225A50(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x45 ends. */
void func_00225AB0(Fighter *fighter) {
}

/* State 0x46 begins. */
void func_00225AB8(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x112);
    Fighter_SetBit(fighter, 0, 2, 0);
    Fighter_Say(fighter, 5);
}

/* State 0x46, each picture. */
void func_00225B00(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 3, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x80, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x46: the state that follows, or -1. */
s32 func_00225BE0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 0, 4)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return 0xA;
    }
    return STATE_NONE;
}

/* State 0x46 ends. */
void func_00225C70(Fighter *fighter) {
}

/* State 0x47 begins. */
void func_00225C78(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10F);
    Fighter_AskSound(fighter, 0x1F);
}

/* State 0x47, each picture. */
void func_00225CA8(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x10F:
            Fighter_StepMotionTo(fighter, 0x110, 0);
            break;
        case 0x110:
            Fighter_StepMotionLoop(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 3, 0x10, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x47: the state that follows, or -1. */
s32 func_00225DB0(Fighter *fighter) {
    if (!FighterPad_IsHeld(fighter, 2)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x47 ends. */
void func_00225E08(Fighter *fighter) {
}

/* State 0x48: a gesture that may give something (guess). Begins. */
void func_00225E10(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x19E);
    Fighter_Say(fighter, 0x23);
    fighter->unk1458++;
}

/* State 0x48, each picture. */
void func_00225E50(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x48: the state that follows, or -1. At its end some characters get ki or other points. */
s32 func_00225F00(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (Fighter_IsBit(fighter, 1, 1)) {
            Fighter_SetBit(fighter, 3, 0x100000, 1);
            if (func_00203C58(fighter, 0x200000)) {
                func_00203810(fighter, 20000);
            }
            if (func_00203C58(fighter, 0x800000)) {
                fighter->unk1188 += 50000;
                if (fighter->unk1188 > 100000) {
                    fighter->unk1188 = 100000;
                }
            }
            if (func_00203C58(fighter, 0x2000000)) {
                func_00203968(fighter, 100000);
            }
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x48 ends. */
void func_00225FF0(Fighter *fighter) {
}
