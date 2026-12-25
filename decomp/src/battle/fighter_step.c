#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* What a fighter does: every state has its functions, which are called here, and what runs along in every picture. */

#define PI 3.1415926f
#define HALF_PI 1.5707963f

#define HOVER_STEP 0.10471975f /* once around in two seconds */
#define NO_STATE -1
#define STATES_KEPT 256
#define SECOND 30
#define KI_UNIT 100000 /* one bar */

#define BATTLE_FLAGS_NO_TIME 0x3800 /* the clock of the fight stands still (guess) */
#define FIGHTERS_FLAG_10 0x10 /* FighterSys.flags */

#define MOTION_100000 0x100000

/* CharaState.asked: how the ki is filled up (guess) */
#define ASKED_ALL 0x3E00
#define ITEM_BIT 0x40000000000 /* guess */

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
} StateBody; /* 0xE0 */

#define PLACE(fighter) ((StateBody *)Fighter_GetBody(fighter))

/* The functions of a state, all may be missing. */
typedef struct {
    void (*start)(Fighter *fighter);
    void (*update)(Fighter *fighter);
    s32 (*getNext)(Fighter *fighter); /* the state that follows, or NO_STATE */
    void (*end)(Fighter *fighter, s32 next);
} FighterState; /* 0x10 */

/* Another view of Fighter. */
typedef struct {
    u8 unk0[0x8C0];
    s32 unk8C0[3];
    s32 stateTime; /* 0x8CC: pictures in the state */
    s32 unk8D0[4];
    u8 unk8E0[0xB8];
    s32 unk998;
    s32 unk99C;
    s32 unk9A0;
    s32 unk9A4;
    s32 unk9A8;
    s32 unk9AC;
    s32 unk9B0;
    s32 unk9B4;
    s32 unk9B8[2];
    s32 unk9C0; /* a button that has to stay pressed, or -1 (guess) */
    u8 unk9C4[0x4C];
    s32 unkA10;
    s32 unkA14;
    s32 unkA18;
    s32 unkA1C;
    s32 unkA20[5];
    s32 unkA34;
    s32 unkA38;
    s32 unkA3C;
    s32 unkA40;
    s32 unkA44;
    f32 unkA48;
    s32 unkA4C;
    u8 unkA50[0x134];
    s32 unkB84;
    u8 unkB88[0xC];
    s32 unkB94;
    u8 unkB98[40];
    s32 unkBC0;
    s32 unkBC4;
    s32 unkBC8;
    u8 unkBCC[0x34];
    s32 state; /* 0xC00 */
    s32 unkC04;
    s32 unkC08;
    s32 subState;
    s32 oldState[STATES_KEPT]; /* 0xC10 */
    s32 oldStateNum;
    u8 isKept; /* 0x1014: the state is not left (guess) */
    u8 unk1015[0x4FB];
    s32 frame; /* 0x1510 */
    s32 timer[5]; /* 0x1514 */
    s32 unk1528;
} StateFighter;

#define STATE(fighter) ((StateFighter *)(fighter))

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 asked;
    u8 unkAF4[0xF8];
    f32 motionTime; /* 0xBEC (guess) */
    f32 motionStep;
} StateChara;

#define CHARA(fighter) ((StateChara *)(fighter)->chara)

extern FighterState D_003438E0[]; /* one for each state, 0xE5 */

void Fighter_ClearBonus6(Fighter *fighter);
void Fighter_ClearBonus8(Fighter *fighter);
void Fighter_UpdateBonus(Fighter *fighter);
s32 Fighter_GetOldMotion(Fighter *fighter);
void Fighter_StartMotion(Fighter *fighter, s32 motion);
void func_001F9C10(Fighter *fighter, s32 motion);
void func_001F9C90(Fighter *fighter);
f32 func_001FA370(Fighter *fighter);
void func_001FA380(Fighter *fighter, f32 speed);
void FighterView_EndFlight(Fighter *fighter);
s32 func_00203118(Fighter *fighter);
void func_002031E0(Fighter *fighter);
void func_00203280(Fighter *fighter);
s32 func_00203310(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
void func_002037C8(Fighter *fighter, s32 value);
void func_00203810(Fighter *fighter, s32 value); /* gives ki */
s32 Fighter_HasKi(Fighter *fighter, s32 value); /* it has that much ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 arg2); /* takes ki away */
void func_00203968(Fighter *fighter, s32 value);
void func_00203A48(Fighter *fighter, s32 value);
void func_00203A90(Fighter *fighter, s32 value);
s32 func_00203C08(Fighter *fighter); /* no ki left */
s32 func_00203C30(Fighter *fighter);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button);
s32 func_0020A700(s32 side);
s32 func_0020AB00(s32 side);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 func_00211328(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
void func_00212A70(Fighter *fighter, f32 time);
void func_00217128(Fighter *fighter);
void func_002174F0(s32 value, s32 *state, s32 *subState); /* takes the two halves */
s32 func_00218128(Fighter *fighter, s32 arg1);
void func_0021FAA8(Fighter *fighter);
void func_0021FAF8(Fighter *fighter);
s32 Fighter_GetForcedState(Fighter *fighter); /* the state it is forced into, or NO_STATE */
void Fighter_OnStateBegin(Fighter *fighter, s32 state);
void func_0023B0C8(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);
s32 func_0023F440(Fighter *fighter);
s32 func_0023F990(Fighter *fighter); /* values of the character */
s32 func_0023F9A0(Fighter *fighter);
s32 CharaInfo_GetKiRefill(Fighter *fighter);
s32 func_0023FAB8(Fighter *fighter);
s32 func_0023FB90(Fighter *fighter);
s32 func_0023FC18(Fighter *fighter);
f32 func_0023FCD8(Fighter *fighter);
void func_0025F058(Chara *chara, f32 time);
void func_0025F5F8(Chara *chara);

/* Takes over the turn of a motion that has ended. */
void Fighter_TakeMotionTurn(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 0x100)) {
        f32 turn = PLACE(fighter)->turn;
        f32 yaw = Angle_Wrap(turn + PLACE(fighter)->angle[1]);

        PLACE(fighter)->angle[1] = yaw;
        PLACE(fighter)->yaw = yaw;
        PLACE(fighter)->pitch *= cosf(turn);
        Fighter_SetBit(fighter, 2, 0x100, 0);
    }
}

/* What a fighter may do, by its state. */
void func_00213738(Fighter *fighter) {
    switch (Fighter_GetState(fighter)) {
    case 0x9:
    case 0xA:
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        break;
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        Fighter_SetBit(fighter, 1, 2, 1);
        break;
    default:
        Fighter_SetBit(fighter, 1, 2, 0);
        break;
    }
    switch (Fighter_GetState(fighter)) {
    case 0x9:
    case 0xA:
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        Fighter_SetBit(fighter, 1, 4, 1);
        break;
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        if (Fighter_IsBit(fighter, 0, 2)) {
            Fighter_SetBit(fighter, 1, 4, 0);
        }
        break;
    default:
        Fighter_SetBit(fighter, 1, 4, 0);
        break;
    }
    switch (Fighter_GetState(fighter)) {
    case 0xA:
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        break;
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        Fighter_SetBit(fighter, 1, 8, 1);
        break;
    default:
        Fighter_SetBit(fighter, 1, 8, 0);
        break;
    }
    switch (Fighter_GetState(fighter)) {
    case 0xA:
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        break;
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        Fighter_SetBit(fighter, 5, 0x10, 1);
        break;
    default:
        Fighter_SetBit(fighter, 5, 0x10, 0);
        break;
    }
    if (!(Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x100010)) {
        Fighter_SetBit(fighter, 1, 0x40000, 0);
        Fighter_SetBit(fighter, 1, 0x80000, 0);
    }
}

/* Moves the fighter up and down in the air, and makes it tremble. */
void Fighter_UpdateHover(Fighter *fighter) {
    PLACE(fighter)->shake[0] = 0.0f;
    PLACE(fighter)->shake[1] = 0.0f;
    PLACE(fighter)->shake[2] = 0.0f;
    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (Fighter_IsBit(fighter, 0, 2) && Fighter_IsBit(fighter, 1, 0x400)) {
        PLACE(fighter)->hover = Angle_Wrap(PLACE(fighter)->hover + HOVER_STEP);
    } else {
        if (PLACE(fighter)->hover > HALF_PI) {
            PLACE(fighter)->hover = PI - PLACE(fighter)->hover;
        }
        if (PLACE(fighter)->hover < -HALF_PI) {
            PLACE(fighter)->hover = -PI - PLACE(fighter)->hover;
        }
        if (PLACE(fighter)->hover > 0.0f) {
            PLACE(fighter)->hover -= HOVER_STEP;
            if (PLACE(fighter)->hover < 0.0f) {
                PLACE(fighter)->hover = 0.0f;
            }
        }
        if (PLACE(fighter)->hover < 0.0f) {
            PLACE(fighter)->hover += HOVER_STEP;
            if (PLACE(fighter)->hover > 0.0f) {
                PLACE(fighter)->hover = 0.0f;
            }
        }
    }
    PLACE(fighter)->shake[1] = sinf(PLACE(fighter)->hover);
    if (fighter->unkB7C > 0) {
        f32 size = ((fighter->unkB7C & 1) - 0.5f) * 0.5f;

        PLACE(fighter)->shake[0] = -cosf(PLACE(fighter)->yaw) * size;
        PLACE(fighter)->shake[2] = sinf(PLACE(fighter)->yaw) * size;
    }
}

/* Counts its times down. */
void Fighter_CountTimes(Fighter *fighter) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (Fighter_IsBit(fighter, 0, 0x100000)) {
        return;
    }
    if (!Fighter_IsBit(fighter, 5, 1)) {
        STATE(fighter)->unk998 = 0;
        if (!(Motion_GetFlags(Fighter_GetMotion(fighter)) & 2)) {
            Fighter_SetBit(fighter, 5, 0x200, 0);
        }
    }
    if (!Fighter_IsBit(fighter, 5, 0x40)) {
        STATE(fighter)->unk9A0 = 0;
        STATE(fighter)->unk9A8 = 0;
    }
    if (!Fighter_IsBit(fighter, 6, 4)) {
        STATE(fighter)->unkBC0 = 0;
        STATE(fighter)->unkBC4 = 0;
        if (STATE(fighter)->unkBC8 > 0) {
            STATE(fighter)->unkBC8--;
        }
        if (func_00211328(fighter, 6, 4)) {
            for (i = 0; i < 40; i++) {
                STATE(fighter)->unkB98[i] = 0;
            }
        }
    }
    if (fighter->unkB74 > 0) {
        if (!Fighter_IsBit(fighter, 13, 8)) {
            fighter->unkB74--;
            func_00212A70(fighter, 0.1f);
            Fighter_SetBit(fighter, 15, 1, 1);
            if (FighterPad_IsPressed(fighter, 24)) {
                fighter->unkB74 -= 2;
                if (fighter->unkB74 < 0) {
                    fighter->unkB74 = 0;
                }
            }
        }
        if (Fighter_IsDown(fighter)) {
            fighter->unkB74 = 0;
        }
    }
    if (fighter->unkB8C > 0) {
        fighter->unkB8C--;
        Fighter_SetBit(fighter, 9, 0x20000000, 1);
        Fighter_SetBit(fighter, 6, 8, 1);
    }
    if (fighter->unkB90 > 0) {
        fighter->unkB90--;
    }
    if (fighter->unkB7C > 0) {
        fighter->unkB7C--;
        if (Fighter_IsDown(fighter)) {
            fighter->unkB7C = 0;
        }
    }
    if (fighter->unkB78 > 0) {
        fighter->unkB78--;
    }
    if (STATE(fighter)->unkA14 > 0) {
        STATE(fighter)->unkA14--;
    } else {
        STATE(fighter)->unkA10 = 0;
    }
    if (STATE(fighter)->unkA34 > 0) {
        STATE(fighter)->unkA34--;
        if (func_00203C58(fighter, 0x2000000000)) {
            if (STATE(fighter)->unkA34 > 0) {
                STATE(fighter)->unkA34--;
            }
        }
    }
    if (STATE(fighter)->unkB84 > 0) {
        STATE(fighter)->unkB84--;
    }
    if (!Fighter_IsBit(fighter, 1, 0x800000) && !Fighter_IsBit(fighter, 0, 0x120) && Fighter_IsBit(fighter, 0, 2)) {
        PLACE(fighter)->airTime++;
    } else {
        PLACE(fighter)->airTime = 0;
    }
    if (Fighter_GetState(fighter) != 0xE4) {
        STATE(fighter)->unkA40--;
        if (STATE(fighter)->unkA40 < 0) {
            STATE(fighter)->unkA40 = 0;
            STATE(fighter)->unkA3C = 0;
        }
    }
    if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000) && Fighter_GetGauge(fighter)->unk29) {
        if (!(Motion_GetFlags(Fighter_GetOldMotion(fighter)) & MOTION_100000)) {
            STATE(fighter)->unkB94 = 4;
        }
    } else {
        STATE(fighter)->unkB94 = 0;
    }
    STATE(fighter)->frame++;
    if (STATE(fighter)->unk1528 > 0) {
        STATE(fighter)->unk1528--;
    }
}

/* What the items on the ground give (guess). */
void func_00214128(Fighter *fighter) {
    if (CHARA(fighter)->asked & 0x400) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        func_002037C8(fighter, 10000);
    }
    if (CHARA(fighter)->asked & 0x800) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_SetBit(fighter, 0, 0x800, 1);
        func_00203A48(fighter, 30000);
        func_00203810(fighter, Fighter_GetGauge(fighter)->kiMax);
    }
    if (CHARA(fighter)->asked & 0x1000) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_SetBit(fighter, 13, 0x20, 1);
        func_00203810(fighter, Fighter_GetGauge(fighter)->kiMax);
    }
    if (CHARA(fighter)->asked & 0x2000) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        func_00203968(fighter, Fighter_GetGauge(fighter)->unk18);
    }
    if (CHARA(fighter)->asked & 0x200) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
    }
}

/* Health and ki that come and go by themselves. */
void Fighter_UpdateGauges(Fighter *fighter) {
    s32 value;
    s32 min;
    s32 i;

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (Fighter_IsBit(fighter, 0, 0x100000)) {
        return;
    }
    if (!Fighter_IsBit(fighter, 13, 1)) {
        value = func_0023FC18(fighter);
        if (Fighter_IsBit(fighter, 13, 4)) {
            value *= 3;
        } else if (Fighter_IsBit(fighter, 13, 2)) {
            value *= 2;
        } else if (func_00203C58(fighter, 0x2000)) {
            s32 part = 3;

            value = value * 2 / part;
        }
        func_00203A90(fighter, value);
        if (func_00203C30(fighter)) {
            Fighter_SetBit(fighter, 0, 0x800, 0);
            Fighter_ClearBonus6(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 8, 1) && !Fighter_IsBit(fighter, 8, 2) && !func_0020A700(fighter->side)) {
        Fighter_TakeKi(fighter, fighter->unkAC4[4], 0);
        if (func_00203C08(fighter)) {
            Fighter_SetBit(fighter, 8, 1, 0);
            CHARA(fighter)->asked &= 0xFF00FFFF;
            CHARA(fighter)->asked |= 0x10000;
            Fighter_ClearBonus8(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 7, 0x20000) && !func_0020A700(fighter->side)) {
        Fighter_SetBit(fighter, 7, 0x20000, 0);
    }
    if (!Fighter_IsDown(fighter)) {
        if (!Fighter_IsBit(fighter, 13, 8)) {
            if (Fighter_IsBit(fighter, 0, 0x4000)) {
                func_00203810(fighter, func_0023FAB8(fighter));
                Fighter_SetBit(fighter, 15, 1, 1);
                if (FighterPad_IsPressed(fighter, 24)) {
                    func_00203810(fighter, 1000);
                }
                if (Fighter_HasKi(fighter, func_0023F9A0(fighter))) {
                    Fighter_SetBit(fighter, 0, 0x4000, 0);
                }
            } else if (!Fighter_IsBit(fighter, 8, 1)) {
                if (!Fighter_HasKi(fighter, func_0023F990(fighter)) && fighter->unkAC4[11] <= 0) {
                    value = CharaInfo_GetKiRefill(fighter);
                    if (Fighter_IsBit(fighter, 0, 0x1000)) {
                        value /= 2;
                    }
                    func_00203810(fighter, value);
                }
            }
            if (gBattle->setup.mode == 5 && !Fighter_IsBit(fighter, 8, 1)) {
                func_00203810(fighter, 1000);
            }
            if (func_00203C58(fighter, 0x80000000000)) {
                STATE(fighter)->timer[1]++;
                if (STATE(fighter)->timer[1] >= SECOND) {
                    STATE(fighter)->timer[1] = 0;
                    func_00203810(fighter, 1000);
                }
            } else if (func_00203C58(fighter, 0x20)) {
                STATE(fighter)->timer[1]++;
                if (STATE(fighter)->timer[1] >= SECOND) {
                    STATE(fighter)->timer[1] = 0;
                    func_00203810(fighter, 500);
                }
            }
        }
        if (!Fighter_IsBit(fighter, 13, 0x10)) {
            func_00203968(fighter, func_0023FB90(fighter));
            if (gBattle->setup.mode == 5) {
                func_00203968(fighter, 3333);
            }
        }
        if ((gFighterSys->flags & FIGHTERS_FLAG_10) && !(func_0023F430(fighter) & 0x80)) {
            value = Fighter_GetGauge(fighter)->ki - func_0023F990(fighter);
            if (value > 1000) {
                value = 1000;
            }
            if (value > 0 && Fighter_GetGauge(fighter)->unk1C == 0) {
                STATE(fighter)->timer[2]++;
                if (STATE(fighter)->timer[2] >= SECOND) {
                    STATE(fighter)->timer[2] = 0;
                    Fighter_TakeKi(fighter, value, 0);
                }
            }
        }
    }
    if (Fighter_IsBit(fighter, 9, 0x200000)) {
        return;
    }
    Fighter_UpdateBonus(fighter);
    func_0023B0C8(fighter);
    fighter->unk9B4 -= 200;
    min = func_00218128(fighter, 0) ? 50000 : 0;
    if (fighter->unkAC4[8] > 0 && min < fighter->unkAC4[8]) {
        min = fighter->unkAC4[8];
    }
    if (fighter->unk9B4 < min) {
        fighter->unk9B4 = min;
    }
    if (!(gBattle->setup.flags & 1)) {
        fighter->unk1188 += (s32)(100000.0f / (func_0023FCD8(fighter) * 30.0f));
        if (gBattle->setup.mode == 4 || gBattle->setup.mode == 5) {
            fighter->unk1188 += 1111;
        }
        if (fighter->unk1188 > KI_UNIT) {
            fighter->unk1188 = KI_UNIT;
        }
    }
    if ((gBattle->setup.mode == 4 || gBattle->setup.mode == 5) && !Fighter_IsBit(fighter, 6, 4)) {
        func_002037C8(fighter, 200);
    }
    if (!Fighter_IsDown(fighter)) {
        if (func_00203C58(fighter, 0x10)) {
            STATE(fighter)->timer[0]++;
            if (STATE(fighter)->timer[0] >= SECOND) {
                STATE(fighter)->timer[0] = 0;
                func_002037C8(fighter, 100);
            }
        } else if (func_00203C58(fighter, 8)) {
            STATE(fighter)->timer[0]++;
            if (STATE(fighter)->timer[0] >= SECOND * 3) {
                STATE(fighter)->timer[0] = 0;
                func_002037C8(fighter, 100);
            }
        }
    }
    STATE(fighter)->timer[3]++;
    if (STATE(fighter)->timer[3] >= SECOND * 3) {
        STATE(fighter)->timer[3] = 0;
    }
    STATE(fighter)->timer[4]++;
    if (STATE(fighter)->timer[4] >= SECOND) {
        STATE(fighter)->timer[4] = 0;
    }
    for (i = 0; i < fighter->memberNum; i++) {
        FighterMember *member;
        FighterGauge *gauge;

        if (i == fighter->unk1180) {
            continue;
        }
        member = Fighter_GetMember(fighter, i);
        gauge = &member->gauge;
        if (gauge->health <= 0) {
            continue;
        }
        if ((member->unk28 & 0x200000000) && STATE(fighter)->timer[3] == 0) {
            gauge->health += 100;
            if (gauge->health > gauge->healthMax) {
                gauge->health = gauge->healthMax;
            }
        }
        if ((member->unk28 & 0x400000000) && STATE(fighter)->timer[4] == 0) {
            gauge->unk24 += 1000;
            if (gauge->unk24 > KI_UNIT) {
                gauge->unk24 = KI_UNIT;
            }
        }
    }
}

/* One picture of a fighter: changes its state when needed and runs it. */
void Fighter_UpdateState(Fighter *fighter) {
    s32 next = NO_STATE;
    s32 state = Fighter_GetState(fighter);

    fighter->oldMotion = fighter->motion;
    next = Fighter_GetForcedState(fighter);
    if (next == NO_STATE) {
        if (D_003438E0[state].getNext != NULL) {
            next = D_003438E0[state].getNext(fighter);
        }
    }
    if (next != NO_STATE) {
        s32 subState = NO_STATE;

        if (D_003438E0[state].end != NULL) {
            D_003438E0[state].end(fighter, next);
        }
        func_002174F0(next, &next, &subState);
        Fighter_OnStateBegin(fighter, next);
        Fighter_TakeMotionTurn(fighter);
        FighterView_EndFlight(fighter);
        STATE(fighter)->unkC08 = NO_STATE;
        STATE(fighter)->state = next;
        STATE(fighter)->subState = subState;
        STATE(fighter)->oldState[STATE(fighter)->oldStateNum] = state;
        STATE(fighter)->oldStateNum++;
        if (STATE(fighter)->oldStateNum >= STATES_KEPT) {
            STATE(fighter)->oldStateNum = 0;
        }
        memset(STATE(fighter)->unk8C0, 0, 0x20);
        STATE(fighter)->unk9B0 = 0;
        STATE(fighter)->unkA1C = 0;
        STATE(fighter)->unk9C0 = 0;
        STATE(fighter)->unkA44 = 0;
        STATE(fighter)->unkA48 = 0.0f;
        STATE(fighter)->unkA4C = 0;
        Fighter_SetBit(fighter, 0, 0x80, 1);
        Fighter_SetBit(fighter, 5, 6, 0);
        Fighter_SetBit(fighter, 2, 0x70, 0);
        func_0021FAA8(fighter);
        if (D_003438E0[Fighter_GetState(fighter)].start != NULL) {
            D_003438E0[Fighter_GetState(fighter)].start(fighter);
        }
    } else {
        if (Fighter_IsBit(fighter, 2, 0x10)) {
            Fighter_TakeMotionTurn(fighter);
            if (fighter->nextMotion >= 0) {
                Fighter_StartMotion(fighter, fighter->nextMotion);
            }
        } else if (Fighter_IsBit(fighter, 2, 0x20)) {
            if (fighter->nextMotion >= 0) {
                func_001F9C10(fighter, fighter->nextMotion);
            }
        } else if (Fighter_IsBit(fighter, 2, 0x40)) {
            if (fighter->unk8EC >= 0) {
                func_001F9C90(fighter);
            }
        }
        Fighter_SetBit(fighter, 0, 0x80, 0);
    }
    if (Fighter_IsBit(fighter, 2, 8)) {
        func_0025F058(fighter->chara, fighter->unk8F0);
        Fighter_SetBit(fighter, 2, 8, 0);
        fighter->unk8F0 = 0.0f;
        CHARA(fighter)->motionTime -= CHARA(fighter)->motionStep;
        if (CHARA(fighter)->motionTime < 0.0f) {
            CHARA(fighter)->motionTime = 0.0f;
        }
    }
    STATE(fighter)->isKept = 0;
    Fighter_SetBit(fighter, 1, 0x1C000, 0);
    func_0021FAF8(fighter);
    if (D_003438E0[Fighter_GetState(fighter)].update != NULL) {
        D_003438E0[Fighter_GetState(fighter)].update(fighter);
    }
    STATE(fighter)->stateTime++;
    func_00217128(fighter);
    Fighter_UpdateHover(fighter);
    Fighter_CountTimes(fighter);
    if (Fighter_IsBit(fighter, 5, 0x20)) {
        sceVu0AddVector(PLACE(fighter)->pos, PLACE(fighter)->pos, fighter->unkBE0);
    }
    if (!Fighter_IsBit(fighter, 5, 2)) {
        Fighter_SetBit(fighter, 5, 8, 0);
    }
    Fighter_UpdateGauges(fighter);
    func_00214128(fighter);
    if (func_0020AB00(fighter->side)) {
        if (fighter->chara->contact.unk4[0] & 0x80) {
            func_00203310(fighter, 300, 0);
        }
        if (fighter->chara->contact.unk4[0] & 0x100) {
            func_00203310(fighter, 1000, 0);
        }
        if (fighter->chara->contact.unk4[0] & 0x200) {
            func_00203310(fighter, 1600, 0);
        }
    }
    if (Fighter_IsBit(fighter, 12, 0x40000)) {
        Fighter_SetBit(fighter, 12, 0x8000, 0);
        Fighter_SetBit(fighter, 12, 0x10000, 0);
        Fighter_SetBit(fighter, 12, 0x20000, 0);
        Fighter_SetBit(fighter, 12, 0x40000, 0);
        Fighter_SetBit(fighter, 12, 0x80000, 1);
    } else {
        Fighter_SetBit(fighter, 12, 0x80000, 0);
    }
    if (Fighter_IsBit(fighter, 10, 0x20)) {
        if (func_0023F440(fighter) == 4) {
            func_001FA380(fighter, func_001FA370(fighter) * 2.0f);
        } else {
            func_001FA380(fighter, func_001FA370(fighter) * 3.0f);
        }
    }
    if (STATE(fighter)->unk9C0 >= 0 && !FighterPad_IsHeld(fighter, STATE(fighter)->unk9C0)) {
        STATE(fighter)->unk9C0 = -1;
    }
    func_00213738(fighter);
    func_0025F5F8(fighter->chara);
    if (!(gBattle->setup.flags & 1) && !Fighter_IsBit(fighter, 9, 0x8000000) && func_00203118(fighter) >= 3) {
        if (FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 14)) {
            func_00203280(fighter);
            Fighter_SetBit(fighter, 15, 0x200000, 1);
        }
        if (FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 15)) {
            func_002031E0(fighter);
            Fighter_SetBit(fighter, 15, 0x400000, 1);
        }
    }
}
