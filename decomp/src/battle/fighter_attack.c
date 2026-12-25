
#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x50 to 0x65, 0x76 to 0x78 and 0x7B to 0x7D: attacks from near, most of them in
 * three motions (it draws back, holds, hits), and attacks in flight. The table at 0x3438E0 has four functions for each
 * state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define CHARGE_SPEED 0.4629629f

/* The motion of a charge that another button ends. */
#define MOTION_CANCEL 0x39

#define KICK_NUM 5

extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

f32 fabsf(f32 x); /* built in */

void func_001F9AC8(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
s32 func_001FA2E0(Fighter *fighter); /* the motion has just begun (guess) */
f32 func_001FA308(Fighter *fighter); /* the picture of the motion */
f32 func_001FA318(Fighter *fighter); /* the same as a part of its length */
f32 func_001FA340(Fighter *fighter); /* its length (guess) */
void func_001FA380(Fighter *fighter, f32 speed);
void func_001FC3B0(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                   s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay, f32 pitch,
                   f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags); /* moves the camera */
void func_001FCD80(Fighter *fighter);
s32 func_00203888(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void func_00206958(Fighter *fighter, u64 bits);
s32 func_00207C08(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 func_00207C30(Fighter *fighter, s32 button); /* held (guess) */
f32 func_00207EE8(s32 side);                     /* the height of the fighter */
u32 *func_00208738(s32 side, s32 idx);
void func_0020FC38(Fighter *fighter, s32 num); /* a sound */
f32 func_00210A98(Fighter *fighter);           /* the angle to the other fighter */
s32 func_00210E18(Fighter *fighter);           /* what the other fighter does */
f32 func_002111E8(f32 angle);                  /* brings it between -pi and pi */
void func_00212A18(Fighter *fighter, f32 power, f32 time);
void func_00212DD8(Fighter *fighter, s32 num);
void func_00215068(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void func_00215550(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void func_00215E30(Fighter *fighter, f32 yaw, f32 pitch);
void func_00215E88(Fighter *fighter, s32 kind, f32 rate);
void func_00216208(Fighter *fighter, f32 to, f32 step);
void func_00216678(Fighter *fighter);
void func_00216770(Fighter *fighter);
void func_00216970(Fighter *fighter);
s32 func_00217490(Fighter *fighter);             /* the state before this one */
s32 func_002174B8(Fighter *fighter);             /* the state that is asked for, or -1 */
void func_002174D8(Fighter *fighter, s32 state); /* asks for a state */
s32 func_00217BD0(Fighter *fighter);             /* whether it stands on something */
void func_00217CB8(Fighter *fighter);            /* turns to the other fighter once */
void func_002182A8(Fighter *fighter);            /* keeps which button is pressed */
void func_002188C8(Fighter *fighter);            /* sets the speed of a charge */
s32 func_0023C710(Fighter *fighter);             /* what it does without a wish (guess) */
s32 func_0023C798(Fighter *fighter, s32 mask);
s32 func_0023D410(Fighter *fighter, s32 idx, s32 arg2); /* the state for one of its blasts (guess) */
s32 func_0023F2D8(Fighter *fighter);
s32 func_0023F420(Fighter *fighter); /* bits of what the character can do (guess) */
s32 func_0023FC98(Fighter *fighter);
f32 func_00240D50(Fighter *fighter, s32 idx); /* a speed */
f32 func_00240E20(Fighter *fighter);          /* an angle */
s32 func_00240EA8(Fighter *fighter, s32 idx); /* ki in each picture (guess) */
f32 func_00240ED8(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 func_00240F18(Fighter *fighter, s32 idx); /* an angle */
s32 func_0025FD60(Chara *chara, s32 mark, s32 arg2, s32 arg3);

/* States 0x50 to 0x55: a charged attack with its own view. Begins one of the six. */
void func_00219908(Fighter *fighter) {
    s32 motion = 0;
    f32 yaw;
    f32 yawWay = 0.0f;
    f32 pitch = 0.0f;
    f32 pitchWay = 0.0f;
    f32 dist = func_00207EE8(fighter->side) * 0.8f;
    f32 distWay = -dist * 0.2f;
    f32 time;

    switch (func_00217488(fighter)) {
        case 0x50:
            motion = 0x62;
            yawWay = 1.1f;
            break;
        case 0x51:
            motion = 0x65;
            yawWay = -1.1f;
            break;
        case 0x52:
            motion = 0x5C;
            pitchWay = 1.1f;
            break;
        case 0x53:
            motion = 0x5F;
            pitchWay = -1.1f;
            break;
        case 0x54:
            motion = 0x56;
            distWay = -dist * 0.8f;
            break;
        case 0x55:
            motion = 0x59;
            distWay = -dist * 0.8f;
            break;
    }
    func_001F9AC8(fighter, motion);
    func_00217CB8(fighter);
    if (func_00211310(fighter, 0, 1)) {
        func_00215068(fighter, 1, 12, TWO_PI, 1.0f);
    }
    func_0020FC38(fighter, 0x2E);
    func_0020FC38(fighter, 0x17);
    func_0020FC38(fighter, 0x26);
    func_00212DD8(fighter, func_0023F2D8(fighter));
    yaw = func_002111E8(func_002112C8(fighter)->unkB4 + PI);
    yaw = func_002111E8(yaw - yawWay);
    time = func_001FA340(fighter) * 0.5f + 15.0f;
    func_001FC3B0(fighter, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, 17, 17, 17, 17,
                  yaw, yawWay, pitch - pitchWay, pitchWay, dist - distWay, distWay, time, 0xC7);
}

/* States 0x50 to 0x55, each picture. Each has three motions: it draws back, holds, hits. */
void func_00219B38(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (func_001FA390(fighter)) {
        case 0x56:
        case 0x59:
        case 0x5C:
        case 0x5F:
        case 0x62:
        case 0x65:
            Fighter_StepMotionTo(fighter, func_001FA390(fighter) + 1, 0);
            func_002113C0(fighter, 9, 0x10000, 1);
            func_002113C0(fighter, 9, 4, 1);
            break;
        case 0x57:
        case 0x5A:
        case 0x5D:
        case 0x60:
        case 0x63:
        case 0x66:
            if (Fighter_StepMotionTo(fighter, func_001FA390(fighter) + 1, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            }
            fighter->unk9B0 = func_001FA318(fighter);
            func_00206958(fighter, 0x40000);
            func_002113C0(fighter, 9, 0x10000, 1);
            func_002113C0(fighter, 9, 4, 1);
            break;
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                func_001FCD80(fighter);
            }
            speed = 0.0f;
            frame = func_001FA308(fighter) - 15.0f;
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_00206958(fighter, 0x40000);
            }
            break;
    }
    if (!func_00211310(fighter, 5, 4)) {
        speed = 0.0f;
    }
    func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, speed, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 15, 0x40, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* States 0x50 to 0x55: the state that follows, or -1. */
s32 func_00219D68(Fighter *fighter) {
    switch (func_001FA390(fighter)) {
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            if (func_00211310(fighter, 4, 2) && func_00210E18(fighter) == 0x99) {
                if ((func_0023F420(fighter) & 0x80) && func_00207C08(fighter, 3)) {
                    func_002174D8(fighter, 0x10);
                }
                if (!func_00207C30(fighter, 7)) {
                    func_00207C08(fighter, 2);
                    if ((func_0023F420(fighter) & 0x10) && func_00207C08(fighter, 1)) {
                        func_002174D8(fighter, 0x70);
                    }
                }
                if (Fighter_IsMotionAtRate(fighter, 0.6f)) {
                    switch (func_002174B8(fighter)) {
                        case 0x10:
                        case 0x70:
                        case 0x8D:
                            func_001F9DF8(fighter, 0.15f);
                            return func_002174B8(fighter);
                    }
                }
            }
            if (func_00211310(fighter, 2, 1)) {
                func_001F9DF8(fighter, 0.15f);
                return func_0023C710(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* States 0x50 to 0x55 end: counts what follows. */
void func_00219F18(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->unk9A0++;
            break;
        case 0x70:
            fighter->unk9A8++;
            break;
    }
}

/* State 0x56: a charged attack; after the state 0x1B it is already drawn back. */
void func_00219F58(Fighter *fighter) {
    if (func_00217490(fighter) == 0x1B) {
        func_001F9AC8(fighter, 0x4E);
    } else {
        func_001F9AC8(fighter, 0x4D);
    }
    func_00217CB8(fighter);
    func_0020FC38(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* State 0x56, each picture. */
void func_00219FC8(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (func_001FA390(fighter)) {
        case 0x4D:
            func_002188C8(fighter);
            Fighter_StepMotionTo(fighter, 0x4E, 0);
            break;
        case 0x4E:
            func_002188C8(fighter);
            if (Fighter_StepMotionTo(fighter, 0x4F, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!func_00207C30(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x4F);
                }
                if (func_00207C08(fighter, 3) || func_00207C08(fighter, 2) || func_00207C08(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    func_002182A8(fighter);
                    func_0020FC38(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->unk9B0 = func_001FA318(fighter);
            func_00206958(fighter, 0x40000);
            break;
        case 0x4F:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                func_00212DD8(fighter, func_0023F2D8(fighter));
            }
            speed = 0.0f;
            frame = func_001FA308(fighter) - 15.0f;
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_00206958(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            func_002113C0(fighter, 5, 0x800, 1);
            break;
    }
    if (!func_00211310(fighter, 5, 4)) {
        speed = 0.0f;
    }
    func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, speed, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 15, 0x40, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* State 0x56: the state that follows, or -1. */
s32 func_0021A2A8(Fighter *fighter) {
    if (func_00211310(fighter, 4, 2)) {
        f32 rate = func_001FA318(fighter);

        if (func_00210E18(fighter) == 0x95 && func_00207C08(fighter, 3)) {
            func_002174D8(fighter, 0xB);
        }
        if (rate > 0.5f && rate < 0.8f && func_002174B8(fighter) != STATE_NONE) {
            return func_002174B8(fighter);
        }
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_001FA390(fighter) == MOTION_CANCEL && fighter->unk9C0 >= 0) {
            s32 next = func_0023C798(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* State 0x56 ends. */
void func_0021A3E0(Fighter *fighter) {
}

/* States 0x57 and 0x58: another charged attack. */
void func_0021A3E8(Fighter *fighter) {
    if (func_00217490(fighter) == 0x1B) {
        func_001F9AC8(fighter, 0x51);
    } else {
        func_001F9AC8(fighter, 0x50);
    }
    func_0020FC38(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* States 0x57 and 0x58, each picture. */
void func_0021A450(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (func_001FA390(fighter)) {
        case 0x50:
            func_002188C8(fighter);
            Fighter_StepMotionTo(fighter, 0x51, 0);
            break;
        case 0x51:
            func_002188C8(fighter);
            if (Fighter_StepMotionTo(fighter, 0x52, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!func_00207C30(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x52);
                }
                if (func_00207C08(fighter, 3) || func_00207C08(fighter, 2) || func_00207C08(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    func_002182A8(fighter);
                    func_0020FC38(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->unk9B0 = func_001FA318(fighter);
            func_00206958(fighter, 0x40000);
            break;
        case 0x52:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                func_00212DD8(fighter, func_0023F2D8(fighter));
            }
            speed = 0.0f;
            frame = func_001FA308(fighter) - 15.0f;
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_00206958(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            func_002113C0(fighter, 5, 0x800, 1);
            break;
    }
    if (!func_00211310(fighter, 5, 4)) {
        speed = 0.0f;
    }
    func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, speed, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 15, 0x40, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* States 0x57 and 0x58: the state that follows, or -1. */
s32 func_0021A730(Fighter *fighter) {
    if (func_00211310(fighter, 4, 2)) {
        if (func_00210E18(fighter) == 0x96) {
            if ((func_0023F420(fighter) & 0x2000) && func_00207C08(fighter, 1) && !func_00207C30(fighter, 8)) {
                func_002174D8(fighter, 0x78);
            }
            if (func_00207C08(fighter, 0)) {
                func_002174D8(fighter, 0x49);
            }
        }
        if (func_001FA318(fighter) > 0.5f && func_002174B8(fighter) != STATE_NONE) {
            return func_002174B8(fighter);
        }
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_001FA390(fighter) == MOTION_CANCEL && fighter->unk9C0 >= 0) {
            s32 next = func_0023C798(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0x57 and 0x58 end. */
void func_0021A880(Fighter *fighter) {
}

/* State 0x59: five kicks in a row (guess), one each time. */
void func_0021A888(Fighter *fighter) {
    s32 motion = 0x48;

    if (func_00217490(fighter) != 0x59) {
        fighter->unk99C = 0;
    }
    if (fighter->unk99C < 0) {
        fighter->unk99C = 0;
    }
    if (fighter->unk99C >= KICK_NUM) {
        fighter->unk99C = KICK_NUM - 1;
    }
    switch (fighter->unk99C) {
        case 0:
            motion = 0x48;
            break;
        case 1:
            motion = 0x49;
            break;
        case 2:
            motion = 0x4A;
            break;
        case 3:
            motion = 0x4B;
            break;
        case 4:
            motion = 0x4C;
            break;
    }
    func_001F9AC8(fighter, motion);
    fighter->unk99C++;
    func_00217CB8(fighter);
    fighter->unk1454++;
}

/* State 0x59, each picture. */
void func_0021A958(Fighter *fighter) {
    switch (func_001FA390(fighter)) {
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
            func_001FA380(fighter, 2.0f);
            if (func_002174B8(fighter) == STATE_NONE) {
                if (Fighter_StepMotionTo(fighter, func_00211310(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    func_001F9DF8(fighter, 0.3f);
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            break;
        case 0x4C:
            Fighter_StepMotion(fighter, 0);
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 1);
            break;
    }
    func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, 0.0f, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 1, 0x800000, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* State 0x59: the state that follows, or -1. */
s32 func_0021AAE0(Fighter *fighter) {
    if (func_00207C08(fighter, 0)) {
        func_002174D8(fighter, 0x59);
    }
    if (func_00207C08(fighter, 1)) {
        func_002174D8(fighter, 0x5A);
    }
    switch (func_001FA390(fighter)) {
        default:
            if (func_00211310(fighter, 2, 1) && func_002174B8(fighter) != STATE_NONE) {
                func_001F9DF8(fighter, 0.1f);
                return func_002174B8(fighter);
            }
            break;
        case 0x4C:
            if (func_00211310(fighter, 2, 1)) {
                func_001F9DF8(fighter, 0.15f);
                return func_0023C710(fighter);
            }
            break;
        case 0:
        case 0x32:
            if (func_002174B8(fighter) != STATE_NONE) {
                func_001F9DF8(fighter, 0.1f);
                return func_002174B8(fighter);
            }
            if (!func_00211310(fighter, 2, 0x200)) {
                func_001F9DF8(fighter, 0.15f);
                return func_0023C710(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x59 ends. */
void func_0021AC60(Fighter *fighter) {
}

/* State 0x5A: the attack that ends the row (guess). */
void func_0021AC68(Fighter *fighter) {
    func_001F9AC8(fighter, 0x5F);
    func_00217CB8(fighter);
    fighter->unk1454++;
}

/* State 0x5A, each picture. */
void func_0021ACA8(Fighter *fighter) {
    switch (func_001FA390(fighter)) {
        case 0x5F:
            Fighter_StepMotionTo(fighter, 0x61, 0);
            break;
        case 0x61:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                func_00212DD8(fighter, func_0023F2D8(fighter));
            }
            break;
    }
    func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, 0.0f, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 1, 0x800000, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* State 0x5A: the state that follows, or -1. */
s32 func_0021ADD8(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x61)) {
        func_001F9DF8(fighter, 0.15f);
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* State 0x5A ends. */
void func_0021AE30(Fighter *fighter) {
}

/* States 0x5B to 0x5D, 0x76, 0x77, 0x7B to 0x7D: hits without a charge, in a row or on their own. */
void func_0021AE38(Fighter *fighter) {
    s32 motion = 0x5F;

    switch (func_00217488(fighter)) {
        case 0x5B:
            motion = 0x5F;
            break;
        case 0x5C:
            motion = 0x5C;
            break;
        case 0x76:
            motion = 0x5E;
            break;
        case 0x77:
            motion = 0x61;
            break;
        case 0x7B:
            motion = 0x65;
            break;
        case 0x7C:
            motion = 0x62;
            break;
        case 0x5D:
        case 0x7D:
            motion = 0x59;
            break;
    }
    func_001F9AC8(fighter, motion);
    func_00217CB8(fighter);
    func_002112C8(fighter)->unkC0 = 7.4074065f;
}

/* The same states, each picture. */
void func_0021AEE0(Fighter *fighter) {
    s32 isFirst = 0;

    switch (func_001FA390(fighter)) {
        case 0x56:
        case 0x59:
        case 0x5C:
        case 0x5F:
        case 0x62:
        case 0x65:
            isFirst = 1;
            Fighter_StepMotionTo(fighter, func_001FA390(fighter) + 2, 0);
            break;
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                func_00212DD8(fighter, func_0023F2D8(fighter));
            }
            break;
    }
    if (isFirst) {
        func_00215068(fighter, 1, 12, QUARTER_PI, 0.5f);
    } else {
        func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    }
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, 0.0f, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* The same states: the state that follows, or -1. */
s32 func_0021B048(Fighter *fighter) {
    switch (func_00217488(fighter)) {
        case 0x5D:
            if (func_00211310(fighter, 0, 0x800) && func_00210E18(fighter) == 0x99 && func_00207C30(fighter, 7) &&
                func_00207C08(fighter, 1) && !func_00202E80(fighter)->unk2C) {
                s32 idx = -1;

                switch (func_0023FC98(fighter)) {
                    case 1:
                        idx = 2;
                        break;
                    case 2:
                        idx = 3;
                        break;
                }
                if (idx >= 0 && func_00208738(fighter->side, idx)) {
                    s32 next = func_0023D410(fighter, idx, 1);

                    if (next != STATE_NONE) {
                        func_001F9DF8(fighter, 0.15f);
                        func_002113C0(fighter, 7, 0x20000, 1);
                        return next;
                    }
                }
            }
            break;
        case 0x76:
            if (func_00211310(fighter, 4, 2)) {
                if (func_00207C08(fighter, 0)) {
                    func_002174D8(fighter, 0x77);
                }
                if (func_001FA318(fighter) > 0.4f && func_001FA318(fighter) < 0.7f &&
                    func_002174B8(fighter) != STATE_NONE) {
                    func_001F9DF8(fighter, 0.1f);
                    return func_002174B8(fighter);
                }
            }
            break;
        case 0x7B:
            if (func_00211310(fighter, 4, 2)) {
                if (func_00207C08(fighter, 1)) {
                    func_002174D8(fighter, 0x7C);
                }
                if (func_001FA318(fighter) > 0.4f && func_002174B8(fighter) != STATE_NONE) {
                    func_001F9DF8(fighter, 0.15f);
                    return func_002174B8(fighter);
                }
            }
            break;
        case 0x7C:
            if (func_00211310(fighter, 4, 2)) {
                if (func_00207C08(fighter, 0)) {
                    func_002174D8(fighter, 0x7D);
                }
                if (func_001FA318(fighter) > 0.4f && func_002174B8(fighter) != STATE_NONE) {
                    func_001F9DF8(fighter, 0.15f);
                    return func_002174B8(fighter);
                }
            }
            break;
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_00217488(fighter) == 0x5D) {
            func_00202E80(fighter)->unk1C = 0;
            *(s32 *)&fighter->unkA30[0][1] = 60;
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* The same states end. */
void func_0021B3C0(Fighter *fighter) {
}

/* State 0x78: a hit after the states 0x57 and 0x58. */
void func_0021B3C8(Fighter *fighter) {
    func_001F9AC8(fighter, 0x53);
    func_00217CB8(fighter);
    func_002112C8(fighter)->unkC0 = 4.6296296f;
}

/* State 0x78, each picture. */
void func_0021B408(Fighter *fighter) {
    switch (func_001FA390(fighter)) {
        case 0x53:
            Fighter_StepMotionTo(fighter, 0x55, 0);
            break;
        case 0x55:
            Fighter_StepMotion(fighter, 0);
            if (func_001FA2E0(fighter)) {
                func_00212DD8(fighter, func_0023F2D8(fighter));
            }
            break;
    }
    func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, 0.0f, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* State 0x78: the state that follows, or -1. */
s32 func_0021B520(Fighter *fighter) {
    if ((func_0023F420(fighter) & 0x2000) && func_00211310(fighter, 4, 2)) {
        if (func_00207C08(fighter, 1)) {
            func_002174D8(fighter, 0x79);
        }
        if (Fighter_IsMotionAtRate(fighter, 0.4f) && func_002174B8(fighter) != STATE_NONE) {
            return func_002174B8(fighter);
        }
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* State 0x78 ends. */
void func_0021B600(Fighter *fighter) {
}

/* States 0x5E to 0x62: an attack in flight that is charged and takes ki. Begins one of the five. */
void func_0021B608(Fighter *fighter) {
    s32 motion = 0x68;

    switch (func_00217488(fighter)) {
        case 0x5E:
            motion = 0x71;
            break;
        case 0x5F:
            motion = 0x74;
            break;
        case 0x60:
            motion = 0x6B;
            break;
        case 0x61:
            motion = 0x6E;
            break;
        case 0x62:
            motion = 0x68;
            break;
    }
    func_001F9AC8(fighter, motion);
    func_002113C0(fighter, 0, 2, 1);
    func_0020FC38(fighter, 0x2E);
}

/* States 0x5E to 0x62, each picture. Each has three motions: it draws back, flies, hits. */
void func_0021B6A0(Fighter *fighter) {
    s32 isAimed = 1;
    f32 speed = func_00240D50(fighter, 6);
    f32 flight = speed;
    s32 cost = func_00240EA8(fighter, 0) * 2;
    f32 step = 10000.0f;
    f32 frame;

    switch (func_001FA390(fighter)) {
        case 0x68:
        case 0x6B:
        case 0x6E:
        case 0x71:
        case 0x74:
            Fighter_StepMotionTo(fighter, func_001FA390(fighter) + 1, 0);
            func_00206958(fighter, 8);
            func_00206958(fighter, 0x400);
            func_00212A18(fighter, 0.7f, 0.1f);
            func_00203888(fighter, cost, 0);
            func_002113C0(fighter, 7, 0x80000, 1);
            break;
        case 0x69:
        case 0x6C:
        case 0x6F:
        case 0x72:
        case 0x75:
            if (Fighter_StepMotionTo(fighter, func_001FA390(fighter) + 1, 0)) {
                func_00212A18(fighter, 1.0f, 0.3f);
            } else if (!func_00207C30(fighter, 0)) {
                Fighter_SetNextMotion(fighter, func_001FA390(fighter) + 1);
            } else if (!func_00211310(fighter, 0, 1)) {
                Fighter_SetNextMotion(fighter, func_001FA390(fighter) + 1);
            }
            fighter->unk9B0 = func_001FA318(fighter);
            func_00206958(fighter, 0x40000);
            func_00206958(fighter, 8);
            func_00206958(fighter, 0x400);
            func_00212A18(fighter, 0.7f, 0.1f);
            func_00203888(fighter, cost, 0);
            func_002113C0(fighter, 7, 0x80000, 1);
            break;
        case 0x6A:
        case 0x6D:
        case 0x70:
        case 0x73:
        case 0x76:
            Fighter_StepMotion(fighter, 0);
            func_001FA380(fighter, 2.0f);
            if (func_00211310(fighter, 4, 2)) {
                speed = 0.0f;
                func_002112C8(fighter)->unkC0 = speed;
            }
            if (func_00211310(fighter, 4, 0xC)) {
                speed = 0.0f;
                isAimed = 0;
                step = GRAVITY;
                if (func_00217BD0(fighter)) {
                    func_002112C8(fighter)->unkC0 = speed;
                }
            }
            frame = func_001FA308(fighter) - 15.0f;
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_00206958(fighter, 0x40000);
            }
            break;
    }
    if (func_00211310(fighter, 0, 1) && isAimed) {
        f32 rate = 1.0f - fighter->unk8CC * 3.0f / 30.0f;

        if (rate < 0.0f) {
            rate = 0.0f;
        }
        func_00215550(fighter, flight, 0.10471975f, 0.10471975f, rate * 0.94247768f, rate * QUARTER_PI, QUARTER_PI,
                      1.0f, 1);
    } else {
        func_00215068(fighter, 5, 13, TWO_PI, 1.0f);
    }
    func_00215E88(fighter, 3, 1.0f);
    func_00216208(fighter, speed, step);
    func_00216678(fighter);
    func_002113C0(fighter, 5, 0x40, 1);
    func_002113C0(fighter, 1, 0x2000, 1);
    func_002113C0(fighter, 15, 0x40, 1);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 13, 8, 1);
    func_00206958(fighter, 0x80000000000);
    func_002113C0(fighter, 1, 0x800000, 1);
}

/* States 0x5E to 0x62: the state that follows, or -1. */
s32 func_0021BAA0(Fighter *fighter) {
    if (func_00211310(fighter, 4, 2)) {
        if (func_00207C08(fighter, 0)) {
            func_002174D8(fighter, 0x49);
        }
        if (fighter->unk9A0 > 0 || func_00211310(fighter, 0, 0x800)) {
            if ((func_0023F420(fighter) & 0x80) && func_00207C08(fighter, 3) && fighter->unk9A0 < fighter->unk9A4) {
                func_002174D8(fighter, 0x10);
            }
            if (!func_00207C30(fighter, 7)) {
                func_00207C08(fighter, 2);
                if ((func_0023F420(fighter) & 0x10) && func_00207C08(fighter, 1) &&
                    fighter->unk9A8 < fighter->unk9AC) {
                    func_002174D8(fighter, 0x70);
                }
            }
        }
        if (Fighter_IsMotionAtRate(fighter, 0.6f)) {
            switch (func_002174B8(fighter)) {
                case 0x10:
                case 0x70:
                    if (func_00210E18(fighter) == 0x99) {
                        func_001F9DF8(fighter, 0.15f);
                        return func_002174B8(fighter);
                    }
                    break;
                case STATE_NONE:
                    break;
                default:
                    func_001F9DF8(fighter, 0.15f);
                    return func_002174B8(fighter);
            }
        }
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* States 0x5E to 0x62 end: counts what follows. */
void func_0021BC98(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->unk9A0++;
            break;
        case 0x70:
            fighter->unk9A8++;
            break;
    }
}

/* State 0x63: a charged attack in flight. */
void func_0021BCD8(Fighter *fighter) {
    func_001F9AC8(fighter, 0x77);
    func_002113C0(fighter, 0, 2, 1);
    func_0020FC38(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* State 0x63, each picture. */
void func_0021BD30(Fighter *fighter) {
    s32 isAimed = 1;
    f32 speed;
    f32 flight;
    f32 frame;

    if (func_00211310(fighter, 0, 0x100)) {
        speed = func_00240D50(fighter, 5);
        flight = speed;
    } else {
        speed = func_00240D50(fighter, 4);
        flight = speed;
    }
    switch (func_001FA390(fighter)) {
        case 0x77:
            Fighter_StepMotionTo(fighter, 0x78, 0);
            func_00206958(fighter, 0x1000);
            break;
        case 0x78:
            if (Fighter_StepMotionTo(fighter, 0x79, 0)) {
                func_0020FC38(fighter, 0x2F);
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!func_00207C30(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, 0x79);
                }
                if (func_00207C08(fighter, 3) || func_00207C08(fighter, 2) || func_00207C08(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    func_002182A8(fighter);
                    func_0020FC38(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->unk9B0 = func_001FA318(fighter);
            func_00206958(fighter, 0x40000);
            func_00206958(fighter, 0x1000);
            break;
        case 0x79:
            Fighter_StepMotion(fighter, 0);
            if (func_00211310(fighter, 4, 2)) {
                speed = 0.0f;
                func_002112C8(fighter)->unkC0 = speed;
            } else if (func_00211310(fighter, 4, 0xC)) {
                speed = 0.0f;
                isAimed = 0;
                if (func_00217BD0(fighter)) {
                    func_002112C8(fighter)->unkC0 = speed;
                }
            } else {
                func_00206958(fighter, 0x1000);
            }
            frame = func_001FA308(fighter) - 15.0f;
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_00206958(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            func_002113C0(fighter, 5, 0x800, 1);
            if (func_00217BD0(fighter)) {
                func_002112C8(fighter)->unkC0 = speed;
            }
            break;
    }
    if (isAimed) {
        if (func_00211310(fighter, 0, 1)) {
            f32 yawStep = func_00240ED8(fighter, 0);
            f32 yawMax = func_00240F18(fighter, 0);

            func_00215550(fighter, flight, yawStep, 0.0f, yawMax, 0.0f, QUARTER_PI, 0.3f, 1);
        } else {
            func_00215068(fighter, 5, 12, QUARTER_PI, 0.3f);
        }
    } else {
        func_00215068(fighter, 5, 13, QUARTER_PI, 0.3f);
    }
    func_00215E88(fighter, 3, 0.3f);
    func_00216208(fighter, speed, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 15, 0x40, 1);
    func_00206958(fighter, 0x80000000000);
    func_002113C0(fighter, 1, 0x800000, 1);
}

/* State 0x63: the state that follows, or -1. */
s32 func_0021C100(Fighter *fighter) {
    if (func_00211310(fighter, 4, 2)) {
        if (func_00207C08(fighter, 0)) {
            func_002174D8(fighter, 0x49);
        }
        if ((func_0023F420(fighter) & 0x10000) && func_00207C08(fighter, 1)) {
            func_002174D8(fighter, 0x76);
        }
        switch (func_002174B8(fighter)) {
            case STATE_NONE:
                break;
            case 0x76:
                if (func_001FA318(fighter) > 0.4f && func_001FA318(fighter) < 0.7f) {
                    func_001F9DF8(fighter, 0.1f);
                    return func_002174B8(fighter);
                }
                break;
            default:
                if (func_001FA318(fighter) > 0.6f) {
                    func_001F9DF8(fighter, 0.1f);
                    return func_002174B8(fighter);
                }
                break;
        }
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        if (func_001FA390(fighter) == MOTION_CANCEL && fighter->unk9C0 >= 0) {
            s32 next = func_0023C798(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* State 0x63 ends. */
void func_0021C2A0(Fighter *fighter) {
}

/* State 0x64: the hit of that attack without its charge. */
void func_0021C2A8(Fighter *fighter) {
    func_001F9AC8(fighter, 0x79);
    func_00217CB8(fighter);
    func_002113C0(fighter, 0, 2, 1);
}

/* State 0x64, each picture. */
void func_0021C2E8(Fighter *fighter) {
    if (func_001FA390(fighter) == 0x79) {
        Fighter_StepMotion(fighter, 0);
        if (func_00217BD0(fighter)) {
            func_002112C8(fighter)->unkC0 = 0.0f;
        }
        if (func_00211310(fighter, 4, 0x80)) {
            func_002112C8(fighter)->unkC0 = 0.0f;
        }
    }
    func_00215068(fighter, 5, 13, QUARTER_PI, 0.3f);
    func_00215E88(fighter, 3, 0.3f);
    func_00216208(fighter, 0.0f, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
}

/* State 0x64: the state that follows, or -1. */
s32 func_0021C3C0(Fighter *fighter) {
    if (func_00211310(fighter, 4, 2)) {
        if (func_00207C08(fighter, 0)) {
            func_002174D8(fighter, 0x49);
        }
        if (Fighter_IsMotionAtRate(fighter, 0.6f) && func_002174B8(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.1f);
            return func_002174B8(fighter);
        }
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* State 0x64 ends. */
void func_0021C4A0(Fighter *fighter) {
}

/* State 0x65: a charged attack that jumps at the other fighter (guess), if that one is in front of it. */
void func_0021C4A8(Fighter *fighter) {
    func_001F9AC8(fighter, 0x7A);
    func_002113C0(fighter, 0, 2, 0);
    func_0020FC38(fighter, 0x2E);
    if (func_00211310(fighter, 0, 1)) {
        f32 angle = fabsf(func_00210A98(fighter));

        if (angle < func_00240E20(fighter)) {
            func_00215068(fighter, 1, 9, TWO_PI, 0.0f);
            if (func_002112C8(fighter)->unkB0 < -1.4137166f) {
                func_002112C8(fighter)->unkB0 = -1.4137166f;
            }
            if (func_002112C8(fighter)->unkB0 > -0.47123884f) {
                func_002112C8(fighter)->unkB0 = -0.47123884f;
            }
            fighter->unk8DC |= 1;
        } else {
            func_00215E30(fighter, func_002112C8(fighter)->unkB4, -0.62831846f);
        }
    } else {
        func_00215E30(fighter, func_002112C8(fighter)->unkB4, -0.62831846f);
    }
}

/* State 0x65, each picture. */
void func_0021C5F8(Fighter *fighter) {
    s32 isAimed = 1;
    s32 isHit = 0;
    f32 speed = func_00240D50(fighter, 4);
    f32 frame;

    switch (func_001FA390(fighter)) {
        case 0x7A:
            Fighter_StepMotionTo(fighter, 0x7B, 0);
            break;
        case 0x7B:
            if (Fighter_StepMotionTo(fighter, 0x7C, 0)) {
                func_0020FC38(fighter, 0x2F);
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!func_00207C30(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, 0x7C);
                }
                if (func_00207C08(fighter, 3) || func_00207C08(fighter, 2) || func_00207C08(fighter, 1)) {
                    fighter->unk8DC |= 2;
                    func_0020FC38(fighter, 0x1F);
                }
            }
            fighter->unk9B0 = func_001FA318(fighter);
            func_00206958(fighter, 0x40000);
            break;
        case 0x7C:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            isHit = 1;
            if (func_00211310(fighter, 4, 2)) {
                func_002112C8(fighter)->unkC0 = speed;
            }
            if (func_00211310(fighter, 4, 0xC)) {
                isAimed = 0;
                if (func_00217BD0(fighter)) {
                    func_002112C8(fighter)->unkC0 = speed;
                }
            }
            frame = func_001FA308(fighter) - 15.0f;
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_00206958(fighter, 0x40000);
            }
            break;
    }
    if ((fighter->unk8DC & 1) && isAimed) {
        func_00215068(fighter, 1, 13, QUARTER_PI, 0.3f);
    } else {
        func_00215068(fighter, 5, 13, QUARTER_PI, 0.3f);
    }
    func_00215E88(fighter, 3, 0.3f);
    func_00216208(fighter, speed, GRAVITY);
    if (isHit && !func_00211310(fighter, 0, 2)) {
        func_00216770(fighter);
    } else {
        func_00216970(fighter);
    }
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 15, 0x40, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* State 0x65: the state that follows, or -1. */
s32 func_0021C938(Fighter *fighter) {
    if (fighter->unk8DC & 2) {
        func_001F9DF8(fighter, 0.15f);
        return 0xA;
    }
    if ((func_0023F420(fighter) & 0x80000) && func_001FA390(fighter) == 0x7C) {
        if (func_00207C08(fighter, 1)) {
            func_002174D8(fighter, 0x57);
        }
        if (func_00211310(fighter, 0, 4) && func_002174B8(fighter) != STATE_NONE && func_001FA318(fighter) > 0.4f) {
            func_001F9DF8(fighter, 0.1f);
            func_002112C8(fighter)->unkC0 = 4.6296296f;
            return func_002174B8(fighter);
        }
    }
    if (func_00211310(fighter, 4, 2)) {
        if (func_00207C08(fighter, 0)) {
            func_002174D8(fighter, 0x49);
        }
        if (func_001FA318(fighter) > 0.6f && func_002174B8(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.1f);
            return func_002174B8(fighter);
        }
    }
    if (func_00211310(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return func_0023C710(fighter);
    }
    return STATE_NONE;
}

/* State 0x65 ends. */
void func_0021CAE8(Fighter *fighter) {
}
