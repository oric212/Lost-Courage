
#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/effect.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/* The states of a fighter: helpers, and the first of them, 0x49 to 0x4F (the hits in a row and the charged ones).
   A table at 0x3438E0 has four functions for each: it begins, each picture, which one follows (or -1), it ends. */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539815f
#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define GRAVITY_HALF 0.46296293f
#define FALL_MAX 7.407407f
#define FAR_AWAY 1000000.0f
#define NODE_BODY 17
#define STATE_NONE -1
#define LIMIT(value, low, high) \
    if (value < low) {          \
        value = low;            \
    }                           \
    if (high < value) {         \
        value = high;           \
    }

f32 fabsf(f32 x); /* built in */

void func_001F9AC8(Fighter *fighter, s32 motion); /* starts a motion */
void func_001F9D10(Fighter *fighter, s32 motion);
void func_001F9D68(Fighter *fighter, f32 arg1);
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 func_001FA2E0(Fighter *fighter); /* the motion has just begun (guess) */
f32 func_001FA308(Fighter *fighter); /* the picture of the motion */
f32 func_001FA318(Fighter *fighter); /* the same as a part of its length */
void func_001FA360(Fighter *fighter, f32 speed);
void func_00206958(Fighter *fighter, u64 bits);
s32 func_00207C08(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 func_00207C30(Fighter *fighter, s32 button); /* held (guess) */
f32 func_00207E80(Fighter *fighter);
f32 func_00207E88(Fighter *fighter);
f32 func_00207EE8(s32 side); /* the height of the fighter */
f32 func_002086B0(s32 side); /* guess: radius of the fighter */
void func_00208DE8(s32 side, f32 *pos, s32 node);
s32 func_0020A700(s32 side);
void func_0020FC38(Fighter *fighter, s32 num); /* a sound */
void func_00210920(Fighter *fighter, f32 *way); /* to the other fighter */
void func_002109C8(Fighter *fighter, f32 *move); /* of the other fighter */
f32 func_00210A20(Fighter *fighter); /* how far away the other one is */
f32 func_00210A48(Fighter *fighter); /* the same without the height */
f32 func_00210A98(Fighter *fighter); /* the angle to the other fighter */
f32 func_00210C40(Fighter *fighter);
f32 func_00210D10(Fighter *fighter); /* guess: radius of the other fighter */
f32 func_00210D50(Fighter *fighter); /* size of the other fighter */
s32 func_00210D98(Fighter *fighter); /* flags of the other fighter's motion (guess) */
s32 func_00210E18(Fighter *fighter); /* what the other fighter does */
void func_00210F30(Fighter *fighter, f32 *pos, s32 node); /* of the other fighter */
f32 func_002111E8(f32 angle); /* brings it between -pi and pi */
void func_00211418(Fighter *fighter, s32 bits);
void func_00212A18(Fighter *fighter, f32 power, f32 time);
void func_00212DD8(Fighter *fighter, s32 arg1);
void func_00215068(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void func_00215E88(Fighter *fighter, s32 kind, f32 rate);
void func_00216208(Fighter *fighter, f32 to, f32 step);
void func_00216678(Fighter *fighter);
s32 func_0023BDA8(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 func_0023C710(Fighter *fighter);           /* what it does without a wish (guess) */
s32 func_0023C798(Fighter *fighter, s32 mask);
s32 func_0023E520(Fighter *fighter); /* number of its attack, or -1 */
f32 func_0023F048(Fighter *fighter);
s32 func_0023F2D8(Fighter *fighter);
s32 func_0023F410(Fighter *fighter);
s32 func_0023F420(Fighter *fighter);
f32 func_0023F5E0(Fighter *fighter);
f32 func_0023F6A8(Fighter *fighter);
f32 func_0023F770(Fighter *fighter);
s32 func_0023F830(Fighter *fighter);
s32 func_0023F908(Fighter *fighter); /* how many blasts it may have (guess) */
s32 func_0023F918(Fighter *fighter, s32 idx);
f32 func_0023FCA8(Fighter *fighter);
f32 func_0023FCB8(Fighter *fighter);
s32 func_0025FD60(Chara *chara, s32 mark, s32 arg2, s32 arg3);
f32 func_0029DFD0(f32 *v); /* length */
f32 func_0030D610(f32 x); /* arc sine */
s32 func_002174B8(Fighter *fighter); /* the state that is asked for, or -1 */
void func_002174D8(Fighter *fighter, s32 state); /* asks for one */

/* Where the stick points to in the stage. */
f32 func_002175B0(Fighter *fighter) {
    if (!func_00207C30(fighter, 8)) {
        return 0.0f;
    }
    return func_002111E8(atan2f(func_00207E80(fighter), -func_00207E88(fighter)) + fighter->unk150);
}

/* The speed of a jump that reaches this height. */
f32 func_00217630(f32 height) {
    f32 speed = 0.0f;

    for (;;) {
        height -= speed;
        speed += GRAVITY_HALF;
        if (height < 0.0f) {
            speed += (1.0f - -height / speed) * GRAVITY_HALF - GRAVITY_HALF;
            return -speed;
        }
    }
}

/* The speed of a fall that ends this far below, on top of another speed. */
f32 func_00217690(f32 height, f32 speed) {
    f32 fall = 0.0f;

    for (;;) {
        if (height > 0.0f) {
            height -= fall;
            fall += GRAVITY;
            if (height < 0.0f) {
                fall += (1.0f - -height / fall) * GRAVITY - GRAVITY;
                break;
            }
        } else {
            height -= fall;
            fall -= GRAVITY;
            if (height > 0.0f) {
                fall -= (1.0f - -height / fall) * GRAVITY - GRAVITY;
                break;
            }
        }
    }
    fall += speed;
    if (fall > FALL_MAX) {
        fall = FALL_MAX;
    }
    if (fall < -FALL_MAX) {
        fall = -FALL_MAX;
    }
    return fall;
}

/* Bends the body up or down to the other fighter: mixes in one of two motions. */
void func_002177A8(Fighter *fighter, s32 motionDown, s32 motionUp, u8 isNew) {
    f32 rate;

    if (!func_00211310(fighter, 0, 1)) {
        func_002112C8(fighter)->unkD8 = 0.0f;
        return;
    }
    if (isNew) {
        VuVec pos;
        VuVec otherPos;
        VuVec dir;
        f32 len;

        func_00208DE8(fighter->side, pos, NODE_BODY);
        func_00210F30(fighter, otherPos, NODE_BODY);
        sceVu0SubVector(dir, otherPos, pos);
        len = func_0029DFD0(dir);
        if (len > 0.0001f) {
            sceVu0ScaleVector(dir, dir, 1.0f / len);
        }
        LIMIT(dir[1], -1.0f, 1.0f);
        func_002112C8(fighter)->unkD8 = -func_0030D610(dir[1]);
        if (func_0020A700(fighter->side)) {
            fighter->unkA30[1][3] += (fighter->unkA30[1][1] - fighter->unkA30[1][3]) * 0.2f;
            func_002112C8(fighter)->unkD8 += fighter->unkA30[1][3];
        }
    }
    rate = func_002112C8(fighter)->unkD8 / QUARTER_PI;
    LIMIT(rate, -1.0f, 1.0f);
    if (rate < 0.0f) {
        func_001F9D68(fighter, -rate);
        func_001F9D10(fighter, motionUp);
    } else {
        func_001F9D68(fighter, rate);
        func_001F9D10(fighter, motionDown);
    }
}

/* Widens the field in which it sees the other fighter; whether the angle has just come to `angle` (guess). */
s32 func_002179A8(Fighter *fighter, f32 angle) {
    s32 isSlow = (func_00210D98(fighter) >> 7) & 1;
    f32 turn = func_0023F5E0(fighter);
    f32 far = func_0023F6A8(fighter);
    f32 old;

    if (isSlow) {
        turn *= 0.6f;
        far *= 0.6f;
    }
    old = fighter->unk101C;
    fighter->unk101C += turn;
    if (fighter->unk101C > PI) {
        fighter->unk101C = PI;
    }
    fighter->unk1020 += far;
    if (fighter->unk1020 > FAR_AWAY) {
        fighter->unk1020 = FAR_AWAY;
    }
    if (old < angle && angle <= fighter->unk101C) {
        return 1;
    }
    return 0;
}

/* Whether the other fighter is in that field. */
s32 func_00217A78(Fighter *fighter) {
    s32 isSeen = 0;
    s32 isSlow = (func_00210D98(fighter) >> 7) & 1;
    s32 isHidden = func_00211310(fighter, 10, 0x100);
    s32 isKeen = func_0023F830(fighter);
    s32 isOff = func_00211310(fighter, 0, 0x400);
    f32 dist = func_00210A48(fighter);
    f32 angle = fabsf(func_00210A98(fighter));

    if (angle <= fighter->unk101C) {
        f32 least = func_0023F770(fighter);
        f32 far = fighter->unk1020 * ((1.0f - least) * (1.0f - angle / PI) + least);

        if (dist < far) {
            isSeen = !isOff;
            if (isKeen) {
                if (func_001FA390(fighter) == 0x197) {
                    s32 isNear = isHidden ? isSeen : 1;

                    if (!isSlow) {
                        isSeen = isNear;
                    }
                }
            }
            if (func_00203C58(fighter, 0x100000)) {
                if (func_001FA390(fighter) == 0x197) {
                    isSeen = 1;
                }
            }
        }
    }
    return isSeen;
}

/* Whether it stands on something: the stage or the other fighter. */
s32 func_00217BD0(Fighter *fighter) {
    VuVec way;

    if (fighter->chara->contact.unk4[0] & 3) {
        return 1;
    }
    if (func_00211310(fighter, 4, 0x80)) {
        if (func_00211310(fighter, 4, 0x100)) {
            return 1;
        }
        func_00210920(fighter, way);
        if (way[1] > 0.0f) {
            if (way[1] < func_00210D50(fighter) * 0.5f) {
                return 1;
            }
        } else if (-way[1] < func_00207EE8(fighter->side) * 0.5f) {
            return 1;
        }
    }
    return 0;
}

/* Turns to the other fighter once at the start of a hit, and jumps to its height. */
void func_00217CB8(Fighter *fighter) {
    if (!func_00211310(fighter, 5, 8)) {
        if (func_00211310(fighter, 0, 1)) {
            VuVec way;
            VuVec move;
            f32 speed;

            func_00215068(fighter, 1, 12, TWO_PI, 0.0f);
            func_002113C0(fighter, 0, 2, 1);
            func_00210920(fighter, way);
            func_002109C8(fighter, move);
            speed = func_00217690(way[1] + func_00210C40(fighter), move[1] * 0.5f);
            *(f32 *)func_002112C8(fighter)->unkC4 = speed;
            func_002113C0(fighter, 5, 4, 1);
        }
    }
    func_002113C0(fighter, 5, 2, 1);
    func_002113C0(fighter, 5, 8, 1);
}

/* The motion of a fighter that does nothing. */
s32 func_00217DC0(Fighter *fighter) {
    s32 motion;

    if (func_00211310(fighter, 0, 2)) {
        if (func_0023F410(fighter) & 0x1000) {
            if (func_00211310(fighter, 0, 0x100)) {
                motion = func_00202E80(fighter)->unk29 ? 0x33 : 0x32;
            } else {
                motion = 0x1A4;
            }
        } else {
            motion = func_00202E80(fighter)->unk29 ? 0x33 : 0x32;
        }
    } else {
        motion = func_00202E80(fighter)->unk29 != 0;
    }
    return motion;
}

/* How far the sticks turned since the last picture; the larger of both. */
f32 func_00217E58(Fighter *fighter) {
    f32 most = 0.0f;
    f32 left = 0.0f;
    f32 right = 0.0f;
    VuVec now;
    VuVec old;
    VuVec now2;
    VuVec old2;
    f32 len;
    f32 oldLen;
    f32 len2;
    f32 oldLen2;
    f32 dot;

    now[0] = fighter->unk0[2];
    now[1] = fighter->unk0[3];
    now[2] = 0.0f;
    old[0] = fighter->unk24[2];
    old[1] = fighter->unk24[3];
    old[2] = 0.0f;
    now2[0] = fighter->unk0[4];
    now2[1] = fighter->unk0[5];
    now2[2] = 0.0f;
    old2[0] = fighter->unk24[4];
    old2[1] = fighter->unk24[5];
    old2[2] = 0.0f;
    len = sqrtf(now[0] * now[0] + now[1] * now[1]);
    oldLen = sqrtf(old[0] * old[0] + old[1] * old[1]);
    len2 = sqrtf(now2[0] * now2[0] + now2[1] * now2[1]);
    oldLen2 = sqrtf(old2[0] * old2[0] + old2[1] * old2[1]);
    if (len > 0.5f && oldLen > 0.5f) {
        sceVu0ScaleVector(now, now, 1.0f / len);
        sceVu0ScaleVector(old, old, 1.0f / oldLen);
        dot = sceVu0InnerProduct(now, old);
        if (dot > 0.0f) {
            if (dot > 1.0f) {
                dot = 1.0f;
            }
            left = acosf(dot);
        }
    }
    if (len2 > 0.5f && oldLen2 > 0.5f) {
        sceVu0ScaleVector(now2, now2, 1.0f / len2);
        sceVu0ScaleVector(old2, old2, 1.0f / oldLen2);
        dot = sceVu0InnerProduct(now2, old2);
        if (dot > 0.0f) {
            if (dot > 1.0f) {
                dot = 1.0f;
            }
            right = acosf(dot);
        }
    }
    if (most < left) {
        most = left;
    }
    if (most < right) {
        most = right;
    }
    return most;
}

/* Whether the character has one of nine abilities; only while bit 0x800 is set. */
s32 func_00218128(Fighter *fighter, u32 idx) {
    u32 mask = 0;

    if (!func_00211310(fighter, 0, 0x800)) {
        return 0;
    }
    switch (idx) {
        case 0:
            mask = 0x800000;
            break;
        case 1:
            mask = 0x1000000;
            break;
        case 2:
            mask = 0x2000000;
            break;
        case 3:
            mask = 0x4000000;
            break;
        case 4:
            mask = 0x8000000;
            break;
        case 5:
            mask = 0x10000000;
            break;
        case 6:
            mask = 0x20000000;
            break;
        case 7:
            mask = 0x40000000;
            break;
        case 8:
            mask = 0x80000000;
            break;
    }
    return (func_0023F420(fighter) & mask) != 0;
}

/* Slows a turn down (guess) when the other fighter is nearer than this. */
void func_002181F0(Fighter *fighter, f32 far) {
    if (func_00211310(fighter, 0, 1)) {
        f32 rate = func_00210A20(fighter) - func_002086B0(fighter->side);

        rate -= func_00210D10(fighter);
        rate = rate / far;
        LIMIT(rate, 0.0f, 1.0f);
        func_002112C8(fighter)->unkD4 *= rate;
    }
}

/* Keeps which of the first four buttons is pressed. */
void func_002182A8(Fighter *fighter) {
    if (func_00207C08(fighter, 3)) {
        fighter->unk9C0 = 3;
    }
    if (func_00207C08(fighter, 2)) {
        fighter->unk9C0 = 2;
    }
    if (func_00207C08(fighter, 1)) {
        fighter->unk9C0 = 1;
    }
    if (func_00207C08(fighter, 0)) {
        fighter->unk9C0 = 0;
    }
}

/* Whether the stick points away from where the fighter goes, in the middle of the motion. */
s32 func_00218328(Fighter *fighter) {
    if (func_00207C30(fighter, 8) && !func_00211310(fighter, 1, 1) && Fighter_IsMotionAtRate(fighter, 0.5f)) {
        f32 angle = func_002175B0(fighter);

        angle = func_002111E8(angle - func_002111E8(func_002112C8(fighter)->unkB4 - func_002112C8(fighter)->unkBC));
        if (fabsf(angle) > 1.0f) {
            return 1;
        }
    }
    return 0;
}

/* Whether it comes against the ground or a wall, within this angle.
   Not matching yet: the original tests `isGround ^ 1`, here `isGround` itself (2 instructions). */
#ifdef NON_MATCHING
u8 func_002183F0(Fighter *fighter, u8 isGround, f32 angle) {
    VuVec normal;
    s32 i;

    for (i = 0; i < 2; i++) {
        s32 isTouched = 0;

        switch (i) {
            case 0:
                if (func_00211310(fighter, 0, 4)) {
                    isTouched = 1;
                    sceVu0CopyVector(normal, fighter->chara->contact.ground.normal);
                }
                break;
            case 1:
                if (fighter->chara->contact.unk4[0] & 0x20) {
                    if (!(fighter->chara->contact.unk4[0] & 0x40)) {
                        isTouched = 1;
                        sceVu0CopyVector(normal, fighter->chara->contact.poly.normal);
                    }
                }
                break;
        }
        if (!isTouched) {
            continue;
        }
        if (normal[1] > -0.707f) {
            s32 isWall = !isGround;

            if (!isWall) {
                continue;
            }
        } else {
            if (isGround == 0) {
                continue;
            }
        }
        if (angle == -TWO_PI) {
            return 1;
        }
        if (-sceVu0InnerProduct(normal, func_002112C8(fighter)->unk20) > cosf(angle)) {
            return 1;
        }
    }
    return 0;
}
#else
__asm__(".section .lit4\n"
        ".globl D_00385B2C\nD_00385B2C: .word 0xBF34FDF3\n"
        ".globl D_00385B30\nD_00385B30: .word 0xC0C90FDA\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_act", func_002183F0);
u8 func_002183F0(Fighter *fighter, u8 isGround, f32 angle);
#endif

s32 func_00218540(Fighter *fighter, f32 angle) {
    return func_002183F0(fighter, 1, angle);
}

s32 func_00218560(Fighter *fighter, f32 angle) {
    return func_002183F0(fighter, 0, angle);
}

/* What comes at the fighter within a time: 0: nothing, 1 or 2: a blast, 3: a technique. */
s32 func_00218580(Fighter *fighter, f32 time, f32 bigTime) {
    EffectWork *work = EftHit_GetList();
    f32 best = FAR_AWAY;
    s32 kind = 0;
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];
        VuVec move;
        VuVec way;
        f32 dist;
        f32 speed;
        f32 left;

        if (effect->unk54 == 1) {
            continue;
        }
        sceVu0SubVector(move, effect->pos, effect->prevPos);
        sceVu0SubVector(way, func_002112C8(fighter)->pos, effect->pos);
        if (sceVu0InnerProduct(way, move) < 0.0f) {
            continue;
        }
        dist = func_0029DFD0(way);
        speed = func_0029DFD0(move);
        if (speed < 0.001f) {
            continue;
        }
        left = dist / speed;
        if (effect->type == 0) {
            if (left > time) {
                continue;
            }
        } else {
            if (left > bigTime) {
                continue;
            }
        }
        if (dist < best) {
            best = dist;
            if (effect->type == 0) {
                if (effect->blast == NULL) {
                    kind = 1;
                } else {
                    switch (effect->blast->kind) {
                        case 0:
                        case 4:
                        case 8:
                            kind = 1;
                            break;
                        default:
                            kind = 2;
                            break;
                    }
                }
            } else {
                kind = 3;
            }
        }
    }
    return kind;
}

/* Whether it may throw one more blast. */
s32 func_00218758(Fighter *fighter) {
    s32 num = 0;
    EffectWork *work = EftHit_GetList();
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];

        if (effect->type == 0 && effect->blast != NULL && effect->blast->from == fighter->side &&
            effect->unk54 != 1 && *(s8 *)&effect->isTurnedBack == 0) {
            switch (effect->blast->kind) {
                case 0:
                case 4:
                case 8:
                    break;
                default:
                    num++;
                    break;
            }
        }
    }
    return num < func_0023F908(fighter);
}

s32 func_00218838(Fighter *fighter, u8 isKept) {
    s32 isOn;

    if (func_00211310(fighter, 2, 0x1000)) {
        isOn = 1;
    } else if (func_00211310(fighter, 2, 0x800)) {
        isOn = 0;
    } else if (isKept) {
        isOn = fighter->unkB54;
    } else if (func_001FA3A8(func_001FA390(fighter)) & 0x1000000) {
        isOn = 1;
    } else {
        isOn = 0;
    }
    return isOn;
}

/* The speed of the motion, by how much is left at 0x9B4 (guess). */
void func_002188C8(Fighter *fighter) {
    f32 rate = fighter->unk9B4 / 100000.0f;
    f32 first = func_0023FCA8(fighter);
    f32 last = func_0023FCB8(fighter);

    rate = rate * rate;
    func_001FA360(fighter, ((1.0f - rate) * first + rate * last) * 2.0f);
}

/* State 0x49: hits in a row. Begins the next of them. */
void func_00218948(Fighter *fighter) {
    s32 motion;
    s32 num;

    if (func_00218128(fighter, 4)) {
        if (fighter->unk998 == 4) {
            fighter->unk998 = 5;
        }
        if (fighter->unk998 == 9) {
            fighter->unk998 = 0;
        }
    }
    if (func_00211310(fighter, 5, 0x200)) {
        if (fighter->unk998 < 5) {
            fighter->unk998 = 5;
        }
        func_002113C0(fighter, 5, 0x200, 0);
    }
    num = 10;
    motion = fighter->unk998 + 0x43;
    fighter->unk998++;
    fighter->unk998 %= num;
    func_001F9AC8(fighter, motion);
    func_00217CB8(fighter);
    func_002112C8(fighter)->unkC0 = func_0023F048(fighter);
}

/* State 0x49, each picture. */
void func_00218A38(Fighter *fighter) {
    f32 frame;

    switch (func_001FA390(fighter)) {
        case 0x43:
        case 0x44:
        case 0x45:
        case 0x46:
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
            if (func_002174B8(fighter) == STATE_NONE) {
                if (Fighter_StepMotionTo(fighter, func_00211310(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    func_001F9DF8(fighter, 0.3f);
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            func_002113C0(fighter, 3, 0x40000, 1);
            break;
        case 0x47:
        case 0x4C:
            Fighter_StepMotion(fighter, 0);
            frame = func_001FA308(fighter);
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_002113C0(fighter, 3, 0x40000, 1);
            }
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 1);
            func_002113C0(fighter, 5, 0x800, 1);
            break;
    }
    func_00215068(fighter, 5, 12, QUARTER_PI, 0.5f);
    func_00215E88(fighter, 2, 0.3f);
    func_00216208(fighter, 0.0f, GRAVITY);
    func_00216678(fighter);
    func_002113C0(fighter, 9, 0x200, 1);
    func_002113C0(fighter, 5, 1, 1);
    if (func_00211310(fighter, 0, 0x100)) {
        func_002113C0(fighter, 0, 2, 1);
    }
}

/* State 0x49: the state that follows, or -1. */
s32 func_00218C18(Fighter *fighter) {
    s32 next;

    func_002174D8(fighter, func_0023BDA8(fighter, 0x1A800));
    func_002174D8(fighter, func_0023C798(fighter, 0x4F3));
    if (func_00207C08(fighter, 1) && !func_00207C30(fighter, 8)) {
        s32 num = 5;
        s32 idx = (fighter->unk998 - 1) % num;

        if ((u32)idx < 4) {
            s32 state = STATE_NONE;

            switch (func_0023F918(fighter, idx)) {
                case 0:
                    state = 0x6C;
                    break;
                case 2:
                    state = 0x71;
                    break;
                case 1:
                    state = 0x6A;
                    break;
            }
            if (state >= 0) {
                func_002174D8(fighter, state);
            }
        }
    }
    switch (func_001FA390(fighter)) {
        default:
            if (!func_00211310(fighter, 2, 1)) {
                return STATE_NONE;
            }
            if (func_002174B8(fighter) != STATE_NONE) {
                switch (func_002174B8(fighter)) {
                    case 0x4A:
                    case 0x4B:
                    case 0x4C:
                    case 0x4D:
                    case 0x4E:
                    case 0x4F:
                        fighter->unk147C[0]++;
                        break;
                    case 0x6C:
                        fighter->unk147C[3]++;
                        break;
                    case 0x6A:
                        fighter->unk147C[4]++;
                        break;
                    case 0x71:
                        fighter->unk147C[5]++;
                        break;
                    case 0x56:
                        fighter->unk147C[1]++;
                        break;
                    case 0x57:
                        fighter->unk147C[2]++;
                        break;
                    case 0x66:
                    case 0x67:
                    case 0x68:
                        fighter->unk147C[7]++;
                        break;
                    case 0x7F:
                        fighter->unk147C[6]++;
                        break;
                }
                func_001F9DF8(fighter, 0.1f);
                return func_002174B8(fighter);
            }
            break;
        case 0x47:
            if ((func_0023F420(fighter) & 0x20) && func_00211310(fighter, 4, 2)) {
                if (func_00207C08(fighter, 3)) {
                    func_002174D8(fighter, 0x17);
                }
                if (func_001FA318(fighter) > 0.5f && func_002174B8(fighter) == 0x17) {
                    func_001F9DF8(fighter, 0.1f);
                    return func_002174B8(fighter);
                }
            }
            if (func_00211310(fighter, 2, 1)) {
                func_001F9DF8(fighter, 0.15f);
                return func_0023C710(fighter);
            }
            break;
        case 0x4C:
            if ((func_0023F420(fighter) & 0x40) && func_00211310(fighter, 4, 2)) {
                if (func_00207C30(fighter, 12) && func_00207C08(fighter, 2)) {
                    func_002174D8(fighter, 0x1E);
                }
                if (func_001FA318(fighter) > 0.5f && func_002174B8(fighter) == 0x1E) {
                    func_001F9DF8(fighter, 0.1f);
                    return func_002174B8(fighter);
                }
            }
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
            next = func_0023BDA8(fighter, 0x718);
            if (next != STATE_NONE) {
                func_001F9DF8(fighter, 0.15f);
                return next;
            }
            if (!func_00211310(fighter, 2, 0x200)) {
                func_001F9DF8(fighter, 0.15f);
                return func_0023C710(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x49 ends. */
void func_002190D8(Fighter *fighter) {
    if (func_001FA390(fighter) == 0x4C) {
        func_002113C0(fighter, 5, 0x200, 0);
    }
}

/* States 0x4A to 0x4F: a hit that is charged. Begins one of the six. */
void func_00219128(Fighter *fighter) {
    s32 motion = 0;

    switch (func_00217488(fighter)) {
        case 0x4A:
            motion = 0x62;
            fighter->unk14FC[2]++;
            break;
        case 0x4B:
            motion = 0x65;
            fighter->unk14FC[3]++;
            break;
        case 0x4C:
            motion = 0x5C;
            fighter->unk14FC[0]++;
            break;
        case 0x4D:
            motion = 0x5F;
            fighter->unk14FC[1]++;
            break;
        case 0x4E:
            motion = 0x56;
            fighter->unk14FC[4]++;
            break;
        case 0x4F:
            motion = 0x59;
            fighter->unk14FC[4]++;
            break;
    }
    func_001F9AC8(fighter, motion);
    func_00217CB8(fighter);
    func_0020FC38(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* States 0x4A to 0x4F, each picture. Each has three motions: it draws back, holds, hits. */
void func_00219220(Fighter *fighter) {
    f32 speed = 0.4629629f;
    f32 frame;

    switch (func_001FA390(fighter)) {
        case 0x56:
        case 0x59:
        case 0x5C:
        case 0x5F:
        case 0x62:
        case 0x65:
            func_002188C8(fighter);
            Fighter_StepMotionTo(fighter, func_001FA390(fighter) + 1, 0);
            break;
        case 0x57:
        case 0x5A:
        case 0x5D:
        case 0x60:
        case 0x63:
        case 0x66:
            func_002188C8(fighter);
            if (Fighter_StepMotionTo(fighter, func_001FA390(fighter) + 1, 0)) {
                func_0020FC38(fighter, 0x2F);
                func_00212A18(fighter, 1.0f, 0.3f);
            } else {
                if (!func_00207C30(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, func_001FA390(fighter) + 1);
                }
                if (func_00207C08(fighter, 3) || func_00207C08(fighter, 2) || func_00207C08(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x39);
                    func_002182A8(fighter);
                    func_0020FC38(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->unk9B0 = func_001FA318(fighter);
            func_00206958(fighter, 0x40000);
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
                if (func_001FA390(fighter) == 0x58 || func_001FA390(fighter) == 0x5B) {
                    func_002112C8(fighter)->unkC0 = func_0023F048(fighter);
                }
            }
            speed = 0.0f;
            frame = func_001FA308(fighter) - 15.0f;
            if (frame < func_0025FD60(fighter->chara, 2, 0, 1)) {
                func_00206958(fighter, 0x40000);
            }
            break;
        case 0x39:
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

/* States 0x4A to 0x4F: the state that follows, or -1. */
s32 func_00219558(Fighter *fighter) {
    f32 rate = func_001FA318(fighter);
    s32 next;

    switch (func_001FA390(fighter)) {
        case 0x39:
            if (func_00211310(fighter, 2, 1)) {
                func_001F9DF8(fighter, 0.15f);
                if (fighter->unk9C0 >= 0) {
                    next = func_0023C798(fighter, 0x200);
                    if (next != STATE_NONE) {
                        return next;
                    }
                }
                return func_0023C710(fighter);
            }
            break;
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            switch (func_0023E520(fighter)) {
                case 0x16:
                case 0x17:
                case 0x18:
                case 0x19:
                case 0x1A:
                    if (func_00211310(fighter, 4, 2) && func_00210E18(fighter) == 0x9A) {
                        if (func_00207C08(fighter, 3)) {
                            func_002174D8(fighter, 0xE);
                        }
                        if (rate > 0.55f && rate < 0.8f && func_002174B8(fighter) == 0xE) {
                            func_001F9DF8(fighter, 0.15f);
                            return func_002174B8(fighter);
                        }
                    }
                    break;
                case 0x1B:
                case 0x1C:
                case 0x1D:
                case 0x1E:
                case 0x1F:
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
                        if (rate > 0.55f && rate < 0.8f) {
                            switch (func_002174B8(fighter)) {
                                case 0x10:
                                case 0x70:
                                case 0x8D:
                                    func_001F9DF8(fighter, 0.15f);
                                    return func_002174B8(fighter);
                            }
                        }
                    }
                    break;
            }
            func_002174D8(fighter, func_0023C798(fighter, 3));
            if (func_00211310(fighter, 2, 1)) {
                func_001F9DF8(fighter, 0.15f);
                switch (func_002174B8(fighter)) {
                    case 0x49:
                    case 0x4A:
                    case 0x4B:
                    case 0x4C:
                    case 0x4D:
                    case 0x4E:
                    case 0x4F:
                        func_001F9DF8(fighter, 0.1f);
                        return func_002174B8(fighter);
                }
                return func_0023C710(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* States 0x4A to 0x4F end: counts what follows. */
void func_002198A8(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->unk9A0++;
            func_00211418(fighter, 0x2000);
            break;
        case 0x70:
            fighter->unk9A8++;
            break;
    }
}
