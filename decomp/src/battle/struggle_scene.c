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

#define STRUGGLE_WORK ((StruggleWork *)gFighterSys->unk30)

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

/* Starts a flight of the camera, see fighter_view.c. */
void FighterView_StartFlight(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                   s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay, f32 pitch,
                   f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags);
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
f32 Side_GetHeight(s32 side); /* the height of the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
f32 Side_GetBeamPush(s32 side);
s32 Side_GetPresses(s32 side);
s32 Side_IsInBeamStruggle(s32 side); /* the fighter still pushes (guess) */
s32 Side_IsInClash(s32 side);
void Fighter_AskLine(Fighter *fighter, s32 id); /* a sound */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 Fighter_GetTechNum(Fighter *fighter);
s32 Fighter_GetLargeDamage(Fighter *fighter, s32 attack, u8 arg2, u8 arg3); /* its damage (guess) */
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
void Fighter_Say(Fighter *fighter, s32 arg1);
f32 asinf(f32 x); /* arc sine */
f32 fabsf(f32 x); /* built in */
f32 Struggle_GetRadius(s32 side, s32 kind);
f32 Struggle_GetNearDist(void);
void Struggle_End(void);

/* Both fighters push (guess). */
s32 BeamStruggle_IsOn(void) {
    if (Side_IsInBeamStruggle(0) && Side_IsInBeamStruggle(1)) {
        return 1;
    }
    return 0;
}

void BeamStruggle_Release(s32 side) {
    if (Side_IsInBeamStruggle(side)) {
        Fighter_SetBit(Fighter_Get(side), 7, 0x2000, 1);
    }
}

s32 HoldStruggle_IsOn(void) {
    if (Side_IsInClash(0) && Side_IsInClash(1)) {
        return 1;
    }
    return 0;
}

void HoldStruggle_Release(s32 side) {
    if (Side_IsInClash(side)) {
        Fighter_SetBit(Fighter_Get(side), 7, 0x8000, 1);
    }
}

/* Shows one of the two fighters: 0 and 1 from its side, 2 from the front. */
void BeamStruggle_ShowFighter(s32 side, s32 kind) {
    s32 fromNode = 3;
    s32 aimNode = 0x11;
    Fighter *fighter = Fighter_Get(side);
    f32 yaw = 0.0f;
    f32 pitch = 0.0f;
    f32 dist = 0.0f;
    f32 turn;
    VuVec way;

    Fighter_GetWayToOther(fighter, way);
    sceVu0Normalize(way, way);
    switch (kind) {
    case 0:
        turn = side == 0 ? 2.4f : -2.4f;
        yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw - turn);
        pitch = 0.0f;
        dist = Side_GetHeight(side);
        dist += Struggle_GetRadius(side, kind);
        break;
    case 1:
        turn = side == 0 ? 0.5f : -0.5f;
        yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw - turn);
        pitch = 0.0f;
        dist = Side_GetHeight(side);
        dist += Struggle_GetRadius(side, kind);
        break;
    case 2:
        turn = PI;
        fromNode = 0x30;
        aimNode = 0x30;
        yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw - turn);
        pitch = asinf(way[1]) - 0.2f;
        dist = Side_GetHeight(side) * 0.4f;
        dist += Struggle_GetRadius(side, 2);
        break;
    }
    FighterView_StartFlight(fighter, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, fromNode, fromNode,
                  aimNode, aimNode, yaw, 0.0f, pitch, 0.0f, dist, 0.0f, 1, 0x45);
}

/* Shows the place where the beams meet, from the side of the one that is behind. */
void BeamStruggle_ShowMiddle(f32 *middle, f32 shift) {
    VuVec way;
    VuVec aim;
    VuVec a;
    VuVec b;
    f32 turn;
    f32 yaw;
    f32 pitch;
    f32 dist;

    Fighter_GetWayToOther(Fighter_Get(0), way);
    turn = shift * HALF_PI * 0.5f;
    sceVu0Normalize(way, way);
    Side_GetNodePos(0, a, 0x11);
    Side_GetNodePos(1, b, 0x11);
    sceVu0InterVector(aim, b, a, shift * 0.6f + 0.5f);
    turn += -HALF_PI;
    yaw = Angle_Wrap(atan2f(way[0], way[2]) + turn);
    pitch = -asinf(way[1]) * shift;
    dist = Struggle_GetNearDist();
    FighterView_StartFlight(Fighter_Get(0), middle, gVecZeroPoint, middle, gVecZeroPoint, aim, gVecZeroPoint, -1, -1, -1, -1, yaw, 0.0f,
                  pitch, 0.0f, dist + 50.0f, 0.0f, 1, 0x45);
}

/* Turns the camera around the two that hold each other. */
void HoldStruggle_TurnCamera(void) {
    HoldStruggle *hold = &STRUGGLE_WORK->hold;
    VuVec a;
    VuVec b;
    VuVec middle;
    f32 size[BATTLE_SIDES];
    f32 dist;
    f32 yaw;
    f32 pitch;

    Side_GetNodePos(Fighter_Get(0)->side, a, 3);
    Side_GetNodePos(Fighter_Get(1)->side, b, 3);
    sceVu0InterVector(middle, a, b, 0.5f);
    size[0] = Side_GetHeight(0) * 1.2f;
    size[1] = Side_GetHeight(1) * 1.2f;
    dist = size[0] > size[1] ? size[0] : size[1];
    pitch = 0.0f;
    yaw = hold->yaw = Angle_Wrap(hold->yaw + -0.033333335f);
    FighterView_StartFlight(Fighter_Get(0), middle, gVecZeroPoint, a, gVecZeroPoint, middle, gVecZeroPoint, -1, -1, -1, -1, yaw, pitch,
                  pitch, pitch, dist, pitch, 1, 0x47);
}

f32 BeamStruggle_GetShift(s32 power) {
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
s32 BeamStruggle_Update(s32 state) {
    BeamStruggle *beam = &STRUGGLE_WORK->beam;
    VuVec a;
    VuVec b;

    switch (state) {
    case 1:
        beam->time = 0;
        beam->power = 0;
        state++;
        Fighter_AskLine(Fighter_Get(0), 0x3C1B);
        break;
    case 2:
        if (beam->time < 10) {
            if (Fighter_GetTechNum(Fighter_Get(0)) == MOTION_ATTACK) {
                beam->power++;
            }
            if (Fighter_GetTechNum(Fighter_Get(1)) == MOTION_ATTACK) {
                beam->power--;
            }
        }
        if (Side_GetBeamPush(0) > Side_GetBeamPush(1)) {
            beam->power++;
        }
        if (Side_GetBeamPush(0) < Side_GetBeamPush(1)) {
            beam->power--;
        }
        if (beam->time == 0) {
            Fighter_Say(Fighter_Get(0), 0x14);
        }
        if (beam->time == 30) {
            Fighter_Say(Fighter_Get(1), 0x14);
        }
        if (beam->time < 30) {
            BeamStruggle_ShowFighter(0, 0);
        } else if (beam->time < 60) {
            BeamStruggle_ShowFighter(1, 0);
        } else if (beam->shift < -0.64f) {
            BeamStruggle_ShowFighter(0, 1);
        } else if (beam->shift > 0.64f) {
            BeamStruggle_ShowFighter(1, 1);
        } else {
            BeamStruggle_ShowMiddle(beam->middle, beam->shift);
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
                beam->power = FightClock_Mod(2) ? 1 : -1;
            }
            if (beam->power > 0) {
                Fighter_Say(Fighter_Get(0), 0x15);
            } else {
                Fighter_Say(Fighter_Get(1), 0x15);
            }
        }
        if (beam->power > 0) {
            BeamStruggle_ShowFighter(0, 2);
        } else {
            BeamStruggle_ShowFighter(1, 2);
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
        BeamStruggle_ShowMiddle(beam->middle, beam->shift);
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
                winner = FightClock_Mod(2) == 0;
            }
            loser = winner == 0;
            attack = Fighter_GetTechNum(Fighter_Get(winner));
            otherAttack = Fighter_GetTechNum(Fighter_Get(loser));
            damage = Fighter_GetLargeDamage(Fighter_Get(winner), attack, 0, 1);
            damage += Fighter_GetLargeDamage(Fighter_Get(loser), otherAttack, 0, 1) / 2;
            Fighter_TakeHealth(Fighter_Get(loser), damage, 0);
            Fighter_SetBit(Fighter_Get(winner), 7, 0x800, 1);
            Fighter_SetBit(Fighter_Get(loser), 7, 0x1000, 1);
            Fighter_SetBit(Fighter_Get(winner), 16, 0x40000000, 1);
            Fighter_Say(Fighter_Get(loser), 0x16);
            Fighter_AskLine(Fighter_Get(loser), 0x3C1C);
            Struggle_End();
            if (!(gFighterSys->flags & FIGHTERS_FLAG_4)) {
                gFighterSys->flags |= FIGHTERS_FLAG_4;
                Fighter_SetBit(Fighter_Get(winner), 16, 0x4000000, 1);
            }
            beam->winner = winner;
        }
        if (beam->winner == 0) {
            BeamStruggle_ShowFighter(1, 0);
        } else {
            BeamStruggle_ShowFighter(0, 0);
        }
        beam->time++;
        if (beam->time >= 31) {
            state = 0;
            BeamStruggle_Release(0);
            BeamStruggle_Release(1);
            beam->power = 0;
        }
        break;
    }
    beam->shift = BeamStruggle_GetShift(beam->power);
    Side_GetNodePos(0, a, 0x11);
    Side_GetNodePos(1, b, 0x11);
    sceVu0InterVector(beam->middle, b, a, beam->shift * 0.5f + 0.5f);
    return state;
}

/* The two that hold each other. Gives the next state. */
s32 HoldStruggle_Update(s32 state) {
    HoldStruggle *hold = &STRUGGLE_WORK->hold;

    switch (state) {
    case 6:
        hold->time = 0;
        state = 7;
        break;
    case 7:
        if (hold->time == 0) {
            Fighter_Say(Fighter_Get(0), 0x18);
        }
        if (hold->time == 15) {
            Fighter_Say(Fighter_Get(1), 0x18);
        }
        HoldStruggle_TurnCamera();
        hold->time++;
        if (hold->time >= 76) {
            hold->time = 0;
            state = 8;
        }
        if (!HoldStruggle_IsOn()) {
            state = 0;
            HoldStruggle_Release(0);
            HoldStruggle_Release(1);
        }
        break;
    case 8:
        if (hold->time == 0) {
            s32 winner = 0;
            s32 loser;
            s32 a = Side_GetPresses(0);
            s32 b = Side_GetPresses(1);

            if (a > b) {
                winner = 0;
            } else if (a < b) {
                winner = 1;
            } else {
                winner = FightClock_Mod(2) == 0;
            }
            loser = winner == 0;
            Fighter_SetBit(Fighter_Get(winner), 7, 0x8000, 1);
            Fighter_SetBit(Fighter_Get(loser), 7, 0x10000, 1);
            Fighter_SetBit(Fighter_Get(winner), 16, 0x80000000, 1);
            Fighter_Say(Fighter_Get(winner), 0x19);
            if (!(gFighterSys->flags & FIGHTERS_FLAG_4)) {
                gFighterSys->flags |= FIGHTERS_FLAG_4;
                Fighter_SetBit(Fighter_Get(winner), 16, 0x4000000, 1);
            }
            hold->winner = winner;
        }
        hold->time++;
        if (!HoldStruggle_IsOn()) {
            state = 0;
        }
        break;
    }
    return state;
}

/* Starts, updates and ends them. */
void StruggleScene_Update(void) {
    StruggleWork *work = STRUGGLE_WORK;

    if (work->state == 0) {
        if (BeamStruggle_IsOn()) {
            work->state = 1;
        }
        if (HoldStruggle_IsOn()) {
            work->state = 6;
        }
    }
    switch (work->state) {
    case 0:
        BeamStruggle_Release(0);
        BeamStruggle_Release(1);
        HoldStruggle_Release(0);
        HoldStruggle_Release(1);
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
        work->state = BeamStruggle_Update(work->state);
        if (!BeamStruggle_IsOn()) {
            BeamStruggle_Release(0);
            BeamStruggle_Release(1);
            work->state = 0;
        }
        break;
    case 6:
    case 7:
    case 8:
        work->state = HoldStruggle_Update(work->state);
        break;
    }
}
