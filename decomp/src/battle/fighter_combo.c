#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x66 to 0x72, 0x74, 0x75, 0x79 and 0x7A: hits that follow others, charged ones,
 * blows in a row, and those that first bring it next to the other fighter. The table gFighterStates has four functions
 * for each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define CHARGE_SPEED 0.4629629f
#define STEP_ANY 10000.0f /* the speed changes at once */

/* The motion of a charge that another button ends. */
#define MOTION_CANCEL 0x39

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xBDC];
    f32 unkBDC;
} ActChara;

extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void func_001F9D10(Fighter *fighter, s32 motion);
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
void func_001F9E78(Fighter *fighter);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 func_001FA2E0(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionFrame(Fighter *fighter); /* the picture of the motion */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the same as a part of its length */
void func_001FA360(Fighter *fighter, f32 speed);
void func_001FA380(Fighter *fighter, f32 speed);
void FighterView_StartFlight(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                   s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay, f32 pitch,
                   f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags); /* moves the camera */
s32 func_00203C08(Fighter *fighter); /* no ki left */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
f32 Side_GetHeight(s32 side);                     /* the height of the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
f32 func_00209730(s32 side, f32 *pos);
void Fighter_AskSound(Fighter *fighter, s32 num);  /* a sound */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
f32 func_00210C40(Fighter *fighter);
f32 func_00210D50(Fighter *fighter);                      /* size of the other fighter */
s32 func_00210E18(Fighter *fighter);                      /* what the other fighter does */
void func_00210F30(Fighter *fighter, f32 *pos, s32 node); /* of the other fighter */
void func_00210FD0(Fighter *fighter, f32 *pos);           /* where to stand next to the other fighter (guess) */
f32 Angle_Wrap(f32 angle);                             /* brings it between -pi and pi */
s32 func_00211328(Fighter *fighter, s32 word, s32 bit);   /* set in the last picture */
void func_002118F0(Fighter *fighter, f32 *center);
f32 FightRand_Float(void);    /* 0 to 1, at random */
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
void func_00212A18(Fighter *fighter, f32 power, f32 time);
void func_00212A70(Fighter *fighter, f32 time);
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void func_002163B8(Fighter *fighter, f32 time);
void func_00216550(Fighter *fighter);
void Fighter_Fall(Fighter *fighter);
s32 Fighter_GetOldState(Fighter *fighter);             /* the state before this one */
s32 Fighter_GetNextState(Fighter *fighter);             /* the state that is asked for, or -1 */
void Fighter_AskState(Fighter *fighter, s32 state); /* asks for a state */
f32 func_00217690(f32 height, f32 speed);        /* the speed of a fall that ends this far below */
s32 func_00217BD0(Fighter *fighter);             /* whether it stands on something */
void func_00217CB8(Fighter *fighter);            /* turns to the other fighter once */
void func_002182A8(Fighter *fighter);            /* keeps which button is pressed */
void func_002188C8(Fighter *fighter);            /* sets the speed of a charge */
s32 Fighter_GetNextWish(Fighter *fighter);             /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Fighter_GetAttackNum(Fighter *fighter); /* number of its attack, or -1 */
s32 Melee_GetVoice(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter);          /* bits of what the character can do (guess) */
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3);
void PoseChara_ResetSphere(Chara *chara);
f32 floorf(f32 x); /* floorf */

/* States 0x66 to 0x68: it waits for the other fighter (guess) while one of four buttons is held and ki is left. */
void func_0021CAF0(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10D);
}

/* States 0x66 to 0x68, each picture. */
void func_0021CB08(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    func_00212A18(fighter, 0.7f, 0.1f);
    Fighter_SetBit(fighter, 13, 8, 1);
    if (Fighter_GetState(fighter) == 0x68) {
        Fighter_SetBit(fighter, 3, 0x8000, 1);
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0x66 to 0x68: the state that follows, or -1. */
s32 func_0021CC08(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x10)) {
        switch (Fighter_GetState(fighter)) {
            case 0x66:
                return 0x69;
            case 0x67:
                return 0x7E;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        s32 isOver = 0;

        if (!FighterPad_IsHeld(fighter, 2) && !FighterPad_IsHeld(fighter, 3) && !FighterPad_IsHeld(fighter, 1)) {
            isOver = !FighterPad_IsHeld(fighter, 0);
        }
        if (func_00203C08(fighter)) {
            isOver = 1;
        }
        if (isOver) {
            func_001F9DF8(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    return STATE_NONE;
}

/* States 0x66 to 0x68 end. */
void func_0021CD18(Fighter *fighter) {
}

/* State 0x69: follows the state 0x66. */
void func_0021CD20(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10E);
    Fighter_GetBody(fighter)->unkC0 = 9.259259f;
}

/* State 0x69, each picture. */
void func_0021CD58(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x69: the state that follows, or -1. */
s32 func_0021CE10(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x69 ends. */
void func_0021CE70(Fighter *fighter) {
}

/* State 0x6A: a charged attack in the row of hits; after the state 0x1B it is already drawn back. */
void func_0021CE78(Fighter *fighter) {
    if (Fighter_GetOldState(fighter) == 0x1B) {
        Fighter_StartMotion(fighter, 0x9D);
    } else {
        Fighter_StartMotion(fighter, 0x9C);
    }
    func_00217CB8(fighter);
    func_001F9DF8(fighter, 0.2f);
    fighter->unk147C[8]++;
}

/* State 0x6A, each picture. */
void func_0021CEE8(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x9C:
            func_002188C8(fighter);
            Fighter_StepMotionTo(fighter, 0x9D, 1);
            break;
        case 0x9D:
            func_002188C8(fighter);
            if (Fighter_StepMotionTo(fighter, 0x9E, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x9E);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    func_002182A8(fighter);
                    Fighter_AskSound(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->unk9B0 = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            break;
        case 0x9E:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                Fighter_AskSound(fighter, 0x4B);
            }
            speed = 0.0f;
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            Fighter_SetBit(fighter, 5, 0x800, 1);
            break;
    }
    if (!Fighter_IsBit(fighter, 5, 4)) {
        speed = 0.0f;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x6A: the state that follows, or -1. */
s32 func_0021D1C0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x1002)) {
        if (CharaInfo_GetFlags34(fighter) & 0x40000) {
            if (func_00210E18(fighter) == 0x9A && FighterPad_IsPressed(fighter, 1) && !FighterPad_IsHeld(fighter, 7)) {
                Fighter_AskState(fighter, 0x6B);
            }
            if (Fighter_GetMotionRate(fighter) > 0.3f && Fighter_GetNextState(fighter) == 0x6B) {
                return Fighter_GetNextState(fighter);
            }
        }
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (Fighter_GetMotion(fighter) == MOTION_CANCEL && fighter->unk9C0 >= 0) {
            s32 next = Fighter_GetAttackWish(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x6A ends. */
void func_0021D338(Fighter *fighter) {
}

/* State 0x6C: another charged attack in the row of hits. */
void func_0021D340(Fighter *fighter) {
    if (Fighter_GetOldState(fighter) == 0x1B) {
        Fighter_StartMotion(fighter, 0x54);
    } else {
        Fighter_StartMotion(fighter, 0x53);
    }
    func_00217CB8(fighter);
    fighter->unk147C[8]++;
}

/* State 0x6C, each picture. */
void func_0021D3A8(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x53:
            func_002188C8(fighter);
            Fighter_StepMotionTo(fighter, 0x54, 0);
            break;
        case 0x54:
            func_002188C8(fighter);
            if (Fighter_StepMotionTo(fighter, 0x55, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x55);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    func_002182A8(fighter);
                    Fighter_AskSound(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->unk9B0 = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            break;
        case 0x55:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                Fighter_Say(fighter, Melee_GetVoice(fighter));
            }
            speed = 0.0f;
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            Fighter_SetBit(fighter, 5, 0x800, 1);
            break;
    }
    if (!Fighter_IsBit(fighter, 5, 4)) {
        speed = 0.0f;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x6C: the state that follows, or -1. */
s32 func_0021D688(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x1002)) {
        if (CharaInfo_GetFlags34(fighter) & 0x4000) {
            if (func_00210E18(fighter) == 0x9C && FighterPad_IsPressed(fighter, 1)) {
                Fighter_AskState(fighter, 0x7B);
            }
            if (Fighter_GetMotionRate(fighter) > 0.4f && Fighter_GetNextState(fighter) == 0x7B) {
                func_001F9DF8(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        }
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (Fighter_GetMotion(fighter) == MOTION_CANCEL && fighter->unk9C0 >= 0) {
            s32 next = Fighter_GetAttackWish(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.15f);
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x6C ends. */
void func_0021D808(Fighter *fighter) {
}

/* State 0x6D: the same attack without a charge. */
void func_0021D810(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x53);
    func_00217CB8(fighter);
    fighter->unk1454++;
}

/* State 0x6D, each picture. */
void func_0021D850(Fighter *fighter) {
    f32 speed = 11.11111f;
    f32 step = STEP_ANY;

    switch (Fighter_GetMotion(fighter)) {
        case 0x53:
            Fighter_StepMotionTo(fighter, 0x55, 0);
            break;
        case 0x55:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = GRAVITY;
            if (Fighter_IsBit(fighter, 4, 0xC) && func_00217BD0(fighter)) {
                Fighter_GetBody(fighter)->unkC0 = speed;
            }
            break;
    }
    Fighter_Turn(fighter, 1, 9, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
}

/* State 0x6D: the state that follows, or -1. */
s32 func_0021D960(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x59);
        }
        if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_GetNextState(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x6D ends. */
void func_0021DA48(Fighter *fighter) {
}

/* State 0x6E: that attack in flight. */
void func_0021DA50(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x53);
    Fighter_SetBit(fighter, 0, 2, 1);
}

/* State 0x6E, each picture. */
void func_0021DA88(Fighter *fighter) {
    s32 isAimed = 1;
    f32 speed = Move_GetSpeed(fighter, 6);
    f32 flight = speed;
    f32 step = STEP_ANY;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x53:
            Fighter_StepMotionTo(fighter, 0x54, 0);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x400);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            break;
        case 0x54:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            } else if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            } else if (!Fighter_IsBit(fighter, 0, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            }
            fighter->unk9B0 = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x400);
            func_00212A18(fighter, 0.7f, 0.1f);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            break;
        case 0x55:
            Fighter_StepMotion(fighter, 0);
            func_001FA380(fighter, 2.0f);
            if (Fighter_IsBit(fighter, 4, 2)) {
                speed = 0.0f;
                Fighter_GetBody(fighter)->unkC0 = speed;
                if (!func_00211328(fighter, 4, 2)) {
                    VuVec way;
                    f32 fall;

                    Fighter_GetWayToOther(fighter, way);
                    fall = func_00217690(way[1] + func_00210C40(fighter), speed);
                    *(f32 *)Fighter_GetBody(fighter)->unkC4 = fall;
                }
            }
            if (Fighter_IsBit(fighter, 4, 0xC)) {
                speed = 0.0f;
                isAimed = 0;
                step = GRAVITY;
                if (func_00217BD0(fighter)) {
                    Fighter_GetBody(fighter)->unkC0 = speed;
                }
            }
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
    }
    if (Fighter_IsBit(fighter, 0, 1) && isAimed) {
        f32 rate = 1.0f - fighter->unk8CC * 3.0f / 30.0f;

        if (rate < 0.0f) {
            rate = 0.0f;
        }
        Fighter_TurnAround(fighter, flight, 0.10471975f, 0.10471975f, rate * 0.94247768f, rate * QUARTER_PI, QUARTER_PI,
                      1.0f, 1);
    } else {
        Fighter_Turn(fighter, 5, 13, TWO_PI, 1.0f);
    }
    Fighter_SetDir(fighter, 3, 1.0f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 5, 0x40, 1);
    Fighter_SetBit(fighter, 1, 0x2000, 1);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* State 0x6E: the state that follows, or -1. */
s32 func_0021DEB0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2) && Fighter_IsBit(fighter, 0, 0x800)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x6F);
        }
        if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_GetNextState(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        Fighter_GetGauge(fighter)->unk1C = 0;
        *(s32 *)&fighter->unkA30[0][1] = 60;
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x6E ends. */
void func_0021DFC0(Fighter *fighter) {
}

/* State 0x6F: eight fast hits in a row, one each time, with a view of their own. */
void func_0021DFC8(Fighter *fighter) {
    s32 motion = 0x43;

    if (Fighter_GetOldState(fighter) != 0x6F) {
        fighter->unk99C = 0;
        fighter->unk9B8 = 0.0f;
        fighter->unk9BC = FightClock_Mod(2);
    }
    if (fighter->unk99C < 0) {
        fighter->unk99C = 0;
    }
    if (fighter->unk99C == 4) {
        fighter->unk99C = 5;
    }
    if (fighter->unk99C == 9) {
        fighter->unk99C = 0;
    }
    switch (fighter->unk99C) {
        case 0:
            motion = 0x43;
            break;
        case 1:
            motion = 0x44;
            break;
        case 2:
            motion = 0x45;
            break;
        case 3:
            motion = 0x46;
            break;
        case 5:
            motion = 0x48;
            break;
        case 6:
            motion = 0x49;
            break;
        case 7:
            motion = 0x4A;
            break;
        case 8:
            motion = 0x4B;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    fighter->unk99C++;
    func_00217CB8(fighter);
}

/* State 0x6F, each picture. The camera turns around both, or jumps to a new place for each hit. */
void func_0021E0D0(Fighter *fighter) {
    f32 speed = 1.8518516f;
    VuVec pos;
    VuVec otherPos;
    VuVec middle;
    f32 size[2];
    f32 dist;
    f32 yaw;
    f32 pitch;

    switch (Fighter_GetMotion(fighter)) {
        case 0x43:
        case 0x44:
        case 0x45:
        case 0x46:
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
            func_001FA360(fighter, 4.0f);
            func_001FA380(fighter, 2.0f);
            if (Fighter_GetNextState(fighter) == STATE_NONE) {
                if (Fighter_StepMotionTo(fighter, Fighter_IsBit(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    func_001F9DF8(fighter, 0.3f);
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            break;
        case 0:
        case 0x32:
            speed = 0.0f;
            Fighter_StepMotion(fighter, 1);
            break;
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 4, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    Side_GetNodePos(fighter->side, pos, 3);
    func_00210F30(fighter, otherPos, 3);
    sceVu0InterVector(middle, pos, otherPos, 0.5f);
    size[0] = Side_GetHeight(fighter->side) * 1.5f;
    size[1] = func_00210D50(fighter) * 1.5f;
    dist = size[1] < size[0] ? size[0] : size[1];
    if (fighter->unk9BC == 0) {
        fighter->unk9B8 = Angle_Wrap(fighter->unk9B8 + 0.13333333f);
        yaw = fighter->unk9B8;
        pitch = -0.3f;
    } else {
        if (fighter->unk8CC == 0) {
            fighter->unk8D0 = FightRand_Float() * TWO_PI - PI;
            fighter->unk8D4 = FightRand_Float() * 0.6f - 0.4f;
            fighter->unk8D8 = FightRand_Float() * 0.5f + 1.0f;
        } else {
            fighter->unk8D8 -= 0.05f;
            if (fighter->unk8D8 < 0.8f) {
                fighter->unk8D8 = 0.8f;
            }
        }
        dist *= fighter->unk8D8;
        yaw = fighter->unk8D0;
        pitch = fighter->unk8D4;
    }
    FighterView_StartFlight(fighter, middle, D_00344BE0, pos, D_00344BE0, middle, D_00344BE0, -1, -1, -1, -1, yaw, 0.0f, pitch,
                  0.0f, dist, 0.0f, 1, 0x47);
}

/* State 0x6F: the state that follows, or -1. */
s32 func_0021E428(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 0, 0x800)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x6F);
        }
        if (FighterPad_IsPressed(fighter, 1)) {
            Fighter_AskState(fighter, 0x5D);
        }
    }
    switch (Fighter_GetMotion(fighter)) {
        default:
            if (Fighter_IsBit(fighter, 2, 1)) {
                if (Fighter_IsBit(fighter, 4, 2) && Fighter_GetNextState(fighter) != STATE_NONE) {
                    func_001F9DF8(fighter, 0.1f);
                    return Fighter_GetNextState(fighter);
                }
                func_001F9DF8(fighter, 0.15f);
                Fighter_GetGauge(fighter)->unk1C = 0;
                *(s32 *)&fighter->unkA30[0][1] = 60;
                return Fighter_GetNextWish(fighter);
            }
            break;
        case 0:
        case 0x32:
            if (Fighter_IsBit(fighter, 4, 2) && Fighter_GetNextState(fighter) != STATE_NONE) {
                func_001F9DF8(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
            if (!Fighter_IsBit(fighter, 2, 0x200)) {
                func_001F9DF8(fighter, 0.15f);
                Fighter_GetGauge(fighter)->unk1C = 0;
                *(s32 *)&fighter->unkA30[0][1] = 60;
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x6F ends. */
void func_0021E5E8(Fighter *fighter) {
    Fighter_SetBit(fighter, 14, 0x40, 1);
}

/* State 0x70: it vanishes and comes back next to the other fighter for one more hit (guess). */
void func_0021E608(Fighter *fighter) {
    s32 motion;

    FighterFx_SetBits(fighter, 0x2000);
    Fighter_AskSound(fighter, 0x20);
    func_00212A70(fighter, 0.2f);
    switch (Fighter_GetOldState(fighter)) {
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x4D:
        case 0x4E:
        case 0x4F:
            Fighter_Say(fighter, 0x1D);
            break;
        default:
            Fighter_Say(fighter, 5);
            break;
    }
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    *(f32 *)Fighter_GetBody(fighter)->unkC4 = 0.0f;
    Fighter_SetBit(fighter, 0, 2, 1);
    if (FighterPad_IsHeld(fighter, 12)) {
        motion = 0x6B;
    } else if (FighterPad_IsHeld(fighter, 13)) {
        motion = 0x6E;
    } else if (FighterPad_IsHeld(fighter, 14)) {
        motion = 0x71;
    } else if (FighterPad_IsHeld(fighter, 15)) {
        motion = 0x74;
    } else {
        motion = 0x6E;
    }
    fighter->unk8C8 = motion;
}

/* State 0x70, each picture: it waits, is moved, appears, hits. */
void func_0021E718(Fighter *fighter) {
    s32 *step = &fighter->unk8C0;
    s32 *time = &fighter->unk8C4;
    s32 *motion = &fighter->unk8C8;
    f32 *frame = &fighter->unk8D0;

    switch (*step) {
        case 0:
            Fighter_StepMotion(fighter, 0);
            (*time)++;
            if (*time == 1) {
                func_001F9D10(fighter, *motion);
                *frame += ((ActChara *)fighter->chara)->unkBDC * 30.0f / 60.0f;
            }
            if (*time == 2) {
                s32 num;

                func_001F9D10(fighter, *motion + 2);
                num = CharaMotion_GetMark(fighter->chara, 1, 1, 0);
                num += CharaMotion_GetMark(fighter->chara, 2, 1, 0);
                *frame += num * 0.5f * 30.0f / 60.0f;
            }
            if (*time >= 4) {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
            }
            if (*time >= 8) {
                *time = 0;
                (*step)++;
            }
            break;
        case 1: {
            VuVec pos;
            VuVec otherPos;
            VuVec way;

            func_00209730(fighter->side, pos);
            func_00210FD0(fighter, otherPos);
            sceVu0SubVector(way, otherPos, pos);
            sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, way);
            PoseChara_ResetSphere(fighter->chara);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        }
        case 2:
            func_002163B8(fighter, floorf(*frame + 0.5f));
            Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            Fighter_SetDir(fighter, 3, 1.0f);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetNextMotion(fighter, *motion);
            FighterFx_SetBits(fighter, 0x4000);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        case 3: {
            s32 isAimed = 1;

            switch (Fighter_GetMotion(fighter)) {
                case 0x68:
                case 0x6B:
                case 0x6E:
                case 0x71:
                case 0x74:
                    Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 2, 0);
                    fighter->unk9B0 = 1.0f;
                    if (Fighter_GetMotionRate(fighter) < 0.7f) {
                        Fighter_SetBit(fighter, 9, 0x4000, 1);
                    }
                    if (func_001FA2E0(fighter)) {
                        Fighter_SetBit(fighter, 14, 0x40, 1);
                    }
                    break;
                case 0x6A:
                case 0x6D:
                case 0x70:
                case 0x73:
                case 0x76:
                    Fighter_StepMotion(fighter, 0);
                    fighter->unk8DC |= 1;
                    func_001FA380(fighter, 2.0f);
                    Fighter_IsBit(fighter, 4, 2);
                    isAimed = !Fighter_IsBit(fighter, 4, 8);
                    break;
            }
            if (isAimed) {
                Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            } else {
                Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
            }
            Fighter_SetDir(fighter, 5, 1.0f);
            Fighter_Move(fighter, 0.0f, GRAVITY);
            break;
        }
    }
    Fighter_SetBit(fighter, 5, 0x40, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* State 0x70: the state that follows, or -1. */
s32 func_0021EBE8(Fighter *fighter) {
    if (fighter->unk8DC & 1) {
        if (Fighter_IsBit(fighter, 4, 2)) {
            if ((CharaInfo_GetFlags34(fighter) & 0x80) && FighterPad_IsPressed(fighter, 3) && fighter->unk9A0 < fighter->unk9A4) {
                Fighter_AskState(fighter, 0x10);
            }
            if (!FighterPad_IsHeld(fighter, 7)) {
                if (FighterPad_IsPressed(fighter, 2)) {
                    Fighter_GetAttackNum(fighter);
                }
                if ((CharaInfo_GetFlags34(fighter) & 0x10) && FighterPad_IsPressed(fighter, 1) &&
                    fighter->unk9A8 < fighter->unk9AC) {
                    Fighter_AskState(fighter, 0x70);
                }
            }
            if (Fighter_IsMotionAtRate(fighter, 0.6f) && Fighter_GetNextState(fighter) != STATE_NONE &&
                func_00210E18(fighter) == 0x99) {
                func_001F9DF8(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        }
        if (Fighter_IsBit(fighter, 2, 1)) {
            func_001F9DF8(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    return STATE_NONE;
}

/* State 0x70 ends: counts what follows. */
void func_0021ED80(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->unk9A0++;
            break;
        case 0x70:
            fighter->unk9A8++;
            break;
    }
}

/* State 0x71: a hit in the row of hits without a charge. */
void func_0021EDC0(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x9F);
    func_00217CB8(fighter);
}

/* State 0x71, each picture. */
void func_0021EDF0(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 5, 1, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x71: the state that follows, or -1. */
s32 func_0021EEB8(Fighter *fighter) {
    Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 3));
    if (Fighter_GetMotionRate(fighter) > 0.8f && Fighter_GetNextState(fighter) != STATE_NONE) {
        func_001F9DF8(fighter, 0.1f);
        return Fighter_GetNextState(fighter);
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x71 ends. */
void func_0021EF78(Fighter *fighter) {
}

/* States 0x6B, 0x72, 0x79, 0x7A: it vanishes and flies at the other fighter from another side. */
void func_0021EF80(Fighter *fighter) {
    s32 motion;

    FighterFx_SetBits(fighter, 0x2000);
    Fighter_AskSound(fighter, 0x20);
    func_00212A70(fighter, 0.2f);
    Fighter_Say(fighter, 5);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    *(f32 *)Fighter_GetBody(fighter)->unkC4 = 0.0f;
    Fighter_SetBit(fighter, 0, 2, 1);
    switch (Fighter_GetState(fighter)) {
        case 0x79:
            motion = 0x6B;
            break;
        case 0x6B:
        case 0x7A:
            motion = 0x6E;
            break;
        default:
            if (FighterPad_IsHeld(fighter, 12)) {
                motion = 0x6B;
            } else if (FighterPad_IsHeld(fighter, 13)) {
                motion = 0x6E;
            } else if (FighterPad_IsHeld(fighter, 14)) {
                motion = 0x71;
            } else if (FighterPad_IsHeld(fighter, 15)) {
                motion = 0x74;
            } else {
                motion = 0x6E;
            }
            break;
    }
    fighter->unk8C8 = motion;
}

/* States 0x6B, 0x72, 0x79, 0x7A, each picture: it waits, is moved, appears, hits. */
void func_0021F098(Fighter *fighter) {
    s32 *step = &fighter->unk8C0;
    s32 *time = &fighter->unk8C4;
    s32 *motion = &fighter->unk8C8;

    switch (*step) {
        case 0:
            Fighter_StepMotion(fighter, 0);
            (*time)++;
            if (*time >= 2) {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
            }
            if (*time >= 4) {
                *time = 0;
                (*step)++;
            }
            break;
        case 1: {
            VuVec pos;
            VuVec otherPos;
            VuVec way;

            func_00209730(fighter->side, pos);
            func_00210FD0(fighter, otherPos);
            sceVu0SubVector(way, otherPos, pos);
            sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, way);
            func_002118F0(fighter, otherPos);
            Fighter_SetBit(fighter, 3, 0x1000, 1);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        }
        case 2:
            func_00216550(fighter);
            Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            Fighter_SetDir(fighter, 3, 1.0f);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetNextMotion(fighter, *motion);
            FighterFx_SetBits(fighter, 0x4000);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        case 3: {
            s32 isAimed = 1;
            f32 speed = 13.888888f;
            f32 change = STEP_ANY;

            switch (Fighter_GetMotion(fighter)) {
                case 0x68:
                case 0x6B:
                case 0x6E:
                case 0x71:
                case 0x74:
                    Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 2, 0);
                    fighter->unk9B0 = 1.0f;
                    if (Fighter_GetMotionRate(fighter) < 0.5f) {
                        Fighter_SetBit(fighter, 9, 0x4000, 1);
                    }
                    if (func_001FA2E0(fighter)) {
                        Fighter_SetBit(fighter, 14, 0x40, 1);
                    }
                    break;
                case 0x6A:
                case 0x6D:
                case 0x70:
                case 0x73:
                case 0x76:
                    Fighter_StepMotion(fighter, 0);
                    fighter->unk8DC |= 1;
                    func_001FA380(fighter, 2.0f);
                    if (Fighter_IsBit(fighter, 4, 2)) {
                        speed = 0.0f;
                        Fighter_GetBody(fighter)->unkC0 = speed;
                    }
                    if (Fighter_IsBit(fighter, 4, 0xC)) {
                        speed = 0.0f;
                        isAimed = 0;
                        change = GRAVITY;
                        if (func_00217BD0(fighter)) {
                            Fighter_GetBody(fighter)->unkC0 = speed;
                        }
                    }
                    break;
            }
            if (isAimed) {
                Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            } else {
                Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
            }
            Fighter_SetDir(fighter, 3, 0.3f);
            Fighter_Move(fighter, speed, change);
            break;
        }
    }
}

/* States 0x6B, 0x72, 0x79, 0x7A: the state that follows, or -1. */
s32 func_0021F490(Fighter *fighter) {
    if (fighter->unk8DC & 1) {
        if (Fighter_IsBit(fighter, 4, 2)) {
            if (Fighter_GetState(fighter) == 0x79 && FighterPad_IsPressed(fighter, 0)) {
                Fighter_AskState(fighter, 0x7A);
            }
            if (Fighter_IsMotionAtRate(fighter, 0.4f) && Fighter_GetNextState(fighter) != STATE_NONE) {
                func_001F9DF8(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        }
        if (Fighter_IsBit(fighter, 2, 1)) {
            func_001F9DF8(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    return STATE_NONE;
}

/* States 0x6B, 0x72, 0x79, 0x7A end. */
void func_0021F590(Fighter *fighter) {
}

/* States 0x74 and 0x75: a charged attack to one side (guess). */
void func_0021F598(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0x74:
            motion = 0x62;
            break;
        case 0x75:
            motion = 0x65;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    func_00217CB8(fighter);
    Fighter_AskSound(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* States 0x74 and 0x75, each picture. */
void func_0021F618(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x62:
        case 0x65:
            func_002188C8(fighter);
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            break;
        case 0x63:
        case 0x66:
            func_002188C8(fighter);
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    func_002182A8(fighter);
                    Fighter_AskSound(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->unk9B0 = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            break;
        case 0x64:
        case 0x67:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                Fighter_Say(fighter, Melee_GetVoice(fighter));
            }
            speed = 0.0f;
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            Fighter_SetBit(fighter, 5, 0x800, 1);
            break;
    }
    if (!Fighter_IsBit(fighter, 5, 4)) {
        speed = 0.0f;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0x74 and 0x75: the state that follows, or -1. */
s32 func_0021F8F0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        if (Fighter_GetMotion(fighter) == MOTION_CANCEL && fighter->unk9C0 >= 0) {
            s32 next = Fighter_GetAttackWish(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x74 and 0x75 end. */
void func_0021F9E0(Fighter *fighter) {
}

/* State 0 is left at once. */
s32 func_0021F9E8(Fighter *fighter) {
    return 6;
}

/* State 1: the state that follows. */
s32 func_0021F9F0(Fighter *fighter) {
    return Fighter_IsBit(fighter, 9, 0x2000000) ? 0x20 : 6;
}

/* State 2: the state that follows. */
s32 func_0021FA20(Fighter *fighter) {
    FighterFx_SetBits(fighter, 0x20);
    func_001F9E78(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 1, 0x20000, 1);
    Fighter_SetBit(fighter, 14, 0x40, 1);
    Fighter_SetBit(fighter, 9, 0x20, 1);
    return 6;
}

/* Before a state begins: turns the fighter to the angles that were asked for (guess). */
void func_0021FAA8(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 6, 1)) {
        Fighter_SetAngles(fighter, fighter->unkB64, fighter->unkB68);
    }
}

/* Before each picture of a state. */
void func_0021FAF8(Fighter *fighter) {
}
