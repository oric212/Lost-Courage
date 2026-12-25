#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Where a fighter turns, in which direction and how fast it goes, and how it falls. */

#define TURN_MIN 0.031415922f /* a hundredth of a half turn */
#define PITCH_MAX 1.5607962f
#define NEAR_ZERO 0.001f
#define SPEED_STEP 0.9259259f
#define FALL_STEP 0.46296293f
#define FALL_MAX 27.777778f
#define KEEP_MIN 4.6296296f

/* func_00215068: where it is to look. */
#define YAW_PAD 0 /* where the controller points */
#define YAW_OTHER 1 /* at the other fighter */
#define YAW_AWAY 2
#define YAW_OTHER_ADD 3 /* with an angle of its own added */
#define YAW_SET 4
#define YAW_KEEP 5
#define YAW_CENTER 6 /* at the middle of the stage */
#define YAW_OUT 7
#define YAW_LIKE_OTHER 8 /* as the other fighter does (guess) */

#define PITCH_AIM 9 /* to where the other fighter will be */
#define PITCH_AIM_PAD 10 /* as far as the controller points up */
#define PITCH_AIM_HIGH 11
#define PITCH_NONE 12
#define PITCH_KEEP 13

/* func_00215E88: where it goes. */
#define DIR_PAD 0
#define DIR_PAD_PITCH 1
#define DIR_YAW 2
#define DIR_LOOK 3
#define DIR_YAW_BACK 4
#define DIR_LOOK_BACK 5
#define DIR_LEVEL 6 /* as before, but not up or down */
#define DIR_KEEP 7

/* Another view of FighterBody. */
typedef struct {
    VuVec pos;
    VuVec angle;
    VuVec dir;     /* where it goes */
    VuVec moveDir; /* 0x30: the same, after the last change */
    VuVec move;    /* 0x40: the way of the last picture (guess) */
    VuVec unk50;
    f32 shake[3]; /* 0x60: beside its place, only for the eye */
    u8 unk6C[0x28];
    f32 turn; /* 0x94: of the motion, taken over at its end (guess) */
    u8 unk98[0x18];
    f32 pitch; /* 0xB0: where it is to look */
    f32 yaw;
    f32 pitchAdd; /* 0xB8: of the controller */
    f32 yawAdd;
    f32 speed; /* 0xC0 */
    f32 fall;
    f32 hover; /* 0xC8: angle of the wave */
    u8 unkCC[0x10];
    s32 airTime; /* 0xDC: pictures in the air */
} MoveBody; /* 0xE0 */

#define BODY(fighter) ((MoveBody *)func_002112C8(fighter))

/* Another view of Fighter. */
typedef struct {
    f32 x;
    f32 y;
    f32 leftX;
    f32 leftY;
    u8 unk10[0x140];
    f32 viewYaw; /* 0x150: of its camera (guess) */
    u8 unk154[0x8F4];
    f32 yawAdd; /* 0xA48 */
    u8 unkA4C[0x110];
    f32 yaw; /* 0xB5C */
} SteerFighter;

#define STEER(fighter) ((SteerFighter *)(fighter))

f32 fabsf(f32 x); /* built in */
f32 func_00207E80(Fighter *fighter); /* the controller: to the side */
f32 func_00207E88(Fighter *fighter); /* and down */
f32 func_002086B0(s32 side); /* its size */
void func_002107B0(Fighter *fighter, f32 *pos); /* of the other fighter */
void func_00210868(Fighter *fighter, f32 *angle); /* of the other fighter */
void func_00210920(Fighter *fighter, f32 *way); /* to the other fighter */
void func_00210970(Fighter *fighter, f32 *move); /* the other fighter's FighterBody.unk40 */
void func_002109C8(Fighter *fighter, f32 *move); /* and its unk50 */
f32 func_00210C40(Fighter *fighter);
f32 func_00210D10(Fighter *fighter); /* size of the other fighter */
f32 func_002111E8(f32 angle); /* brings it between -pi and pi */
s32 func_00207C30(Fighter *fighter, s32 button);
f32 func_0029DFD0(f32 *v); /* length */
s32 func_00218128(Fighter *fighter, s32 arg1);
f32 func_0030D610(f32 x); /* arc sine */

void func_00215068(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate);
void func_00216208(Fighter *fighter, f32 to, f32 step);
void func_00216770(Fighter *fighter);
void func_00216890(Fighter *fighter, f32 to, f32 step);
void func_00216970(Fighter *fighter);

/* Turns the body to where it looks, by `step` at most. */
#define TURN(body, diff, step) \
    if (diff < -step) { \
        (body)->angle[1] = func_002111E8((body)->angle[1] - step); \
    } else if (diff > step) { \
        (body)->angle[1] = func_002111E8((body)->angle[1] + step); \
    } else { \
        (body)->angle[1] = (body)->yaw; \
    }

/* Brings a value nearer to `to`. */
#define APPROACH(x, to, max) \
    diff = to - x; \
    step = fabsf(diff); \
    if (step > max) { \
        step = max; \
    } \
    if (diff < -step) { \
        x -= step; \
    } else if (diff > step) { \
        x += step; \
    } else { \
        x = to; \
    }

#define CLAMP_SIGNED(x, max) \
    if (x < -max) { \
        x = -max; \
    } \
    if (x > max) { \
        x = max; \
    }

#define CLAMP_UNIT(x) \
    if (x < -1.0f) { \
        x = -1.0f; \
    } \
    if (x > 1.0f) { \
        x = 1.0f; \
    }

/* Turns the fighter, to the side and up or down.
 * Not matching yet: the registers of `diff` and TURN_MIN are exchanged. */
#ifdef NON_MATCHING
void func_00215068(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate) {
    MoveBody *body = BODY(fighter);
    f32 diff;
    f32 step;

    switch (yawKind) {
    case YAW_PAD:
        if (func_00207C30(fighter, 8)) {
            f32 x = func_00207E80(fighter);
            f32 y = -func_00207E88(fighter);
            f32 base;

            if (func_00211310(fighter, 0, 1)) {
                VuVec way;

                func_00210920(fighter, way);
                base = atan2f(way[0], way[2]);
            } else {
                base = STEER(fighter)->viewYaw;
            }
            body->yaw = func_002111E8(atan2f(x, y) + base);
        }
        break;
    case YAW_OTHER:
        if (func_00211310(fighter, 0, 1)) {
            VuVec way;

            func_00210920(fighter, way);
            body->yaw = atan2f(way[0], way[2]);
        }
        break;
    case YAW_OTHER_ADD:
        if (func_00211310(fighter, 0, 1)) {
            VuVec way;

            func_00210920(fighter, way);
            body->yaw = func_002111E8(atan2f(way[0], way[2]) + STEER(fighter)->yawAdd);
        }
        break;
    case YAW_AWAY:
        if (func_00211310(fighter, 0, 1)) {
            VuVec way;

            func_00210920(fighter, way);
            body->yaw = atan2f(-way[0], -way[2]);
        }
        break;
    case YAW_LIKE_OTHER:
        if (func_00211310(fighter, 0, 1)) {
            VuVec angle;

            func_00210868(fighter, angle);
            body->yaw = angle[1];
        }
        break;
    case YAW_SET:
        body->yaw = STEER(fighter)->yaw;
        break;
    case YAW_CENTER:
        body->yaw = atan2f(-body->pos[0], -body->pos[2]);
        break;
    case YAW_OUT:
        body->yaw = atan2f(body->pos[0], body->pos[2]);
        break;
    case YAW_KEEP:
        break;
    }
    diff = func_002111E8(body->yaw - body->angle[1]);
    step = fabsf(diff) * rate;
    if (step < TURN_MIN) {
        step = TURN_MIN;
    }
    if (step > max) {
        step = max;
    }
    TURN(body, diff, step)
    switch (pitchKind) {
    case PITCH_KEEP:
        break;
    case PITCH_NONE:
        body->pitch = 0.0f;
        break;
    case PITCH_AIM:
    case PITCH_AIM_PAD:
    case PITCH_AIM_HIGH:
        if (func_00211310(fighter, 0, 1)) {
            VuVec way;
            VuVec move;
            VuVec otherMove;
            f32 size;
            f32 otherSize;
            f32 min;

            func_00210920(fighter, way);
            if (pitchKind == PITCH_AIM_HIGH) {
                way[1] *= 2.0f;
            }
            min = 0.01f;
            way[1] += func_00210C40(fighter);
            sceVu0CopyVector(move, BODY(fighter)->move);
            func_00210970(fighter, otherMove);
            size = func_0029DFD0(move);
            otherSize = func_0029DFD0(otherMove);
            if (size > min && otherSize > min) {
                VuVec moveDir;
                VuVec otherDir;
                VuVec dir;
                f32 dist;
                f32 size2;
                f32 speed;

                sceVu0Normalize(moveDir, move);
                sceVu0Normalize(otherDir, otherMove);
                sceVu0Normalize(dir, way);
                dist = func_0029DFD0(way);
                size2 = func_002086B0(fighter->side);
                dist -= (1.0f - fabsf(dir[1])) * size2;
                size2 = func_00210D10(fighter);
                dist -= (1.0f - fabsf(dir[1])) * size2;
                if (dist < 0.0f) {
                    dist = 0.0f;
                }
                speed = size - otherSize * sceVu0InnerProduct(moveDir, otherDir);
                if (speed > min) {
                    f32 time = dist / speed;

                    if (time < 1.0f) {
                        way[1] *= time;
                    }
                }
            }
            sceVu0Normalize(way, way);
            CLAMP_UNIT(way[1])
            body->pitch = -func_0030D610(way[1]);
            if (pitchKind == PITCH_AIM_PAD) {
                f32 up = -func_00207E88(fighter);

                if (up < 0.0f) {
                    up = 0.0f;
                }
                body->pitch *= up;
            }
        }
        break;
    }
    body->pitchAdd = 0.0f;
    body->yawAdd = 0.0f;
}
#else
/* The constants of the function below. */
__asm__(".section .lit4\n"
        ".globl D_00385A74\nD_00385A74: .word 0x3D00ADFB\n"
        ".globl D_00385A78\nD_00385A78: .word 0x3C23D70A\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_steer", func_00215068);
#endif

/* Turns the fighter to the other one while the controller leads it around that one.
 * Not matching yet: the registers of `diff` and TURN_MIN are exchanged. */
#ifdef NON_MATCHING
void func_00215550(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch) {
    VuVec way;
    VuVec move;
    VuVec otherMove;
    f32 dist;
    f32 size;
    f32 otherSize;
    f32 time;
    f32 to;
    f32 diff;
    f32 step;

    if (!func_00211310(fighter, 0, 1)) {
        func_00215068(fighter, YAW_KEEP, PITCH_KEEP, turnMax, turnRate);
        return;
    }
    func_00210920(fighter, way);
    dist = func_0029DFD0(way);
    dist -= func_002086B0(fighter->side);
    dist -= func_00210D10(fighter);
    if (dist < 0.0f) {
        dist = 0.0f;
    }
    sceVu0CopyVector(move, BODY(fighter)->unk50);
    func_002109C8(fighter, otherMove);
    size = func_0029DFD0(move);
    otherSize = func_0029DFD0(otherMove);
    if (size > NEAR_ZERO && otherSize > NEAR_ZERO) {
        sceVu0ScaleVector(move, move, 1.0f / size);
        sceVu0ScaleVector(otherMove, otherMove, 1.0f / otherSize);
        speed -= otherSize * sceVu0InnerProduct(move, otherMove);
    }
    time = 1000000.0f;
    if (speed > NEAR_ZERO) {
        time = dist / speed;
    }
    BODY(fighter)->yaw = atan2f(way[0], way[2]);
    to = time * 0.5f * yawStep * func_00207E80(fighter);
    CLAMP_SIGNED(to, yawMax)
    APPROACH(BODY(fighter)->yawAdd, to, yawStep)
    BODY(fighter)->yaw = func_002111E8(BODY(fighter)->yaw + BODY(fighter)->yawAdd);
    diff = func_002111E8(BODY(fighter)->yaw - BODY(fighter)->angle[1]);
    step = fabsf(diff) * turnRate;
    if (step < TURN_MIN) {
        step = TURN_MIN;
    }
    if (step > turnMax) {
        step = turnMax;
    }
    TURN(BODY(fighter), diff, step)
    if (hasPitch) {
        VuVec dir;
        VuVec dirMove;
        VuVec dirOther;
        f32 min = NEAR_ZERO;

        sceVu0CopyVector(dir, way);
        dir[1] += func_00210C40(fighter);
        to = 0.0f;
        sceVu0CopyVector(dirMove, BODY(fighter)->move);
        func_00210970(fighter, dirOther);
        if (func_0029DFD0(dirMove) > min && func_0029DFD0(dirOther) > min) {
            f32 cosine;

            sceVu0Normalize(dirMove, dirMove);
            sceVu0Normalize(dirOther, dirOther);
            cosine = sceVu0InnerProduct(dirMove, dirOther);
            if (cosine > to) {
                dir[1] += dirOther[1] * cosine;
            } else {
                dir[1] += dirOther[1] * cosine * 0.5f;
            }
        }
        sceVu0Normalize(dir, dir);
        CLAMP_UNIT(dir[1])
        BODY(fighter)->pitch = -func_0030D610(dir[1]);
        to = -(time * 0.5f) * pitchStep * func_00207E88(fighter);
        CLAMP_SIGNED(to, pitchMax)
        APPROACH(BODY(fighter)->pitchAdd, to, pitchStep)
        BODY(fighter)->pitch = func_002111E8(BODY(fighter)->pitch + BODY(fighter)->pitchAdd);
        if (time < 1.0f) {
            BODY(fighter)->pitch *= time;
        }
    } else {
        BODY(fighter)->pitch = 0.0f;
    }
}
#else
/* The constants of the function below. */
__asm__(".section .lit4\n"
        ".globl D_00385A7C\nD_00385A7C: .word 0x3A83126E\n"
        ".globl D_00385A80\nD_00385A80: .word 0x3A83126E\n"
        ".globl D_00385A84\nD_00385A84: .word 0x49742400\n"
        ".globl D_00385A88\nD_00385A88: .word 0x3D00ADFB\n"
        ".globl D_00385A8C\nD_00385A8C: .word 0x3A83126E\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_steer", func_00215550);
#endif

/* Turns the fighter directly with the left stick. */
void func_00215B80(Fighter *fighter, f32 yawStep, f32 pitchStep, f32 rate) {
    MoveBody *body = BODY(fighter);
    f32 min = TURN_MIN;
    f32 diff;
    f32 step;

    body->pitch += pitchStep * -STEER(fighter)->leftY;
    body->yaw += yawStep * STEER(fighter)->leftX;
    if (body->pitch < -PITCH_MAX) {
        body->pitch = -PITCH_MAX;
    }
    if (body->pitch > PITCH_MAX) {
        body->pitch = PITCH_MAX;
    }
    body->yaw = func_002111E8(body->yaw);
    diff = func_002111E8(body->yaw - body->angle[1]);
    step = fabsf(diff) * rate;
    if (step < min) {
        step = min;
    }
    TURN(body, diff, step)
}

/* Turns the fighter to a place.
 * Not matching yet: the registers of `diff` and TURN_MIN are exchanged. */
#ifdef NON_MATCHING
void func_00215CA8(Fighter *fighter, f32 *pos, f32 max, f32 rate) {
    MoveBody *body = BODY(fighter);
    VuVec way;
    f32 min = NEAR_ZERO;
    f32 diff;
    f32 step;

    sceVu0SubVector(way, pos, body->pos);
    if (func_0029DFD0(way) > min) {
        sceVu0Normalize(way, way);
    }
    if (fabsf(way[0]) > min || fabsf(way[2]) > min) {
        body->yaw = atan2f(way[0], way[2]);
    } else {
        body->yaw = 0.0f;
    }
    diff = func_002111E8(body->yaw - body->angle[1]);
    step = fabsf(diff) * rate;
    if (step < TURN_MIN) {
        step = TURN_MIN;
    }
    if (step > max) {
        step = max;
    }
    TURN(body, diff, step)
    CLAMP_UNIT(way[1])
    body->pitch = -func_0030D610(way[1]);
    body->pitchAdd = 0.0f;
    body->yawAdd = 0.0f;
}
#else
/* The constants of the function below. */
__asm__(".section .lit4\n"
        ".globl D_00385A9C\nD_00385A9C: .word 0x3A83126E\n"
        ".globl D_00385AA0\nD_00385AA0: .word 0x3D00ADFB\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_steer", func_00215CA8);
#endif

/* Sets the angles at once. */
void func_00215E30(Fighter *fighter, f32 yaw, f32 pitch) {
    BODY(fighter)->pitch = pitch;
    BODY(fighter)->yaw = yaw;
    BODY(fighter)->angle[1] = yaw;
}

/* Sets the direction in which it goes. */
void func_00215E88(Fighter *fighter, s32 kind, f32 rate) {
    VuVec dir;

    switch (kind) {
    case DIR_PAD:
    case DIR_PAD_PITCH:
        if (func_00207C30(fighter, 8)) {
            f32 x = func_00207E80(fighter);
            f32 y = -func_00207E88(fighter);
            f32 base;
            f32 cosine;
            f32 sine;

            if (func_00211310(fighter, 0, 1)) {
                VuVec pos;
                VuVec way;

                func_002107B0(fighter, pos);
                sceVu0SubVector(way, pos, BODY(fighter)->pos);
                base = -atan2f(way[0], way[2]);
            } else {
                base = -STEER(fighter)->viewYaw;
            }
            cosine = cosf(base);
            sine = sinf(base);
            dir[0] = x * cosine - y * sine;
            dir[1] = 0.0f;
            dir[2] = x * sine + y * cosine;
            if (kind == DIR_PAD_PITCH) {
                dir[1] = -sinf(BODY(fighter)->pitch);
            }
        } else {
            sceVu0CopyVector(dir, BODY(fighter)->dir);
            dir[1] = 0.0f;
        }
        break;
    case DIR_YAW:
        dir[0] = sinf(BODY(fighter)->yaw);
        dir[1] = 0.0f;
        dir[2] = cosf(BODY(fighter)->yaw);
        break;
    case DIR_LOOK:
        dir[0] = cosf(BODY(fighter)->pitch) * sinf(BODY(fighter)->yaw);
        dir[1] = -sinf(BODY(fighter)->pitch);
        dir[2] = cosf(BODY(fighter)->pitch) * cosf(BODY(fighter)->yaw);
        break;
    case DIR_YAW_BACK:
        dir[0] = -sinf(BODY(fighter)->yaw);
        dir[1] = 0.0f;
        dir[2] = -cosf(BODY(fighter)->yaw);
        break;
    case DIR_LOOK_BACK:
        dir[0] = -cosf(BODY(fighter)->pitch) * sinf(BODY(fighter)->yaw);
        dir[1] = sinf(BODY(fighter)->pitch);
        dir[2] = -cosf(BODY(fighter)->pitch) * cosf(BODY(fighter)->yaw);
        break;
    case DIR_LEVEL:
        dir[0] = BODY(fighter)->dir[0];
        dir[1] = 0.0f;
        dir[2] = BODY(fighter)->dir[2];
        break;
    case DIR_KEEP:
        dir[0] = BODY(fighter)->dir[0];
        dir[1] = BODY(fighter)->dir[1];
        dir[2] = BODY(fighter)->dir[2];
        break;
    }
    sceVu0Normalize(dir, dir);
    sceVu0CopyVector(BODY(fighter)->dir, dir);
    rate = 1.0f;
    sceVu0InterVector(BODY(fighter)->moveDir, dir, BODY(fighter)->moveDir, rate);
    BODY(fighter)->dir[3] = 1.0f;
    BODY(fighter)->moveDir[3] = 1.0f;
}

/* Brings the speed nearer to `to` and moves the fighter.
 * Not matching yet: one delay slot has a `move` where the original has a `nop`. */
#ifdef NON_MATCHING
void func_00216208(Fighter *fighter, f32 to, f32 step) {
    f32 size;
    f32 speed;

    func_00218128(fighter, 2);
    do {
        if (BODY(fighter)->speed + step < to) {
            BODY(fighter)->speed += step;
        } else if (BODY(fighter)->speed - step > to) {
            BODY(fighter)->speed -= step;
        } else {
            BODY(fighter)->speed = to;
        }
    } while (0);
    size = func_0029DFD0(BODY(fighter)->moveDir);
    if (size > 1.001f) {
        sceVu0ScaleVector(BODY(fighter)->moveDir, BODY(fighter)->moveDir, 1.0f / size);
    }
    speed = BODY(fighter)->speed;
    BODY(fighter)->pos[0] += BODY(fighter)->moveDir[0] * speed;
    BODY(fighter)->pos[1] += BODY(fighter)->moveDir[1] * speed;
    BODY(fighter)->pos[2] += BODY(fighter)->moveDir[2] * speed;
    BODY(fighter)->pos[3] = 1.0f;
}
#else
/* The constants of the function below. */
__asm__(".section .lit4\n"
        ".globl D_00385AA4\nD_00385AA4: .word 0x3F8020C4\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_steer", func_00216208);
#endif

/* Puts the fighter in the way of the other one, `time` pictures ahead. */
void func_002163B8(Fighter *fighter, f32 time) {
    if (func_00211310(fighter, 0, 1)) {
        VuVec pos;
        VuVec way;
        VuVec move;
        f32 size;
        f32 dist;

        func_002107B0(fighter, pos);
        func_00210970(fighter, way);
        if (func_0029DFD0(way) < KEEP_MIN) {
            VuVec angle;

            func_00210868(fighter, angle);
            way[0] = -sinf(angle[1]) * KEEP_MIN;
            way[1] = 0.0f;
            way[2] = -cosf(angle[1]) * KEEP_MIN;
            way[3] = 0.0f;
        }
        sceVu0ScaleVector(move, way, time);
        sceVu0AddVector(pos, pos, move);
        sceVu0CopyVector(move, way);
        size = 0.0f;
        size += func_002086B0(fighter->side);
        size += func_00210D10(fighter);
        dist = move[0];
        dist *= dist;
        dist += move[2] * move[2];
        dist = sqrtf(dist);
        if (dist > 0.0001f) {
            dist = size / dist;
            move[0] *= dist;
            move[2] *= dist;
        }
        sceVu0AddVector(BODY(fighter)->pos, pos, move);
    }
}

/* Puts the fighter right in front of the other one. */
void func_00216550(Fighter *fighter) {
    if (func_00211310(fighter, 0, 1)) {
        VuVec pos;
        VuVec way;
        f32 size;

        func_002107B0(fighter, pos);
        way[0] = sinf(BODY(fighter)->yaw);
        way[1] = 0.0f;
        way[2] = cosf(BODY(fighter)->yaw);
        way[3] = 0.0f;
        size = 0.0f;
        size += func_002086B0(fighter->side);
        size += func_00210D10(fighter);
        way[0] *= size;
        way[2] *= size;
        sceVu0SubVector(BODY(fighter)->pos, pos, way);
    }
}

/* Lets the fighter come to a stop. */
void func_00216618(Fighter *fighter) {
    func_00215068(fighter, YAW_KEEP, PITCH_NONE, 0.78539815f, 0.3f);
    func_00215E88(fighter, DIR_KEEP, 0.3f);
    func_00216208(fighter, 0.0f, SPEED_STEP);
}

/* Falls, unless it flies. */
void func_00216678(Fighter *fighter) {
    if (func_00211310(fighter, 0, 2)) {
        func_00216970(fighter);
    } else {
        func_00216770(fighter);
    }
}

/* The same; after a while in the air it sinks slowly. */
void func_002166C0(Fighter *fighter) {
    if (func_00211310(fighter, 0, 2)) {
        if (func_00211310(fighter, 0, 0x100)) {
            func_00216970(fighter);
        } else {
            f32 rate = BODY(fighter)->airTime * 0.016666667f;

            if (rate > 1.0f) {
                rate = 1.0f;
            }
            func_00216890(fighter, rate * 0.9259258f, SPEED_STEP);
        }
    } else {
        func_00216770(fighter);
    }
}

void func_00216770(Fighter *fighter) {
    BODY(fighter)->fall += FALL_STEP;
    if (BODY(fighter)->fall > FALL_MAX) {
        BODY(fighter)->fall = FALL_MAX;
    }
    BODY(fighter)->pos[1] += BODY(fighter)->fall;
}

void func_00216800(Fighter *fighter, f32 max) {
    BODY(fighter)->fall += FALL_STEP;
    if (BODY(fighter)->fall > max) {
        BODY(fighter)->fall = max;
    }
    BODY(fighter)->pos[1] += BODY(fighter)->fall;
}

/* Brings the speed of the fall nearer to `to`. */
void func_00216890(Fighter *fighter, f32 to, f32 step) {
    if (BODY(fighter)->fall - step > to) {
        BODY(fighter)->fall -= step;
    } else if (BODY(fighter)->fall + step < to) {
        BODY(fighter)->fall += step;
    } else {
        BODY(fighter)->fall = to;
    }
    BODY(fighter)->pos[1] += BODY(fighter)->fall;
}

void func_00216970(Fighter *fighter) {
    func_00216890(fighter, 0.0f, SPEED_STEP);
}
