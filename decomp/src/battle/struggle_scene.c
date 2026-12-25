#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "battle/stg_col.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The two scenes in which both fighters press against each other: camera, times and the winner. */

#define PI 3.1415926f
#define HALF_PI 1.5707963f

#define FIGHTERS_FLAG_4 0x4 /* FighterSys.flags */

#define MOTION_ATTACK 4 /* guess */

/* Two beams that meet. */
typedef struct {
    s32 time;
    s32 winner;
    s32 power; /* positive: the first fighter is ahead */
    f32 shift; /* the same between -0.8 and 0.8 */
    VuVec middle;
} BeamStruggle; /* 0x20 */

/* Two fighters that hold each other (guess). */
typedef struct {
    s32 time;
    s32 winner;
    f32 yaw;
    s32 unkC;
} HoldStruggle; /* 0x10 */

/* What FighterSys holds from 0x30 on. */
typedef struct {
    s32 state; /* 1 to 5: beams; 6 to 8: hold */
    s32 unk4[3];
    BeamStruggle beam;
    HoldStruggle hold;
} StruggleWork; /* 0x40 */

#define STRUGGLE_WORK ((StruggleWork *)D_00387930->unk30)

extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

/* Starts a flight of the camera, see fighter_view.c. */
void func_001FC3B0(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                   s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay, f32 pitch,
                   f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags);
s32 func_00203310(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
f32 func_00207EE8(s32 side); /* the height of the fighter */
void func_00208DE8(s32 side, f32 *pos, s32 node);
f32 func_0020A0F8(s32 side);
s32 func_0020A168(s32 side);
s32 func_0020A830(s32 side); /* the fighter still pushes (guess) */
s32 func_0020A908(s32 side);
void func_00210618(Fighter *fighter, s32 id); /* a sound */
void func_00210920(Fighter *fighter, f32 *way); /* to the other fighter */
f32 func_002111E8(f32 angle); /* brings it between -pi and pi */
s32 func_00212320(Fighter *fighter);
s32 func_00212408(Fighter *fighter, s32 attack, u8 arg2, u8 arg3); /* its damage (guess) */
s32 func_002129F0(s32 num); /* the clock of the fight modulo that */
void func_00212DD8(Fighter *fighter, s32 arg1);
f32 func_0030D610(f32 x); /* arc sine */
f32 fabsf(f32 x); /* built in */
f32 Struggle_GetRadius(s32 side, s32 kind);
f32 Struggle_GetNearDist(void);
void Struggle_End(void);

/* Both fighters push (guess). */
s32 func_0020EBD0(void) {
    if (func_0020A830(0) && func_0020A830(1)) {
        return 1;
    }
    return 0;
}

void func_0020EC08(s32 side) {
    if (func_0020A830(side)) {
        func_002113C0(func_00211288(side), 7, 0x2000, 1);
    }
}

s32 func_0020EC60(void) {
    if (func_0020A908(0) && func_0020A908(1)) {
        return 1;
    }
    return 0;
}

void func_0020EC98(s32 side) {
    if (func_0020A908(side)) {
        func_002113C0(func_00211288(side), 7, 0x8000, 1);
    }
}

/* Shows one of the two fighters: 0 and 1 from its side, 2 from the front. */
void func_0020ECF0(s32 side, s32 kind) {
    s32 fromNode = 3;
    s32 aimNode = 0x11;
    Fighter *fighter = func_00211288(side);
    f32 yaw = 0.0f;
    f32 pitch = 0.0f;
    f32 dist = 0.0f;
    f32 turn;
    VuVec way;

    func_00210920(fighter, way);
    sceVu0Normalize(way, way);
    switch (kind) {
    case 0:
        turn = side == 0 ? 2.4f : -2.4f;
        yaw = func_002111E8(func_002112C8(fighter)->unkB4 - turn);
        pitch = 0.0f;
        dist = func_00207EE8(side);
        dist += Struggle_GetRadius(side, kind);
        break;
    case 1:
        turn = side == 0 ? 0.5f : -0.5f;
        yaw = func_002111E8(func_002112C8(fighter)->unkB4 - turn);
        pitch = 0.0f;
        dist = func_00207EE8(side);
        dist += Struggle_GetRadius(side, kind);
        break;
    case 2:
        turn = PI;
        fromNode = 0x30;
        aimNode = 0x30;
        yaw = func_002111E8(func_002112C8(fighter)->unkB4 - turn);
        pitch = func_0030D610(way[1]) - 0.2f;
        dist = func_00207EE8(side) * 0.4f;
        dist += Struggle_GetRadius(side, 2);
        break;
    }
    func_001FC3B0(fighter, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, D_00344BE0, fromNode, fromNode,
                  aimNode, aimNode, yaw, 0.0f, pitch, 0.0f, dist, 0.0f, 1, 0x45);
}

/* Shows the place where the beams meet, from the side of the one that is behind. */
void func_0020EEF8(f32 *middle, f32 shift) {
    VuVec way;
    VuVec aim;
    VuVec a;
    VuVec b;
    f32 turn;
    f32 yaw;
    f32 pitch;
    f32 dist;

    func_00210920(func_00211288(0), way);
    turn = shift * HALF_PI * 0.5f;
    sceVu0Normalize(way, way);
    func_00208DE8(0, a, 0x11);
    func_00208DE8(1, b, 0x11);
    sceVu0InterVector(aim, b, a, shift * 0.6f + 0.5f);
    turn += -HALF_PI;
    yaw = func_002111E8(atan2f(way[0], way[2]) + turn);
    pitch = -func_0030D610(way[1]) * shift;
    dist = Struggle_GetNearDist();
    func_001FC3B0(func_00211288(0), middle, D_00344BE0, middle, D_00344BE0, aim, D_00344BE0, -1, -1, -1, -1, yaw, 0.0f,
                  pitch, 0.0f, dist + 50.0f, 0.0f, 1, 0x45);
}

/* Turns the camera around the two that hold each other. */
void func_0020F070(void) {
    HoldStruggle *hold = &STRUGGLE_WORK->hold;
    VuVec a;
    VuVec b;
    VuVec middle;
    f32 size[BATTLE_SIDES];
    f32 dist;
    f32 yaw;
    f32 pitch;

    func_00208DE8(func_00211288(0)->side, a, 3);
    func_00208DE8(func_00211288(1)->side, b, 3);
    sceVu0InterVector(middle, a, b, 0.5f);
    size[0] = func_00207EE8(0) * 1.2f;
    size[1] = func_00207EE8(1) * 1.2f;
    dist = size[0] > size[1] ? size[0] : size[1];
    pitch = 0.0f;
    yaw = hold->yaw = func_002111E8(hold->yaw + -0.033333335f);
    func_001FC3B0(func_00211288(0), middle, D_00344BE0, a, D_00344BE0, middle, D_00344BE0, -1, -1, -1, -1, yaw, pitch,
                  pitch, pitch, dist, pitch, 1, 0x47);
}

f32 func_0020F1C0(s32 power) {
    f32 value = power * 0.05f;
    f32 shift = value / (fabsf(value) + 1.0f);

    if (shift > 0.8f) {
        shift = 0.8f;
    }
    if (shift < -0.8f) {
        shift = -0.8f;
    }
    return shift;
}

/* The two beams: both press, one wins and hits the other. Gives the next state. */
s32 func_0020F218(s32 state) {
    BeamStruggle *beam = &STRUGGLE_WORK->beam;
    VuVec a;
    VuVec b;

    switch (state) {
    case 1:
        beam->time = 0;
        beam->power = 0;
        state++;
        func_00210618(func_00211288(0), 0x3C1B);
        break;
    case 2:
        if (beam->time < 10) {
            if (func_00212320(func_00211288(0)) == MOTION_ATTACK) {
                beam->power++;
            }
            if (func_00212320(func_00211288(1)) == MOTION_ATTACK) {
                beam->power--;
            }
        }
        if (func_0020A0F8(0) > func_0020A0F8(1)) {
            beam->power++;
        }
        if (func_0020A0F8(0) < func_0020A0F8(1)) {
            beam->power--;
        }
        if (beam->time == 0) {
            func_00212DD8(func_00211288(0), 0x14);
        }
        if (beam->time == 30) {
            func_00212DD8(func_00211288(1), 0x14);
        }
        if (beam->time < 30) {
            func_0020ECF0(0, 0);
        } else if (beam->time < 60) {
            func_0020ECF0(1, 0);
        } else if (beam->shift < -0.64f) {
            func_0020ECF0(0, 1);
        } else if (beam->shift > 0.64f) {
            func_0020ECF0(1, 1);
        } else {
            func_0020EEF8(beam->middle, beam->shift);
        }
        beam->time++;
        if (beam->time >= 106) {
            beam->time = 0;
            state++;
        }
        break;
    case 3:
        if (beam->time == 0) {
            if (beam->power == 0) {
                beam->power = func_002129F0(2) ? 1 : -1;
            }
            if (beam->power > 0) {
                func_00212DD8(func_00211288(0), 0x15);
            } else {
                func_00212DD8(func_00211288(1), 0x15);
            }
        }
        if (beam->power > 0) {
            func_0020ECF0(0, 2);
        } else {
            func_0020ECF0(1, 2);
        }
        beam->time++;
        if (beam->time >= 16) {
            beam->time = 0;
            state++;
        }
        break;
    case 4:
        if (beam->power > 0) {
            beam->power += 4;
        } else {
            beam->power -= 4;
        }
        func_0020EEF8(beam->middle, beam->shift);
        if ((beam->power < 0 ? -beam->power : beam->power) > 70) {
            beam->time = 0;
            state++;
        }
        break;
    case 5:
        if (beam->time == 0) {
            s32 winner;
            s32 loser;
            s32 attack;
            s32 otherAttack;
            s32 damage;

            if (beam->power > 0) {
                winner = 0;
            } else if (beam->power < 0) {
                winner = 1;
            } else {
                winner = func_002129F0(2) == 0;
            }
            loser = winner == 0;
            attack = func_00212320(func_00211288(winner));
            otherAttack = func_00212320(func_00211288(loser));
            damage = func_00212408(func_00211288(winner), attack, 0, 1);
            damage += func_00212408(func_00211288(loser), otherAttack, 0, 1) / 2;
            func_00203310(func_00211288(loser), damage, 0);
            func_002113C0(func_00211288(winner), 7, 0x800, 1);
            func_002113C0(func_00211288(loser), 7, 0x1000, 1);
            func_002113C0(func_00211288(winner), 16, 0x40000000, 1);
            func_00212DD8(func_00211288(loser), 0x16);
            func_00210618(func_00211288(loser), 0x3C1C);
            Struggle_End();
            if (!(D_00387930->flags & FIGHTERS_FLAG_4)) {
                D_00387930->flags |= FIGHTERS_FLAG_4;
                func_002113C0(func_00211288(winner), 16, 0x4000000, 1);
            }
            beam->winner = winner;
        }
        if (beam->winner == 0) {
            func_0020ECF0(1, 0);
        } else {
            func_0020ECF0(0, 0);
        }
        beam->time++;
        if (beam->time >= 31) {
            state = 0;
            func_0020EC08(0);
            func_0020EC08(1);
            beam->power = 0;
        }
        break;
    }
    beam->shift = func_0020F1C0(beam->power);
    func_00208DE8(0, a, 0x11);
    func_00208DE8(1, b, 0x11);
    sceVu0InterVector(beam->middle, b, a, beam->shift * 0.5f + 0.5f);
    return state;
}

/* The two that hold each other. Gives the next state. */
s32 func_0020F7A8(s32 state) {
    HoldStruggle *hold = &STRUGGLE_WORK->hold;

    switch (state) {
    case 6:
        hold->time = 0;
        state = 7;
        break;
    case 7:
        if (hold->time == 0) {
            func_00212DD8(func_00211288(0), 0x18);
        }
        if (hold->time == 15) {
            func_00212DD8(func_00211288(1), 0x18);
        }
        func_0020F070();
        hold->time++;
        if (hold->time >= 76) {
            hold->time = 0;
            state = 8;
        }
        if (!func_0020EC60()) {
            state = 0;
            func_0020EC98(0);
            func_0020EC98(1);
        }
        break;
    case 8:
        if (hold->time == 0) {
            s32 winner = 0;
            s32 loser;
            s32 a = func_0020A168(0);
            s32 b = func_0020A168(1);

            if (a > b) {
                winner = 0;
            } else if (a < b) {
                winner = 1;
            } else {
                winner = func_002129F0(2) == 0;
            }
            loser = winner == 0;
            func_002113C0(func_00211288(winner), 7, 0x8000, 1);
            func_002113C0(func_00211288(loser), 7, 0x10000, 1);
            func_002113C0(func_00211288(winner), 16, 0x80000000, 1);
            func_00212DD8(func_00211288(winner), 0x19);
            if (!(D_00387930->flags & FIGHTERS_FLAG_4)) {
                D_00387930->flags |= FIGHTERS_FLAG_4;
                func_002113C0(func_00211288(winner), 16, 0x4000000, 1);
            }
            hold->winner = winner;
        }
        hold->time++;
        if (!func_0020EC60()) {
            state = 0;
        }
        break;
    }
    return state;
}

/* Starts, updates and ends them. */
void func_0020F9D8(void) {
    StruggleWork *work = STRUGGLE_WORK;

    if (work->state == 0) {
        if (func_0020EBD0()) {
            work->state = 1;
        }
        if (func_0020EC60()) {
            work->state = 6;
        }
    }
    switch (work->state) {
    case 0:
        func_0020EC08(0);
        func_0020EC08(1);
        func_0020EC98(0);
        func_0020EC98(1);
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
        work->state = func_0020F218(work->state);
        if (!func_0020EBD0()) {
            func_0020EC08(0);
            func_0020EC08(1);
            work->state = 0;
        }
        break;
    case 6:
    case 7:
    case 8:
        work->state = func_0020F7A8(work->state);
        break;
    }
}
