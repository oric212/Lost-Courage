#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * Attacks with ki from the hands (guess), the states 0x87 to 0x8D, standing, in the air and in a dash, and the free
 * movement, the states 6 and 7. The table gFighterStates has four functions for each state: begin, each picture, choose
 * the state that follows (or -1), end.
 */

#define HALF_PI 1.5707963f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define NODE_BODY 17
#define DIR_DIAGONAL 0.7071f

/* Fighter.unkA10 as whole numbers. */
#define COUNT(fighter, idx) (((s32 *)(fighter)->unkA10)[idx])
/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void func_001F9D10(Fighter *fighter, s32 motion);
void func_001F9D68(Fighter *fighter, f32 arg1);
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
s32 func_001FA2E0(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
void func_001FA360(Fighter *fighter, f32 speed);
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
f32 Side_GetHeight(s32 side);                     /* the height of the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void func_00209268(s32 side, f32 *dir, f32 *pos, s32 node, f32 low, f32 high); /* to the other fighter (guess) */
void func_0020D7E8(Fighter *fighter, f32 near, f32 far);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
f32 func_00210BB0(Fighter *fighter);
f32 Angle_Wrap(f32 angle);                           /* brings it between -pi and pi */
s32 func_00211328(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
void func_00211418(Fighter *fighter, s32 bits);
s32 func_00212878(void); /* the fight is of mode 4 */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void func_002166C0(Fighter *fighter);
void func_00216970(Fighter *fighter);
f32 Fighter_GetGroundDist(Fighter *fighter);             /* height above the ground */
s32 Fighter_GetOldState(Fighter *fighter);             /* the state before this one */
s32 Fighter_GetNextState(Fighter *fighter);             /* the state that is asked for, or -1 */
void Fighter_AskState(Fighter *fighter, s32 state); /* asks for a state */
void func_002177A8(Fighter *fighter, s32 motionDown, s32 motionUp, u8 isNew);
s32 func_00217BD0(Fighter *fighter); /* whether it stands on something */
s32 func_00217DC0(Fighter *fighter); /* the motion in which it waits */
s32 func_00218128(Fighter *fighter, u32 idx);
void func_002181F0(Fighter *fighter, f32 far);
s32 func_00218838(Fighter *fighter, u8 isKept);
s32 Fighter_GetWish(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter);           /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 Shot_GetKi(Fighter *fighter);          /* the ki of one shot (guess) */
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
f32 Move_GetTurn(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 Move_GetAngle(Fighter *fighter, s32 idx); /* an angle */
s32 NodeMask_GetNode(s32 bit);                   /* from a part's bit to its number */
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3);
f32 Vec_Length(f32 *v); /* length */

/* State 0x87 begins: a hit in a row; two motions take turns (guess). */
void func_00225FF8(Fighter *fighter) {
    if (Fighter_GetOldState(fighter) != 0x87) {
        COUNT(fighter, 2) = 0;
        func_00211418(fighter, 0x8000);
    }
    if (COUNT(fighter, 2) == 0) {
        Fighter_StartMotion(fighter, 0x7D);
        COUNT(fighter, 2) = 1;
    } else {
        Fighter_StartMotion(fighter, 0x7E);
        if (!Fighter_GetGauge(fighter)->unk2C && !(CharaInfo_GetFlags30(fighter) & 0x100)) {
            COUNT(fighter, 2) = 0;
        }
    }
    COUNT(fighter, 0)++;
    COUNT(fighter, 1) = 30;
}

/* State 0x87, each picture. */
void func_002260A0(Fighter *fighter) {
    s32 next = 0;

    if (Fighter_IsBit(fighter, 0, 2)) {
        next = 0x32;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x7D:
        case 0x7E:
            if (Fighter_GetNextState(fighter) != STATE_NONE) {
                Fighter_StepMotion(fighter, 0);
            } else if (Fighter_StepMotionTo(fighter, next, 0)) {
                func_001F9DF8(fighter, 0.2f);
            }
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 2, Fighter_GetMotion(fighter) + 4, 1);
            if (func_001FA2E0(fighter)) {
                Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
            }
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 1);
            break;
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        VuVec pos;

        Side_GetNodePos(fighter->side, pos, NODE_BODY);
        func_00209268(fighter->side, fighter->unkA00, pos, NODE_BODY, -0.62831846f, 0.62831846f);
    } else {
        fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4);
        fighter->unkA00[1] = 0.0f;
        fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4);
        fighter->unkA00[3] = 0.0f;
    }
}

/* State 0x87: the state that follows, or -1. */
s32 func_002262F0(Fighter *fighter) {
    s32 next;

    Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 0xC));
    switch (Fighter_GetMotion(fighter)) {
        case 0x7D:
        case 0x7E:
            if (Fighter_IsBit(fighter, 2, 1) && Fighter_GetNextState(fighter) != STATE_NONE) {
                func_001F9DF8(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
            break;
        case 0:
        case 0x32:
            if (Fighter_GetNextState(fighter) != STATE_NONE) {
                func_001F9DF8(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
            next = Fighter_GetWish(fighter, 0x207FE);
            if (next != STATE_NONE) {
                func_001F9DF8(fighter, 0.15f);
                return next;
            }
            if (!Fighter_IsBit(fighter, 2, 0x200)) {
                func_001F9DF8(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x87 ends. */
void func_00226480(Fighter *fighter) {
}

/* State 0x88 begins: a shot that waits as long as the button is held (guess). */
void func_00226488(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x87);
    Fighter_AskSound(fighter, 0x2E);
    COUNT(fighter, 0)++;
    COUNT(fighter, 1) = 45;
    func_00211418(fighter, 0x10000);
    func_001F9D10(fighter, 0x89);
    fighter->unkA20 = NodeMask_GetNode(CharaMotion_GetMark(fighter->chara, 4, 1, 3));
    FighterFx_SetBits(fighter, 0x80000);
}

/* State 0x88, each picture. */
void func_00226510(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x87:
            Fighter_StepMotionTo(fighter, 0x88, 0);
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 3, Fighter_GetMotion(fighter) + 6, 1);
            Fighter_SetBit(fighter, 5, 0x400, 1);
            break;
        case 0x88:
            Fighter_StepMotionTo(fighter, 0x89, 0);
            fighter->unkA10[3] = Fighter_GetMotionRate(fighter);
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 3, Fighter_GetMotion(fighter) + 6, 1);
            Fighter_SetBit(fighter, 5, 0x400, 1);
            if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_SetNextMotion(fighter, 0x89);
            }
            break;
        case 0x89:
            Fighter_StepMotion(fighter, 0);
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 3, Fighter_GetMotion(fighter) + 6, 0);
            if (func_001FA2E0(fighter)) {
                Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
                Fighter_Say(fighter, 0x25);
            }
            break;
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        VuVec pos;

        Side_GetNodePos(fighter->side, pos, NODE_BODY);
        func_00209268(fighter->side, fighter->unkA00, pos, NODE_BODY, -0.62831846f, 0.62831846f);
    } else {
        fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4);
        fighter->unkA00[1] = 0.0f;
        fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4);
        fighter->unkA00[3] = 0.0f;
    }
}

/* State 0x88: the state that follows, or -1. */
s32 func_002267D8(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x89)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x88 ends. */
void func_00226830(Fighter *fighter) {
}

/* State 0x89 begins: a shot upwards (guess). */
void func_00226838(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x86);
    Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
    Fighter_GetBody(fighter)->unkC0 = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    func_00211418(fighter, 0x8000);
}

/* State 0x89, each picture. */
void func_00226898(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    func_00216970(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    if (Fighter_IsBit(fighter, 0, 1)) {
        VuVec pos;

        Side_GetNodePos(fighter->side, pos, NODE_BODY);
        func_00209268(fighter->side, fighter->unkA00, pos, NODE_BODY, 0.31415923f, QUARTER_PI);
    } else {
        fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4) * DIR_DIAGONAL;
        fighter->unkA00[1] = DIR_DIAGONAL;
        fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4) * DIR_DIAGONAL;
        fighter->unkA00[3] = 0.0f;
    }
}

/* State 0x89: the state that follows, or -1. */
s32 func_002269D0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return 0xA;
    }
    return STATE_NONE;
}

/* State 0x89 ends. */
void func_00226A20(Fighter *fighter) {
}

/* State 0x8A begins: that shot, held back like the one of state 0x88. */
void func_00226A28(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x99);
    Fighter_AskSound(fighter, 0x2E);
    func_00211418(fighter, 0x10000);
    func_001F9D10(fighter, 0x9B);
    fighter->unkA20 = NodeMask_GetNode(CharaMotion_GetMark(fighter->chara, 4, 1, 3));
    FighterFx_SetBits(fighter, 0x80000);
}

/* State 0x8A, each picture. */
void func_00226AA0(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x99:
            Fighter_StepMotionTo(fighter, 0x9A, 0);
            Fighter_SetBit(fighter, 5, 0x400, 1);
            break;
        case 0x9A:
            Fighter_StepMotionTo(fighter, 0x9B, 0);
            fighter->unkA10[3] = Fighter_GetMotionRate(fighter);
            Fighter_SetBit(fighter, 5, 0x400, 1);
            if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_SetNextMotion(fighter, 0x9B);
            }
            break;
        case 0x9B:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
            }
            break;
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    func_00216970(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 1)) {
        VuVec pos;

        Side_GetNodePos(fighter->side, pos, NODE_BODY);
        func_00209268(fighter->side, fighter->unkA00, pos, NODE_BODY, 0.31415923f, QUARTER_PI);
    } else {
        fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4) * DIR_DIAGONAL;
        fighter->unkA00[1] = DIR_DIAGONAL;
        fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4) * DIR_DIAGONAL;
        fighter->unkA00[3] = 0.0f;
    }
}

/* State 0x8A: the state that follows, or -1. */
s32 func_00226CD0(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x9B)) {
        func_001F9DF8(fighter, 0.15f);
        return 0xA;
    }
    return STATE_NONE;
}

/* State 0x8A ends. */
void func_00226D20(Fighter *fighter) {
}

/* State 0x8B begins: a shot in a dash, forward or to one of the sides (guess). */
void func_00226D28(Fighter *fighter) {
    s32 motion = 0x83;
    f32 angle = Angle_Wrap(fighter->unk150 - Fighter_GetBody(fighter)->unk10[1]);

    if (angle < -2.3561943f) {
    } else if (angle < -QUARTER_PI) {
        motion = 0x85;
    } else if (angle < QUARTER_PI) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            fighter->unk8DC |= 1;
            Fighter_SetBit(fighter, 0, 2, 1);
        }
    } else if (angle < 2.3561943f) {
        motion = 0x84;
    }
    Fighter_StartMotion(fighter, motion);
    if (Fighter_IsBit(fighter, 1, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
    func_00211418(fighter, 0x8000);
}

/* State 0x8B, each picture. */
void func_00226E40(Fighter *fighter) {
    f32 step = 1.8518518f;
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
        case 0x83:
            if (Fighter_StepMotionTo(fighter, 0x19, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            if (Fighter_IsBit(fighter, 0, 1) && (fighter->unk8DC & 1)) {
                fighter->unkA00[0] = Fighter_GetBody(fighter)->unk20[0];
                fighter->unkA00[1] = Fighter_GetBody(fighter)->unk20[1];
                fighter->unkA00[2] = Fighter_GetBody(fighter)->unk20[2];
                fighter->unkA00[3] = 0.0f;
            } else {
                fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4);
                fighter->unkA00[1] = 0.0f;
                fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4);
                fighter->unkA00[3] = 0.0f;
            }
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x84:
            if (Fighter_StepMotionTo(fighter, 0x19, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4 + HALF_PI);
            fighter->unkA00[1] = 0.0f;
            fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4 + HALF_PI);
            fighter->unkA00[3] = 0.0f;
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x85:
            if (Fighter_StepMotionTo(fighter, 0x19, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4 - HALF_PI);
            fighter->unkA00[1] = 0.0f;
            fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4 - HALF_PI);
            fighter->unkA00[3] = 0.0f;
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x19:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = GRAVITY;
            if (func_00217BD0(fighter)) {
                Fighter_GetBody(fighter)->unkC0 = speed;
            }
            break;
    }
    if (fighter->unk8DC & 1) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            f32 yawStep = Move_GetTurn(fighter, 0);
            f32 yawMax = Move_GetAngle(fighter, 0);

            Fighter_TurnAround(fighter, flight, yawStep, 0.0f, yawMax, 0.0f, QUARTER_PI, 0.3f, 1);
        } else {
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        }
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    func_0020D7E8(fighter, 20.0f, 50.0f);
    Fighter_SetBit(fighter, 13, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (fighter->unk8DC & 1) {
        Fighter_SetBit(fighter, 9, 0x200, 1);
    }
    if (Fighter_IsBit(fighter, 0, 1) && (fighter->unk8DC & 1)) {
        f32 rate = 0.0f;
        f32 rise;

        switch (Fighter_GetMotion(fighter)) {
            case 0x83:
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

/* State 0x8B: the state that follows, or -1. */
s32 func_002272B8(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x19)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x8B ends. */
void func_00227310(Fighter *fighter) {
}

/* State 0x8C begins: the shot in a dash, held back. */
void func_00227318(Fighter *fighter) {
    s32 motion = 0x90;
    f32 angle = Angle_Wrap(fighter->unk150 - Fighter_GetBody(fighter)->unk10[1]);

    if (angle < -2.3561943f) {
    } else if (angle < -QUARTER_PI) {
        motion = 0x96;
    } else if (angle < QUARTER_PI) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            fighter->unk8DC |= 1;
            Fighter_SetBit(fighter, 0, 2, 1);
        }
    } else if (angle < 2.3561943f) {
        motion = 0x93;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_AskSound(fighter, 0x2E);
    func_00211418(fighter, 0x10000);
    if (Fighter_IsBit(fighter, 1, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    func_001F9D10(fighter, motion + 2);
    fighter->unkA20 = NodeMask_GetNode(CharaMotion_GetMark(fighter->chara, 4, 1, 3));
    FighterFx_SetBits(fighter, 0x80000);
}

/* State 0x8C, each picture. */
void func_00227460(Fighter *fighter) {
    f32 step = 1.8518518f;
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
        case 0x90:
        case 0x93:
        case 0x96:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            Fighter_SetBit(fighter, 5, 0x400, 1);
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x91:
        case 0x94:
        case 0x97:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            fighter->unkA10[3] = Fighter_GetMotionRate(fighter);
            Fighter_SetBit(fighter, 5, 0x400, 1);
            if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            }
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x92:
            if (Fighter_StepMotionTo(fighter, 0x19, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            if (Fighter_IsBit(fighter, 0, 1) && (fighter->unk8DC & 1)) {
                fighter->unkA00[0] = Fighter_GetBody(fighter)->unk20[0];
                fighter->unkA00[1] = Fighter_GetBody(fighter)->unk20[1];
                fighter->unkA00[2] = Fighter_GetBody(fighter)->unk20[2];
                fighter->unkA00[3] = 0.0f;
            } else {
                fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4);
                fighter->unkA00[1] = 0.0f;
                fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4);
                fighter->unkA00[3] = 0.0f;
            }
            if (func_001FA2E0(fighter)) {
                Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
            }
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x95:
            if (Fighter_StepMotionTo(fighter, 0x19, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4 + HALF_PI);
            fighter->unkA00[1] = 0.0f;
            fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4 + HALF_PI);
            fighter->unkA00[3] = 0.0f;
            if (func_001FA2E0(fighter)) {
                Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
            }
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x98:
            if (Fighter_StepMotionTo(fighter, 0x19, 0)) {
                func_001F9DF8(fighter, 0.15f);
            }
            fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4 - HALF_PI);
            fighter->unkA00[1] = 0.0f;
            fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4 - HALF_PI);
            fighter->unkA00[3] = 0.0f;
            if (func_001FA2E0(fighter)) {
                Fighter_TakeKi(fighter, Shot_GetKi(fighter), 0);
            }
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x19:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = GRAVITY;
            if (func_00217BD0(fighter)) {
                Fighter_GetBody(fighter)->unkC0 = speed;
            }
            break;
    }
    if (fighter->unk8DC & 1) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            f32 yawStep = Move_GetTurn(fighter, 0);
            f32 yawMax = Move_GetAngle(fighter, 0);

            Fighter_TurnAround(fighter, flight, yawStep, 0.0f, yawMax, 0.0f, QUARTER_PI, 0.3f, 1);
        } else {
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        }
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    if (fighter->unk8DC & 1) {
        Fighter_SetBit(fighter, 9, 0x200, 1);
    }
    func_0020D7E8(fighter, 20.0f, 50.0f);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 1) && (fighter->unk8DC & 1)) {
        f32 rate = 0.0f;
        f32 rise;

        switch (Fighter_GetMotion(fighter)) {
            case 0x90:
            case 0x91:
            case 0x92:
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

/* State 0x8C: the state that follows, or -1. */
s32 func_00227A18(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x19)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x8C ends. */
void func_00227A70(Fighter *fighter) {
}

/* State 0x8D begins: up to fifteen shots, one hand after the other (guess). */
void func_00227A78(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x40);
}

/* State 0x8D, each picture. */
void func_00227A90(Fighter *fighter) {
    s32 *num = &fighter->unk8C0;
    s32 next;

    if (!(CharaInfo_GetFlags30(fighter) & 0x100)) {
        next = fighter->unk8DC & 1 ? 0x7D : 0x7E;
    } else {
        next = 0x7E;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x40:
            Fighter_StepMotionTo(fighter, 0x41, 1);
            break;
        case 0x41:
            Fighter_StepMotionLoop(fighter, 0);
            if (fighter->unk8CC > 30) {
                func_001F9DF8(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x7D);
            }
            break;
        case 0x7D:
        case 0x7E:
            func_001FA360(fighter, 6.0f);
            if (*num < 14) {
                if (Fighter_StepMotionTo(fighter, next, 0)) {
                    func_001F9DF8(fighter, 0.15f);
                    fighter->unk8DC ^= 1;
                    (*num)++;
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            func_002177A8(fighter, Fighter_GetMotion(fighter) + 2, Fighter_GetMotion(fighter) + 4, 1);
            break;
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        VuVec pos;

        Side_GetNodePos(fighter->side, pos, NODE_BODY);
        func_00209268(fighter->side, fighter->unkA00, pos, NODE_BODY, -0.62831846f, 0.62831846f);
    } else {
        fighter->unkA00[0] = sinf(Fighter_GetBody(fighter)->unkB4);
        fighter->unkA00[1] = 0.0f;
        fighter->unkA00[2] = cosf(Fighter_GetBody(fighter)->unkB4);
        fighter->unkA00[3] = 0.0f;
    }
}

/* State 0x8D: the state that follows, or -1. */
s32 func_00227D38(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x8D ends. */
void func_00227D98(Fighter *fighter) {
}

/* The motion that fits to its speed and to the side it shows (guess); the motion it has is not looked at. */
s32 func_00227DA0(Fighter *fighter, s32 motionNow) {
    s32 isBack = func_00218838(fighter, 0);
    s32 motion;

    if (Fighter_IsBit(fighter, 0, 0x100)) {
        motion = isBack ? 0xE9 : 0xE8;
    } else if (Vec_Length(Fighter_GetBody(fighter)->unk50) > 2.7777776f) {
        motion = isBack ? 0xE4 : 0xE3;
    } else {
        motion = isBack ? 0xE7 : 0xE6;
    }
    return motion;
}

/* State 6 begins: it waits. */
void func_00227E30(Fighter *fighter) {
    Fighter_StartMotion(fighter, func_00217DC0(fighter));
}

/* State 6, each picture. */
void func_00227E60(Fighter *fighter) {
    f32 step;

    if (Fighter_GetMotion(fighter) != func_00217DC0(fighter)) {
        func_001F9DF8(fighter, 0.15f);
        Fighter_SetNextMotion(fighter, func_00217DC0(fighter));
    }
    Fighter_StepMotionLoop(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    if (!Fighter_IsBit(fighter, 0, 2)) {
        step = Fighter_IsBit(fighter, 1, 4) ? 0.46296293f : GRAVITY;
    } else {
        step = 0.46296293f;
    }
    Fighter_Move(fighter, 0.0f, step);
    if (Fighter_GetMotion(fighter) == 0x1A4) {
        func_002166C0(fighter);
    } else {
        Fighter_Fall(fighter);
    }
    Fighter_SetBit(fighter, 9, 0x80000, 1);
    Fighter_SetBit(fighter, 1, 0x10000, 1);
    if (func_00217BD0(fighter)) {
        Fighter_GetBody(fighter)->unkC0 = 0.0f;
    }
    if (Fighter_IsBit(fighter, 0, 0x100) && !func_00211328(fighter, 0, 0x100) && !Fighter_IsBit(fighter, 0, 4) &&
        !Fighter_IsBit(fighter, 0, 2)) {
        Fighter_SetBit(fighter, 0, 2, 1);
        func_001F9DF8(fighter, 0.15f);
        Fighter_SetNextMotion(fighter, func_00217DC0(fighter));
    }
    if (Fighter_IsBit(fighter, 0, 2) && Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
        func_001F9DF8(fighter, 0.15f);
        Fighter_SetNextMotion(fighter, func_00217DC0(fighter));
    }
    Fighter_SetBit(fighter, 9, 0x40, 1);
    Fighter_SetBit(fighter, 1, 0x400, 1);
    Fighter_SetBit(fighter, 1, 0x400000, 1);
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 6: the state that follows, or -1. */
s32 func_00228118(Fighter *fighter) {
    s32 next;
    s32 mask;

    if (Fighter_GetMotion(fighter) == 0x1A4 && Fighter_GetBody(fighter)->unkDC > 90) {
        func_001F9DF8(fighter, 0.15f);
        if (Fighter_GetGroundDist(fighter) > Side_GetHeight(fighter->side) * 2.0f ||
            (func_00212878() && !(fighter->chara->contact.ground.flags & 0x80))) {
            Fighter_Say(fighter, 0);
            return 0x21;
        }
        return 0xA;
    }
    next = Fighter_GetAttackWish(fighter, 0x44F);
    if (next != STATE_NONE) {
        func_001F9DF8(fighter, 0.1f);
        return next;
    }
    mask = 0x1080783;
    if (Fighter_GetMotion(fighter) != 0x1A4) {
        mask |= 0x20;
        mask |= 0x40;
        mask |= 0x20000;
        mask |= 0x100000;
        mask |= 0x800000;
    }
    mask |= 0x40000;
    mask |= 0x200000;
    mask |= 0x400000;
    mask |= 0x2000000;
    mask |= 0x4000000;
    if (Fighter_IsBit(fighter, 1, 1)) {
        mask |= 0x800;
        mask |= 0x1000;
        mask |= 0x2000;
        mask |= 0x8000;
    } else {
        mask |= 0x4;
        mask |= 0x8;
        mask |= 0x10;
    }
    if (func_00218128(fighter, 3)) {
        mask |= 0x10000;
    }
    next = Fighter_GetWish(fighter, mask);
    if (next != STATE_NONE) {
        func_001F9DF8(fighter, 0.15f);
        return next;
    }
    return STATE_NONE;
}

/* State 6 ends. */
void func_002282B0(Fighter *fighter) {
}

/* State 7 begins: it moves where the stick points (guess). */
void func_002282B8(Fighter *fighter) {
    s32 motion = 2;

    if ((CharaInfo_GetFlags30(fighter) & 0x1000) && Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 0x100)) {
        motion = 0x1A4;
    }
    Fighter_StartMotion(fighter, motion);
    fighter->unk8D0 = sinf(Angle_Wrap(
        atan2f(Fighter_GetBody(fighter)->unk20[0], Fighter_GetBody(fighter)->unk20[2]) - fighter->unk150));
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_AskSound(fighter, 0x38);
    }
    func_00211418(fighter, 1);
}

/* State 7, each picture. */
void func_00228398(Fighter *fighter) {
    f32 *lean = &fighter->unk8D0;
    s32 kind;
    f32 speed;

    if (Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 2:
            Fighter_StepMotionTo(fighter, 3, 0);
            break;
        case 3:
            Fighter_StepMotionLoop(fighter, 0);
            if ((CharaInfo_GetFlags30(fighter) & 0x1000) && Fighter_IsBit(fighter, 0, 2) &&
                !Fighter_IsBit(fighter, 0, 0x100)) {
                func_001F9DF8(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x1A4);
            }
            break;
        case 0x1A4:
            Fighter_StepMotionLoop(fighter, 0);
            if (Fighter_IsBit(fighter, 0, 0x104)) {
                func_001F9DF8(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 3);
            }
            break;
    }
    if (Fighter_GetMotion(fighter) != 0x1A4) {
        f32 turn = sinf(Angle_Wrap(
            atan2f(Fighter_GetBody(fighter)->unk20[0], Fighter_GetBody(fighter)->unk20[2]) - fighter->unk150));

        if (*lean < turn) {
            *lean += 0.16666667f;
            if (*lean > turn) {
                *lean = turn;
            }
        } else {
            *lean -= 0.16666667f;
            if (*lean < turn) {
                *lean = turn;
            }
        }
        if (*lean > 0.0f) {
            func_001F9D68(fighter, *lean);
            switch (Fighter_GetMotion(fighter)) {
                case 2:
                    func_001F9D10(fighter, 8);
                    break;
                case 3:
                    func_001F9D10(fighter, 9);
                    break;
            }
        } else {
            func_001F9D68(fighter, -*lean);
            switch (Fighter_GetMotion(fighter)) {
                case 2:
                    func_001F9D10(fighter, 5);
                    break;
                case 3:
                    func_001F9D10(fighter, 6);
                    break;
            }
        }
    }
    kind = Fighter_IsBit(fighter, 0, 2) ? 3 : 2;
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        speed = Move_GetSpeed(fighter, 1);
    } else {
        speed = Move_GetSpeed(fighter, 0);
    }
    Fighter_Turn(fighter, 0, 10, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, kind, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    if (Fighter_GetMotion(fighter) == 0x1A4) {
        func_002166C0(fighter);
    } else {
        Fighter_Fall(fighter);
    }
    Fighter_SetBit(fighter, 9, 0x80000, 1);
    func_0020D7E8(fighter, 20.0f, 50.0f);
    Fighter_SetBit(fighter, 9, 0x40, 1);
    Fighter_SetBit(fighter, 1, 0x400, 1);
    Fighter_SetBit(fighter, 1, 0x10000, 1);
    Fighter_SetBit(fighter, 1, 0x400000, 1);
    if (Fighter_IsBit(fighter, 0, 4)) {
        FighterFx_SetBits(fighter, 0x100000000);
    }
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 7: the state that follows, or -1. */
s32 func_002287F8(Fighter *fighter) {
    s32 wish;
    s32 next;
    s32 mask;

    if (Fighter_GetMotion(fighter) == 0x1A4 && Fighter_GetBody(fighter)->unkDC > 90) {
        func_001F9DF8(fighter, 0.15f);
        if (Fighter_GetGroundDist(fighter) > Side_GetHeight(fighter->side) * 2.0f ||
            (func_00212878() && !(fighter->chara->contact.ground.flags & 0x80))) {
            Fighter_Say(fighter, 0);
            return 0x21;
        }
        return 0xA;
    }
    wish = Fighter_GetAttackWish(fighter, 0x4F);
    if (wish != STATE_NONE) {
        func_001F9DF8(fighter, 0.1f);
        return wish;
    }
    mask = 0x108079F;
    if (Fighter_GetMotion(fighter) != 0x1A4) {
        mask |= 0x20;
        mask |= 0x40;
        mask |= 0x20000;
        mask |= 0x100000;
        mask |= 0x800000;
    }
    mask |= 0x40000;
    mask |= 0x200000;
    mask |= 0x400000;
    mask |= 0x2000000;
    mask |= 0x4000000;
    if (func_00218128(fighter, 3)) {
        mask |= 0x10000;
    }
    next = Fighter_GetWish(fighter, mask);
    if (next != STATE_NONE) {
        func_001F9DF8(fighter, 0.15f);
        return next;
    }
    if (!FighterPad_IsHeld(fighter, 8)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 7 ends. */
void func_002289C8(Fighter *fighter) {
}
