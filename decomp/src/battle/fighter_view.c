#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The camera behind a fighter. */

#define PI 3.1415926f
#define HALF_PI 1.5707963f
#define OTHER_SIDE 0x40000000 /* in the number of a node: of the other fighter */

#define BATTLE_FLAGS_NO_TIME 0x3800 /* the clock of the fight stands still (guess) */

/* The camera's part of Fighter, at 0x150. */
typedef struct {
    f32 yaw;
    f32 yawStep;
    f32 swing;    /* how far it stands beside the fighter, as an angle */
    f32 swingMax;
    f32 dist;     /* added to the distance, 0 to -0.5 */
    f32 distStep; /* 0x14 */
    f32 yawRest;  /* still to be turned */
    f32 phase;    /* of its up and down */
    f32 turn;     /* 0x20 */
    u8 unk24[0x1C];
    VuVec eye; /* 0x40: its place */
    u8 unk50[0x20];
    VuVec center; /* 0x70: of the body */
    u8 unk80[0x20];
    f32 rate; /* 0xA0 */
    f32 unkA4;
    u8 unkA8[0xC];
    s32 kind; /* 0xB4: which of the three distances */
    u8 unkB8[8];
    VuVec from; /* 0xC0: the flight around parts of the fighters; each value with its way */
    VuVec fromWay;
    VuVec look;
    VuVec lookWay;
    VuVec aim; /* 0x100 */
    VuVec aimWay;
    f32 flyYaw; /* 0x120 */
    f32 flyYawWay;
    f32 flyPitch;
    f32 flyPitchWay;
    f32 flyDist;
    f32 flyDistWay;
    s32 fromNode; /* 0x138 */
    s32 fromNodeEnd;
    s32 aimNode;
    s32 aimNodeEnd;
    s32 time; /* 0x148 */
    s32 timeMax;
    s32 flags;
} FighterView; /* 0x160 */

#define VIEW(fighter) ((FighterView *)&(fighter)->unk150)

/* What one half of the screen shows. */
typedef struct {
    u8 unk0[0x2C0];
    u8 unk2C0;
    f32 unk2C4;
    u8 unk2C8[0x38];
} BattleView; /* 0x300 */

extern BattleView *D_00387A38;
extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

void func_001FCD80(Fighter *fighter);
s32 func_00207C08(Fighter *fighter, s32 button);
s32 func_00207C30(Fighter *fighter, s32 button);
f32 func_00207E70(Fighter *fighter);
f32 func_00207E78(Fighter *fighter);
f32 func_00207E80(Fighter *fighter);
f32 func_00207EE8(s32 side);
void func_00208DE8(s32 side, f32 *pos, s32 node);
void func_002107B0(Fighter *fighter, f32 *pos); /* of the other fighter */
void func_00210920(Fighter *fighter, f32 *way);
f32 func_00210A20(Fighter *fighter); /* how far away the other one is */
f32 func_00210C40(Fighter *fighter);
f32 func_002111E8(f32 angle); /* brings it between -pi and pi */
s32 func_00211360(Fighter *fighter, s32 word, s32 bit);
f32 func_00273048(void); /* the lowest place of the stage */
f32 func_0029DFD0(f32 *v); /* length */
void func_0029E130(f32 *out, f32 *in, f32 angle); /* turns it up or down (guess) */
void func_0029E208(f32 *out, f32 *in, f32 angle); /* turns it sideways (guess) */
f32 func_0030D580(f32 x); /* tangent (guess) */
f32 func_0030D610(f32 x); /* arc sine */
f32 fabsf(f32 x); /* built in */

/* From -1 to 1, slower to both ends. */
#define EASE_SIGNED(x) x = -x * fabsf(x) + x * 2.0f

/* The same from 0 to 1. */
#define EASE(x) \
    x = x * 2.0f - 1.0f; \
    EASE_SIGNED(x); \
    x = x * 0.5f + 0.5f

/* Where a value lies between two others. */
#define GET_RATE(out, x, min, max) \
    if (x < min) { \
        out = 0.0f; \
    } else if (x < max) { \
        out = (x - min) / (max - min); \
    } else { \
        out = 1.0f; \
    }

/* The same, falling from 1 to 0. */
static inline f32 GetFall(f32 x, f32 min, f32 max) {
    if (x < min) {
        return 1.0f;
    } else if (x < max) {
        return 1.0f - (x - min) / (max - min);
    }
    return 0.0f;
}

/* The way from the fighter to the camera, before it is turned. */
void FighterView_GetWay(Fighter *fighter, f32 *way, s32 kind) {
    f32 dist = func_00207EE8(fighter->side) * 0.5f + 1.0f;

    if (dist < 10.0f) {
        dist = 10.0f;
    }
    switch (kind) {
    case 0:
        way[0] = 0.0f;
        way[1] = -dist * 1.5f;
        way[2] = -dist * 2.8f;
        break;
    case 1:
        way[0] = 0.0f;
        way[1] = -dist * 2.0f;
        way[2] = -dist * 3.3f;
        break;
    case 2:
        way[0] = 0.0f;
        way[1] = -dist * 1.2f;
        way[2] = -dist * 2.4f;
        break;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        way[0] *= 1.1f;
        way[1] *= 1.1f;
        way[2] *= 1.1f;
    }
}

/* How far it looks down. */
f32 FighterView_GetPitch(Fighter *fighter, s32 kind) {
    f32 size = func_00207EE8(fighter->side);
    f32 pitch = 0.0f;

    switch (kind) {
    case 0:
        pitch = size * -0.001f + -0.06f;
        break;
    case 1:
        pitch = size * -0.001f + -0.1f;
        break;
    case 2:
        pitch = size * -0.001f + -0.05f;
        break;
    }
    return pitch;
}

/* The part of its way that the camera goes in one picture. */
f32 func_001FA588(Fighter *fighter, f32 *from, f32 *to) {
    VuVec way;
    f32 rate = 1.0f;

    if (!(gBattle->flags & BATTLE_FLAGS_NO_TIME)) {
        sceVu0SubVector(way, to, from);
        rate = func_0029DFD0(way) / func_00207EE8(fighter->side) * 0.2f + 0.2f;
        if (rate > 1.0f) {
            rate = 1.0f;
        }
    }
    return rate;
}

/* The same, changed slowly. */
f32 func_001FA620(Fighter *fighter, f32 *from, f32 *to) {
    FighterView *view = VIEW(fighter);
    f32 rate;

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return 1.0f;
    }
    rate = func_001FA588(fighter, from, to);
    if (view->rate < rate) {
        view->rate += 0.4f / 30.0f;
        if (view->rate > rate) {
            view->rate = rate;
        }
    }
    if (view->rate > rate) {
        view->rate -= 0.4f / 30.0f;
        if (view->rate < rate) {
            view->rate = rate;
        }
    }
    if (func_00211310(fighter, 14, 0x400)) {
        view->rate = 0.3f;
    }
    if (func_00211310(fighter, 14, 0x200)) {
        view->rate = 0.25f;
    }
    if (func_00211310(fighter, 14, 0x400)) {
        view->rate = 0.2f;
    }
    return view->rate;
}

/* The camera's slow up and down; without bit 1 of the fighter's first word it runs out. */
f32 FighterView_UpdateHeight(Fighter *fighter) {
    FighterView *view = VIEW(fighter);

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return 0.0f;
    }
    if (!fighter->unk208) {
        return 0.0f;
    }
    if (func_00211310(fighter, 0, 2)) {
        view->phase = func_002111E8(view->phase + 0.0418879f);
    } else {
        if (view->phase > HALF_PI) {
            view->phase = PI - view->phase;
        }
        if (view->phase < -HALF_PI) {
            view->phase = -PI - view->phase;
        }
        if (view->phase > 0.0f) {
            view->phase -= 0.10471975f;
            if (view->phase < 0.0f) {
                view->phase = 0.0f;
            }
        }
        if (view->phase < 0.0f) {
            view->phase += 0.10471975f;
            if (view->phase > 0.0f) {
                view->phase = 0.0f;
            }
        }
    }
    return sinf(view->phase) * 1.5f;
}

/* The camera's flight around parts of the fighters: gives its place, its angles and the point it looks at. */
void func_001FA858(Fighter *fighter, f32 *pos, f32 *angle, f32 *target) {
    FighterView *view = VIEW(fighter);
    VuVec aim;
    VuVec dir;
    f32 rate = 0.0f;
    f32 yaw;
    f32 pitch;
    f32 dist;
    f32 len;
    s32 isSet = 0;
    s32 isOther = 0;
    s32 side;

    if (view->timeMax > 0) {
        rate = 1.0f - (f32)view->time / view->timeMax;
    }
    if (view->fromNode >= 0) {
        if (view->fromNode & OTHER_SIDE) {
            side = func_00210DD8(fighter);
            isOther = 1;
        } else {
            side = fighter->side;
        }
        func_00208DE8(side, view->from, view->fromNode & ~OTHER_SIDE);
        isSet = 1;
    }
    if (view->fromNodeEnd >= 0) {
        if (view->fromNode == view->fromNodeEnd) {
            sceVu0CopyVector(view->fromWay, D_00344BE0);
        } else {
            VuVec end;

            if (view->fromNodeEnd & OTHER_SIDE) {
                isOther = 1;
                side = func_00210DD8(fighter);
            } else {
                side = fighter->side;
            }
            func_00208DE8(side, end, view->fromNodeEnd & ~OTHER_SIDE);
            sceVu0SubVector(view->fromWay, end, view->from);
        }
        isSet = 1;
    }
    if (view->aimNode >= 0) {
        if (view->aimNode & OTHER_SIDE) {
            side = func_00210DD8(fighter);
        } else {
            side = fighter->side;
        }
        func_00208DE8(side, view->aim, view->aimNode & ~OTHER_SIDE);
    }
    if (view->aimNodeEnd >= 0) {
        if (view->aimNode == view->aimNodeEnd) {
            sceVu0CopyVector(view->fromWay, D_00344BE0);
        } else {
            VuVec end;

            if (view->aimNodeEnd & OTHER_SIDE) {
                side = func_00210DD8(fighter);
            } else {
                side = fighter->side;
            }
            func_00208DE8(side, end, view->aimNodeEnd & ~OTHER_SIDE);
            sceVu0SubVector(view->aimWay, end, view->aim);
        }
    }
    if (isSet) {
        if (isOther) {
            sceVu0CopyVector(view->look, func_00211288(func_00210DD8(fighter))->chara->body.sphere->pos);
        } else {
            sceVu0CopyVector(view->look, fighter->chara->body.sphere->pos);
        }
        sceVu0CopyVector(view->lookWay, D_00344BE0);
    }
    sceVu0ScaleVector(pos, view->fromWay, rate);
    sceVu0AddVector(pos, pos, view->from);
    sceVu0ScaleVector(target, view->lookWay, rate);
    sceVu0AddVector(target, target, view->look);
    sceVu0ScaleVector(aim, view->aimWay, rate);
    sceVu0AddVector(aim, aim, view->aim);
    yaw = view->flyYaw + view->flyYawWay * rate;
    pitch = -(view->flyPitch + view->flyPitchWay * rate);
    dist = view->flyDist + view->flyDistWay * rate;
    dir[0] = cosf(pitch) * sinf(yaw);
    dir[1] = sinf(pitch);
    dir[2] = cosf(pitch) * cosf(yaw);
    sceVu0ScaleVector(dir, dir, dist);
    sceVu0SubVector(pos, pos, dir);
    angle[0] = angle[1] = angle[2] = angle[3] = 0.0f;
    sceVu0SubVector(dir, aim, pos);
    len = func_0029DFD0(dir);
    if (len > 0.001f) {
        sceVu0ScaleVector(dir, dir, 1.0f / len);
        if (dir[0] > 1.0f) {
            dir[0] = 1.0f;
        }
        if (dir[0] < -1.0f) {
            dir[0] = -1.0f;
        }
        if (dir[1] > 1.0f) {
            dir[1] = 1.0f;
        }
        if (dir[1] < -1.0f) {
            dir[1] = -1.0f;
        }
        if (dir[2] > 1.0f) {
            dir[2] = 1.0f;
        }
        if (dir[2] < -1.0f) {
            dir[2] = -1.0f;
        }
        angle[0] = func_0030D610(-dir[1]);
        angle[1] = atan2f(dir[0], dir[2]);
    }
    if (view->flags & 2) {
        func_002113C0(fighter, 14, 0x40, 1);
    }
    if (view->flags & 0x10) {
        func_002113C0(fighter, 14, 0x400, 1);
    }
    if (view->flags & 0x40) {
        func_002113C0(fighter, 14, 0x800, 1);
    }
    if (view->time > 0) {
        view->time--;
        if (view->time == 0 && !(view->flags & 0x80)) {
            if (view->flags & 4) {
                func_002113C0(fighter, 14, 0x80, 1);
            }
            func_001FCD80(fighter);
        }
    }
    func_002113C0(fighter, 14, 0x2000, 1);
}

/* The camera without regard to the other fighter. */
void func_001FADF8(Fighter *fighter, f32 *pos, f32 *angle, f32 *target) {
    FighterView *view = VIEW(fighter);
    VuVec center;
    VuVec way;
    VuVec head;
    f32 size = func_00207EE8(fighter->side);
    f32 low;
    f32 pitch;
    f32 yaw;
    f32 scale;

    sceVu0CopyVector(center, func_002112C8(fighter)->pos);
    low = func_00273048() + func_00207EE8(fighter->side) * 0.5f;
    if (center[1] > low) {
        center[1] = low;
    }
    head[0] = 0.0f;
    head[1] = -(size * 0.7f);
    head[2] = 0.0f;
    head[3] = 1.0f;
    FighterView_GetWay(fighter, way, view->kind);
    pitch = FighterView_GetPitch(fighter, view->kind);
    yaw = view->yaw;
    scale = view->dist + 1.0f;
    pos[0] = center[0] + sinf(yaw) * (way[2] - head[2]) * scale + head[2];
    pos[1] = center[1] + (way[1] - head[1]) * scale + head[1];
    pos[2] = center[2] + cosf(yaw) * (way[2] - head[2]) * scale + head[2];
    pos[3] = 1.0f;
    target[0] = head[0] + center[0];
    target[1] = head[1] + center[1];
    target[2] = head[2] + center[2];
    target[3] = 1.0f;
    angle[0] = pitch;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 0.0f;
    pos[1] += FighterView_UpdateHeight(fighter);
}

/*
 * The camera that keeps both fighters in the picture.
 * `zoom` differs: the original multiplies by its 1.0, ours drops that; so do the numbers of some float registers.
 */
#ifdef NON_MATCHING
void func_001FAFD8(Fighter *fighter, f32 *pos, f32 *angle, f32 *target) {
    FighterView *view = VIEW(fighter);
    VuVec center;
    VuVec other;
    VuVec diff;
    VuVec dir;
    VuVec way;
    f32 size = func_00207EE8(fighter->side);
    f32 low;
    f32 pitch;
    f32 yaw;
    f32 oldYaw;
    f32 rate;
    f32 up;
    f32 down;
    f32 turn;
    f32 max;
    f32 dist;
    f32 wayDist;
    f32 width;
    f32 half;
    f32 zoom;
    f32 side;
    f32 swing;

    sceVu0CopyVector(center, func_002112C8(fighter)->pos);
    low = func_00273048() + func_00207EE8(fighter->side) * 0.5f;
    if (center[1] > low) {
        center[1] = low;
    }
    func_002107B0(fighter, other);
    sceVu0SubVector(diff, other, center);
    diff[1] += func_00210C40(fighter);
    sceVu0Normalize(dir, diff);
    target[0] = 0.0f;
    target[1] = -(size * 0.7f);
    target[2] = 0.0f;
    target[3] = 1.0f;
    if (target[1] > -10.0f) {
        target[1] = -10.0f;
    }
    FighterView_GetWay(fighter, way, view->kind);
    sceVu0SubVector(way, way, target);
    pitch = FighterView_GetPitch(fighter, view->kind);
    yaw = view->yaw;
    oldYaw = yaw;
    dist = func_0029DFD0(diff);
    GET_RATE(rate, dist, 0.0f, 100.0f)
    EASE(rate);
    rate = rate * 0.2f + 0.8f;
    sceVu0ScaleVector(way, way, rate);
    sceVu0ScaleVector(target, target, 1.0f - (1.0f - rate) * 0.5f);
    up = -func_0030D610(dir[1]) / (PI * 0.35f);
    if (up > 1.0f) {
        up = 1.0f;
    }
    if (up < -1.0f) {
        up = -1.0f;
    }
    down = up;
    if (down < 0.0f) {
        down = 0.0f;
    }
    EASE(down);
    EASE_SIGNED(up);
    turn = up * (PI * 0.35f) * 0.4f;
    func_0029E130(way, way, turn);
    sceVu0ScaleVector(way, way, 1.0f - down * 0.3f);
    turn -= pitch * down;
    pitch += turn;
    max = view->swingMax;
    if (max <= 0.0f) {
        max = PI * 0.35f;
    }
    dist = sqrtf(diff[0] * diff[0] + diff[2] * diff[2]);
    wayDist = sqrtf(way[0] * way[0] + way[2] * way[2]);
    if (dist < 100.0f) {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            width = 256.0f;
        } else {
            width = 512.0f;
        }
    } else {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            width = 256.0f;
        } else {
            width = 512.0f;
        }
    }
    zoom = 1.0f;
    half = atanf(width * 0.5f / 433.0f);
    half *= 2.0f;
    half *= 0.7f;
    zoom = half * zoom;
    half = max - half;
    side = atanf(func_0030D580(zoom) * (wayDist / dist));
    swing = view->swing / max;
    zoom += side * half / max;
    func_0029E208(way, way, zoom * swing);
    zoom += side * (max / HALF_PI);
    zoom *= 0.5f;
    zoom *= swing;
    view->turn = zoom;
    yaw = func_002111E8(yaw - zoom);
    target[0] += center[0];
    target[1] += center[1];
    target[2] += center[2];
    target[3] = 1.0f;
    {
        VuVec turned;

        turned[0] = -cosf(oldYaw) * way[0] + sinf(oldYaw) * way[2];
        turned[1] = way[1];
        turned[2] = sinf(oldYaw) * way[0] + cosf(oldYaw) * way[2];
        turned[3] = 1.0f;
        pos[0] = target[0] + turned[0];
        pos[1] = target[1] + turned[1];
        pos[2] = target[2] + turned[2];
        pos[3] = 1.0f;
    }
    angle[0] = pitch;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 0.0f;
    pos[1] += FighterView_UpdateHeight(fighter);
}
#else
__asm__(".section .lit4\n"
        ".globl D_003857E8\nD_003857E8: .word 0x3F333333\n"
        ".globl D_003857EC\nD_003857EC: .word 0x3E4CCCCC\n"
        ".globl D_003857F0\nD_003857F0: .word 0x3F4CCCCC\n"
        ".globl D_003857F4\nD_003857F4: .word 0x3F8CBE4B\n"
        ".globl D_003857F8\nD_003857F8: .word 0x3ECCCCCC\n"
        ".globl D_003857FC\nD_003857FC: .word 0x3E999999\n"
        ".globl D_00385800\nD_00385800: .word 0x43D88000\n"
        ".globl D_00385804\nD_00385804: .word 0x3F333333\n"
        ".globl D_00385808\nD_00385808: .word 0x3FC90FDA\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_view", func_001FAFD8);
#endif

/* Moves a place back that lies in front of the fighter, seen along the angles (guess). */
void func_001FB568(Fighter *fighter, f32 *pos, f32 *angle) {
    VuVec plane;
    VuVec node;
    VuVec dir;
    f32 size;
    f32 dist;

    func_00208DE8(fighter->side, node, 0x30);
    size = func_00207EE8(fighter->side) * 0.15f;
    dir[0] = sinf(angle[1]);
    dir[1] = 0.0f;
    dir[2] = cosf(angle[1]);
    dir[3] = 0.0f;
    plane[0] = dir[0];
    plane[1] = dir[1];
    plane[2] = dir[2];
    plane[3] = -sceVu0InnerProduct(dir, node);
    plane[3] = plane[3] + size * (cosf(angle[0]) + 1.0f) + 10.0f;
    dist = sceVu0InnerProduct(plane, pos) + plane[3];
    if (dist > 0.0f) {
        VuVec back;

        sceVu0ScaleVector(back, plane, dist);
        sceVu0SubVector(pos, pos, back);
        pos[3] = 1.0f;
    }
}

/* Turns the camera to the other fighter, the more the nearer that one is. */
void func_001FB6A0(Fighter *fighter, f32 *angle) {
    FighterView *view = VIEW(fighter);
    VuVec eye;
    VuVec center;
    VuVec other;
    VuVec diff;
    f32 yaw;
    f32 rate;

    sceVu0CopyVector(eye, view->eye);
    sceVu0CopyVector(center, func_002112C8(fighter)->pos);
    func_002107B0(fighter, other);
    sceVu0SubVector(diff, other, eye);
    yaw = atan2f(diff[0], diff[2]);
    rate = GetFall(func_00210A20(fighter), 50.0f, 1000.0f);
    EASE(rate);
    rate *= 1.0f - view->unkA4;
    if (rate > 0.0f) {
        angle[1] = func_002111E8(angle[1] + func_002111E8(yaw - angle[1]) * rate);
    }
}

/* The largest angle beside the fighter; it follows from the size of the body. */
f32 func_001FB810(Fighter *fighter) {
    return atanf(fighter->chara->body.radius);
}

/* Moves the camera's angles and distance. */
void func_001FB830(Fighter *fighter) {
    switch (func_001FA390(fighter)) {
    case 307:
    case 341:
    case 375:
        break;
    default:
        sceVu0CopyVector(VIEW(fighter)->center, fighter->chara->body.sphere->pos);
        break;
    }
    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (func_00211310(fighter, 0, 1)) {
        VuVec way;
        f32 turn;

        func_00210920(fighter, way);
        turn = func_002111E8(atan2f(way[0], way[2]) - VIEW(fighter)->yaw);
        if (!func_00211310(fighter, 14, 0x40)) {
            turn *= 0.25f;
        }
        VIEW(fighter)->yaw = func_002111E8(VIEW(fighter)->yaw + turn);
        VIEW(fighter)->yawStep = turn;
        if (func_00211310(fighter, 9, 0x1000)) {
            VIEW(fighter)->dist = 0.0f;
        } else {
            s32 isSteered = 0;
            f32 limit;
            f32 step;
            f32 dist;
            f32 max;

            limit = func_001FB810(fighter);
            if (limit < PI / 4.0f) {
                limit = PI / 4.0f;
            }
            if (func_00211360(fighter, 0, 1)) {
                if (VIEW(fighter)->swing > 0.0f) {
                    VIEW(fighter)->swing = limit;
                } else {
                    VIEW(fighter)->swing = -limit;
                }
            }
            if (func_00207C30(fighter, 22)) {
                VIEW(fighter)->swing = -limit;
                isSteered = 1;
            }
            if (func_00207C30(fighter, 23)) {
                VIEW(fighter)->swing = limit;
                isSteered = 1;
            }
            step = VIEW(fighter)->yawStep;
            if (step > HALF_PI) {
                step -= PI;
            }
            if (step < -HALF_PI) {
                step += PI;
            }
            if (D_00387A38[fighter->unk1538].unk2C0) {
                if (VIEW(fighter)->swing > 0.0f) {
                    if (step < 0.052359875f) {
                        step = 0.052359875f;
                    }
                } else {
                    if (step > -0.052359875f) {
                        step = -0.052359875f;
                    }
                }
                dist = func_00210A20(fighter);
                if (D_00387A38[fighter->unk1538].unk2C4 > 0.6f || dist > 40.0f) {
                    func_002113C0(fighter, 9, 0x2000, 0);
                }
                if (!func_00211310(fighter, 9, 0x2000) && fabsf(VIEW(fighter)->swing + step) > limit &&
                    D_00387A38[fighter->unk1538].unk2C4 < 0.4f && dist < 40.0f) {
                    if (VIEW(fighter)->swing > 0.0f) {
                        VIEW(fighter)->swing = -limit;
                    } else {
                        VIEW(fighter)->swing = limit;
                    }
                    step = 0.0f;
                    func_002113C0(fighter, 9, 0x2000, 1);
                }
            } else {
                func_002113C0(fighter, 9, 0x2000, 0);
            }
            if (isSteered) {
                func_002113C0(fighter, 9, 0x2000, 1);
            }
            if (func_00211310(fighter, 9, 0xE00)) {
                f32 pull = (limit - fabsf(VIEW(fighter)->swing)) * 0.5f;

                max = PI * 0.1f;
                if (func_00211310(fighter, 14, 0x40)) {
                    pull = limit * 2.0f;
                    max = pull;
                }
                if (func_00211310(fighter, 9, 0x200) && VIEW(fighter)->swing < 0.0f) {
                    pull = -pull;
                }
                if (func_00211310(fighter, 9, 0x400)) {
                    pull = -pull;
                }
                if (pull > max) {
                    pull = max;
                }
                if (pull < -max) {
                    pull = -max;
                }
                if (pull > 0.0f) {
                    if (step < pull) {
                        step = pull;
                    }
                } else {
                    if (step > pull) {
                        step = pull;
                    }
                }
            }
            VIEW(fighter)->swing += step;
            if (VIEW(fighter)->swing < -limit) {
                VIEW(fighter)->swing = -limit;
            }
            if (VIEW(fighter)->swing > limit) {
                VIEW(fighter)->swing = limit;
            }
            VIEW(fighter)->swingMax = limit;
            VIEW(fighter)->dist = 0.0f;
        }
        VIEW(fighter)->distStep = 0.0f;
        VIEW(fighter)->yawRest = 0.0f;
    } else {
        f32 zoom = 0.0f;
        f32 turn = 0.0f;

        if (func_00211310(fighter, 9, 0x80000)) {
            if (func_00207C30(fighter, 22) || func_00207C30(fighter, 23)) {
                turn = func_00207E70(fighter) * 0.033333333f * 2.0f;
            } else if (func_00207C30(fighter, 8)) {
                turn = func_00207E80(fighter) * 0.033333333f;
            }
            if (func_00207C30(fighter, 20) || func_00207C30(fighter, 21)) {
                zoom = func_00207E78(fighter) * 0.033333333f;
            }
        }
        if (fabsf(VIEW(fighter)->yawStep) < fabsf(turn)) {
            VIEW(fighter)->yawStep += (turn - VIEW(fighter)->yawStep) * 0.2f;
        } else {
            VIEW(fighter)->yawStep += (turn - VIEW(fighter)->yawStep) * 0.5f;
        }
        VIEW(fighter)->yaw = func_002111E8(VIEW(fighter)->yaw + VIEW(fighter)->yawStep);
        if (VIEW(fighter)->yawRest > 0.33333333f) {
            VIEW(fighter)->yaw += 0.33333333f;
            VIEW(fighter)->yawRest -= 0.33333333f;
        } else if (VIEW(fighter)->yawRest < -0.33333333f) {
            VIEW(fighter)->yaw -= 0.33333333f;
            VIEW(fighter)->yawRest += 0.33333333f;
        } else {
            VIEW(fighter)->yaw += VIEW(fighter)->yawRest;
            VIEW(fighter)->yawRest = 0.0f;
        }
        VIEW(fighter)->distStep += (zoom - VIEW(fighter)->distStep) * 0.2f;
        VIEW(fighter)->dist += VIEW(fighter)->distStep;
        if (VIEW(fighter)->dist < -0.5f) {
            VIEW(fighter)->dist = -0.5f;
        }
        if (VIEW(fighter)->dist > 0.0f) {
            VIEW(fighter)->dist = 0.0f;
        }
    }
    if (func_00207C08(fighter, 32)) {
        VIEW(fighter)->kind++;
        VIEW(fighter)->kind %= 3;
    }
}
