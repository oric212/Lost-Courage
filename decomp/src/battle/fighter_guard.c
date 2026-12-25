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

/* Bits of Fighter.stateFlags in the states 0x3A to 0x40. */
#define GUARD_IDLE 1
#define GUARD_STRONG 2 /* guess: it costs ki */

/* The same in the state 0x43. */
#define PARRY_OTHER 1 /* the other of its two motions comes next */
#define PARRY_AGAIN 2

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
s32 Fighter_IsMotionNew(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
void Fighter_AddKi(Fighter *fighter, s32 value); /* gives ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void Fighter_AddStock(Fighter *fighter, s32 value);
s32 Fighter_HasStock(Fighter *fighter, s32 value);
void Fighter_TakeStock(Fighter *fighter, s32 value);
void Fighter_AddMaxPower(Fighter *fighter, s32 value);
s32 Fighter_IsKiFull(Fighter *fighter);
s32 Fighter_IsMaxPowerFull(Fighter *fighter);
s32 Fighter_IsKiEmpty(Fighter *fighter); /* no ki left */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
f32 Fighter_GetOtherMidPitch(Fighter *fighter);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
void Fighter_NoteLesson(Fighter *fighter, s32 bits);
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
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
s32 Fighter_WidenSearch(Fighter *fighter, f32 angle); /* widens the field in which it sees the other one */
s32 Fighter_CanSeeOther(Fighter *fighter); /* the other one is in that field */
s32 Fighter_IsOnSomething(Fighter *fighter); /* whether it stands on something */
void Fighter_LimitLean(Fighter *fighter, f32 far);
s32 Fighter_GetThreat(Fighter *fighter, f32 time, f32 bigTime); /* what comes at it within a time */
s32 Fighter_GetWish(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter); /* what it does without a wish (guess) */
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags38(Fighter *fighter);
s32 CharaInfo_HasScouter(Fighter *fighter);
s32 CharaInfo_GetKiGain(Fighter *fighter); /* ki in each picture (guess) */
s32 CharaInfo_GetKiGainFast(Fighter *fighter); /* the same while bit 0x100 is set */
s32 CharaInfo_GetGuardKi(Fighter *fighter); /* ki in each picture of the strong guard (guess) */
s32 CharaInfo_GetMaxPowerGain(Fighter *fighter);
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
f32 Move_GetTurn(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 Move_GetAngle(Fighter *fighter, s32 idx); /* an angle */
void CharaSway_Push(Chara *chara, f32 *dir, f32 max);
f32 Vec_Length(f32 *v); /* length */

/* State 0x2D: it gathers ki. Begins. */
void FighterKiCharge_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x40);
}

/* State 0x2D, each picture. Three motions: it begins, gathers, and the gauge is full. */
void FighterKiCharge_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x40:
            if (Fighter_StepMotionTo(fighter, 0x41, 1)) {
                if (CharaInfo_GetFlags38(fighter) & 0x100) {
                    Fighter_AskSound(fighter, 0x3E);
                } else {
                    Fighter_AskSound(fighter, 0x15);
                }
                Fighter_Say(fighter, 0xD);
                Fighter_NoteLesson(fighter, 0x100);
            }
            break;
        case 0x41: {
            s32 ki;

            Fighter_StepMotionLoop(fighter, 0);
            if (CharaInfo_GetFlags38(fighter) & 0x100) {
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
            Fighter_AddKi(fighter, ki);
            Fighter_ShakeLarge(fighter, 0.8f, 0.1f);
            if (CharaInfo_GetFlags38(fighter) != 0x80) {
                VuVec way;

                way[0] = -sinf(Fighter_GetBody(fighter)->angle[1]);
                way[1] = -1.0f;
                way[2] = -cosf(Fighter_GetBody(fighter)->angle[1]);
                sceVu0ScaleVector(way, way, 0.1f);
                CharaSway_Push(fighter->chara, way, 3.0f);
            }
            if (Fighter_IsBit(fighter, 0, 4)) {
                FighterFx_SetBits(fighter, 0x8000000000);
            }
            if (Fighter_IsKiFull(fighter)) {
                if (Fighter_HasStock(fighter, KI_MAX)) {
                    Fighter_AddMaxPower(fighter, CharaInfo_GetMaxPowerGain(fighter));
                    Fighter_SetBit(fighter, 13, 1, 1);
                }
                Fighter_SetBit(fighter, 0, 0x1000, 0);
            }
            if (Fighter_IsMaxPowerFull(fighter)) {
                Fighter_SetNextMotion(fighter, 0x42);
                FighterFx_SetBits(fighter, 0x100);
                Fighter_TakeStock(fighter, KI_MAX);
                if (CharaInfo_GetFlags38(fighter) & 0x100) {
                    Fighter_AskSound(fighter, 0x40);
                } else {
                    Fighter_AskSound(fighter, 0x17);
                }
                Fighter_Say(fighter, 0x13);
                Fighter_SetBit(fighter, 0, 0x800, 1);
                FighterView_Shake(fighter, 4.0f, 0.3f);
                Fighter_Shake(fighter, 0.8f, 0.4f);
                Fighter_SetBit(fighter, 16, 0x40000, 1);
                Fighter_NoteLesson(fighter, 0x200);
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
s32 FighterKiCharge_GetNext(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) != 0x42 && !Fighter_IsBit(fighter, 0, 0x800)) {
        s32 next = Fighter_GetWish(fighter, 0x63407C2);

        if (next != STATE_NONE) {
            Fighter_AskBlend(fighter, 0.15f);
            return next;
        }
        if (!FighterPad_IsHeld(fighter, 7)) {
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    if (Fighter_IsMotionOver(fighter, 0x42)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x2D ends. */
void FighterKiCharge_End(Fighter *fighter) {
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
void FighterGuard_Begin(Fighter *fighter) {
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
void FighterGuard_Update(Fighter *fighter) {
    s32 *time = &fighter->step;
    s32 next;

    fighter->stateFlags &= ~GUARD_IDLE;
    switch (Fighter_GetMotion(fighter)) {
        case 0x100:
        case 0x102:
        case 0x104:
        case 0x106:
        case 0x108:
            Fighter_StepMotionLoop(fighter, 0);
            fighter->stateFlags |= GUARD_IDLE;
            fighter->stateFlags &= ~GUARD_STRONG;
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
                Fighter_AskBlend(fighter, 0.15f);
                *time = 0;
            } else if (fighter->stateTime > 0 && FighterPad_IsPressed(fighter, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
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
                Fighter_AskBlend(fighter, 0.15f);
            }
            Fighter_SetBit(fighter, 6, 4, 1);
            break;
        case 0x10B:
            if (Fighter_StepMotionTo(fighter, 0x100, 0)) {
                Fighter_AskBlend(fighter, 0.15f);
            }
            Fighter_SetBit(fighter, 6, 4, 1);
            break;
        case 0xFD:
            Fighter_StepMotion(fighter, 0);
            break;
        case 0x191:
            Fighter_StepMotionTo(fighter, 0x192, 1);
            fighter->stateFlags &= ~GUARD_STRONG;
            Fighter_TakeKi(fighter, CharaInfo_GetGuardKi(fighter), 0);
            Fighter_SetBit(fighter, 13, 8, 1);
            break;
        case 0x192:
            Fighter_StepMotionLoop(fighter, 0);
            fighter->stateFlags |= GUARD_STRONG;
            Fighter_TakeKi(fighter, CharaInfo_GetGuardKi(fighter), 0);
            Fighter_SetBit(fighter, 13, 8, 1);
            Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
            if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x100);
            }
            if (Fighter_IsKiEmpty(fighter)) {
                Fighter_AskBlend(fighter, 0.15f);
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
    if (Fighter_IsBit(fighter, 0, 4) && Vec_Length(Fighter_GetBody(fighter)->move) > 1.8518516f) {
        FighterFx_SetBits(fighter, 0x800000000);
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (fighter->stateFlags & GUARD_STRONG) {
        Fighter_SetBit(fighter, 3, 0x200000, 1);
    }
}

/* States 0x3A to 0x40: the state that follows, or -1. */
s32 FighterGuard_GetNext(Fighter *fighter) {
    s32 next;

    if (Fighter_IsBit(fighter, 4, 0x2000)) {
        return 0x9D;
    }
    next = Fighter_GetWish(fighter, 0x6000000);
    if (next != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.15f);
        return next;
    }
    if ((fighter->stateFlags & GUARD_IDLE) && !Fighter_IsBit(fighter, 4, 0x100600) &&
        !Fighter_IsBit(fighter, 2, 0x10) && !FighterPad_IsHeld(fighter, 2)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsMotionOver(fighter, 0xFD)) {
        Fighter_AskBlend(fighter, 0.1f);
        return 0x49;
    }
    return STATE_NONE;
}

/* States 0x3A to 0x40 end. */
void FighterGuard_End(Fighter *fighter) {
}

/* State 0x41 begins. */
void FighterTurnToOther_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xFF);
    if (Fighter_IsBit(fighter, 0, 1) && Fighter_IsBit(fighter, 1, 1)) {
        Fighter_Say(fighter, 0x1E);
    }
}

/* State 0x41, each picture. */
void FighterTurnToOther_Update(Fighter *fighter) {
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
s32 FighterTurnToOther_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x41 ends. */
void FighterTurnToOther_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
}

/* State 0x42: it looks for the other fighter. Begins; some characters have a motion in front of it. */
void FighterSearch_Begin(Fighter *fighter) {
    if (CharaInfo_HasScouter(fighter)) {
        Fighter_StartMotion(fighter, 0x198);
    } else {
        Fighter_StartMotion(fighter, 0x197);
    }
    fighter->unk168 = Angle_Wrap(Fighter_GetBody(fighter)->yaw - fighter->unk150);
}

/* State 0x42, each picture: its field of view widens until the other fighter is in it. */
void FighterSearch_Update(Fighter *fighter) {
    s32 isLooking = 0;

    switch (Fighter_GetMotion(fighter)) {
        case 0x198:
            if (Fighter_StepMotionTo(fighter, 0x197, 0)) {
                Fighter_AskBlend(fighter, 0.15f);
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
    if (isLooking && Fighter_WidenSearch(fighter, HALF_PI)) {
        Fighter_Say(fighter, 0x26);
    }
    if (Fighter_CanSeeOther(fighter)) {
        Fighter_SetBit(fighter, 0, 1, 1);
        Fighter_Turn(fighter, 1, 12, PI, 0.0f);
        Fighter_Say(fighter, 0x27);
        Fighter_AskSound(fighter, 0x2C);
        Fighter_NoteLesson(fighter, 4);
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
s32 FighterSearch_GetNext(Fighter *fighter) {
    if (!FighterPad_IsHeld(fighter, 6)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x42 ends: the field of view is as before. */
void FighterSearch_End(Fighter *fighter) {
    fighter->searchAngle = 0.5f;
    fighter->searchDist = 500.0f;
}

/* State 0x03 begins. */
void FighterTalkPose_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x199);
}

/* State 0x03, each picture. */
void FighterTalkPose_Update(Fighter *fighter) {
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
s32 FighterTalkPose_GetNext(Fighter *fighter) {
    return Fighter_IsBit(fighter, 11, 2) ? 6 : STATE_NONE;
}

/* State 0x03 ends. */
void FighterTalkPose_End(Fighter *fighter) {
}

/* State 0x04 begins. */
void FighterWinPose_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x19B);
    Fighter_SetBit(fighter, 9, 0x1000000, 1);
    Fighter_SetBit(fighter, 1, 0x20000, 1);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    fighter->stunTime = 0;
}

/* State 0x04, each picture. */
void FighterWinPose_Update(Fighter *fighter) {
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
s32 FighterWinPose_GetNext(Fighter *fighter) {
    return Fighter_IsBit(fighter, 11, 8) ? 6 : STATE_NONE;
}

/* State 0x04 ends. */
void FighterWinPose_End(Fighter *fighter) {
}

/* State 0x05 begins. */
void FighterLosePose_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x19D);
    Fighter_SetBit(fighter, 9, 0x1000000, 1);
    Fighter_SetBit(fighter, 1, 0x20000, 1);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* State 0x05, each picture. */
void FighterLosePose_Update(Fighter *fighter) {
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
s32 FighterLosePose_GetNext(Fighter *fighter) {
    return Fighter_IsBit(fighter, 11, 0x20) ? 6 : STATE_NONE;
}

/* State 0x05 ends. */
void FighterLosePose_End(Fighter *fighter) {
}

/* State 0x43: it knocks blasts away (guess), again and again. Begins. */
void FighterDeflect_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10F);
}

/* State 0x43, each picture. Two motions take turns while the button is pressed in time. */
void FighterDeflect_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x10F:
        case 0x110:
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Say(fighter, 5);
            }
            if (fighter->stateFlags & PARRY_AGAIN) {
                if (Fighter_StepMotionTo(fighter, fighter->stateFlags & PARRY_OTHER ? 0x10F : 0x110, 0)) {
                    fighter->stateFlags ^= PARRY_OTHER;
                    fighter->stateFlags &= ~PARRY_AGAIN;
                }
            } else {
                if (Fighter_StepMotionTo(fighter, Fighter_IsBit(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    Fighter_AskBlend(fighter, 0.3f);
                }
            }
            if (FighterPad_IsPressed(fighter, 2)) {
                s32 kind = Fighter_GetThreat(fighter, 10.0f, 0.0f);

                if (kind == 1 || kind == 2) {
                    fighter->stateFlags |= PARRY_AGAIN;
                }
            }
            Fighter_SetBit(fighter, 3, 0x40, 1);
            Fighter_SetBit(fighter, 3, 0x80, 1);
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 1);
            if (FighterPad_IsPressed(fighter, 2)) {
                s32 kind = Fighter_GetThreat(fighter, 10.0f, 0.0f);

                if (kind == 1 || kind == 2) {
                    Fighter_SetNextMotion(fighter, fighter->stateFlags & PARRY_OTHER ? 0x10F : 0x110);
                    fighter->stateFlags ^= PARRY_OTHER;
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
s32 FighterDeflect_GetNext(Fighter *fighter) {
    s32 next = Fighter_GetWish(fighter, 0x71E);

    if (next != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.15f);
        return next;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0:
        case 0x32:
            if (!Fighter_IsBit(fighter, 2, 0x200)) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x43 ends. */
void FighterDeflect_End(Fighter *fighter) {
}

/* State 0x44 begins. */
void FighterReflect_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x113);
    Fighter_Say(fighter, 5);
}

/* State 0x44, each picture. */
void FighterReflect_Update(Fighter *fighter) {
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
s32 FighterReflect_GetNext(Fighter *fighter) {
    s32 next = Fighter_GetWish(fighter, 0x71E);

    if (next != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.15f);
        return next;
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x44 ends. */
void FighterReflect_End(Fighter *fighter) {
}

/* State 0x45: a flight to the other fighter. Begins. */
void FighterDashDeflect_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x111);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_Say(fighter, 5);
}

/* State 0x45, each picture. Two motions: it flies, and it comes to a stop. */
void FighterDashDeflect_Update(Fighter *fighter) {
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
            if (Fighter_IsOnSomething(fighter)) {
                Fighter_GetBody(fighter)->speed = 0.0f;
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
        rise = Fighter_GetOtherMidPitch(fighter);
        if (rise > 0.0f) {
            rise *= 0.5f;
        }
        Fighter_GetBody(fighter)->lean = rise * rate;
        Fighter_LimitLean(fighter, 10.0f);
    }
}

/* State 0x45: the state that follows, or -1. */
s32 FighterDashDeflect_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x45 ends. */
void FighterDashDeflect_End(Fighter *fighter) {
}

/* State 0x46 begins. */
void FighterJumpDeflect_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x112);
    Fighter_SetBit(fighter, 0, 2, 0);
    Fighter_Say(fighter, 5);
}

/* State 0x46, each picture. */
void FighterJumpDeflect_Update(Fighter *fighter) {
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
s32 FighterJumpDeflect_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 0, 4)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return 0xA;
    }
    return STATE_NONE;
}

/* State 0x46 ends. */
void FighterJumpDeflect_End(Fighter *fighter) {
}

/* State 0x47 begins. */
void FighterAbsorb_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10F);
    Fighter_AskSound(fighter, 0x1F);
}

/* State 0x47, each picture. */
void FighterAbsorb_Update(Fighter *fighter) {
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
s32 FighterAbsorb_GetNext(Fighter *fighter) {
    if (!FighterPad_IsHeld(fighter, 2)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x47 ends. */
void FighterAbsorb_End(Fighter *fighter) {
}

/* State 0x48: a gesture that may give something (guess). Begins. */
void FighterTaunt_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x19E);
    Fighter_Say(fighter, 0x23);
    fighter->unk1458++;
}

/* State 0x48, each picture. */
void FighterTaunt_Update(Fighter *fighter) {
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
s32 FighterTaunt_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fighter_IsBit(fighter, 1, 1)) {
            Fighter_SetBit(fighter, 3, 0x100000, 1);
            if (Fighter_HasItemFlag(fighter, 0x200000)) {
                Fighter_AddKi(fighter, 20000);
            }
            if (Fighter_HasItemFlag(fighter, 0x800000)) {
                fighter->switchGauge += 50000;
                if (fighter->switchGauge > 100000) {
                    fighter->switchGauge = 100000;
                }
            }
            if (Fighter_HasItemFlag(fighter, 0x2000000)) {
                Fighter_AddStock(fighter, 100000);
            }
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x48 ends. */
void FighterTaunt_End(Fighter *fighter) {
}
