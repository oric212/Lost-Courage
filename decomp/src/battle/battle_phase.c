#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_menu.h"
#include "battle/battle_phase.h"
#include "battle/battle_state.h"
#include "sys/adx.h"
#include "sys/pad.h"

#define PAD_START 8 /* guess */

/* What a fighter says to one opponent; -1: nothing special. */
typedef struct {
    s16 talk;
    s16 isSecond; /* the opponent speaks first */
    s16 win;
    s16 unk6;
} VoiceLine;

typedef struct {
    u8 unk0[4];
    s32 chara;
    u8 unk8[0x974];
    VoiceLine *lines; /* one for each opponent, or NULL */
    u8 unk980[0x17C00];
} PhaseChar; /* 0x18580, see BattleChar */

extern PhaseChar **D_00387A40;

s32 rand(void);
void func_0010B0C8(void);
void func_0010B158(void);
void func_0010B1E8(void);
void func_0010B278(void);
void func_0010B308(void);
void func_0010B398(void);
void func_0010B428(void);
void func_0010B490(void);
void func_0010B4F8(void);
void func_0010B568(void);
void func_0010B5D0(void);
void func_0010B638(void);
void func_0010B658(void);
s32 func_0020ADA0(s32 side);
s32 func_0020B328(s32 side);
s32 func_0020BF00(s32 side);
void func_0020CDC8(s32 side);
void func_0020CE20(s32 side);
void func_0020CE78(s32 side);
void func_0020CF28(s32 side);
s32 func_0025AB48(void);
s32 func_0025ABA8(void);
void func_0025AC40(void);
void func_0025ADB0(s32 a);
void func_0025ADD0(s32 side, s32 a);
s32 func_0025AF98(s32 scene);
void func_00267550(PhaseChar *chara, s32 a, s32 line);
void func_0027ABE8(f32 a);
void func_00284E68(s32 a, s32 b, f32 c);
void func_0028C3B0(s32 player);
s32 func_0028C648(void);
void func_0029BAC0(BattleTimer *timer, f32 seconds, f32 b, f32 c);
s32 func_0029BAF8(BattleTimer *timer);

s32 BattlePhaseDemo_Begin(BattlePhaseArg *arg) {
    arg->work.step = 0;
    gBattle->flags |= 0x200;
    return 1;
}

s32 BattlePhaseDemo_Update(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
            func_0025AF98(0);
            arg->work.step++;
            break;
        case 2:
            func_0025AF98(1);
            arg->work.step++;
            break;
        case 4:
            func_0025AF98(2);
            arg->work.step++;
            break;
        case 1:
        case 3:
        case 5:
        case 6:
            break;
    }
    return 0;
}

s32 BattlePhaseDemo_Next(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
        case 1:
            if (!func_0025AB48()) {
                func_0027ABE8(1.0f);
                arg->work.step++;
            }
            break;
        case 2:
        case 3:
            if (!func_0025AB48()) {
                func_0027ABE8(1.0f);
                arg->work.step++;
            }
            break;
        case 4:
        case 5:
            if (!func_0025AB48()) {
                arg->work.step++;
            }
            break;
        case 6:
            return 1;
    }
    if (arg->check != NULL && arg->check(arg->players)) {
        return 1;
    }
    return 0;
}

s32 BattlePhaseDemo_End(BattlePhaseArg *arg) {
    if (func_0025AB48()) {
        func_0025AC40();
    }
    func_0027ABE8(1.0f);
    return 1;
}

s32 BattlePhaseTalk_Begin(BattlePhaseArg *arg) {
    PhaseChar *c0;
    PhaseChar *c1;
    VoiceLine *lines0;
    VoiceLine *lines1;

    c0 = &(*D_00387A40)[0];
    c1 = &(*D_00387A40)[1];
    lines0 = c0->lines;
    lines1 = c1->lines;
    if (lines0 != NULL && lines1 != NULL && lines0[c1->chara].talk != -1) {
        if (lines0[c1->chara].isSecond == 0) {
            arg->work.talk.side[0] = 0;
            arg->work.talk.side[1] = 1;
            arg->work.talk.chara[0] = c0->chara;
            arg->work.talk.chara[1] = c1->chara;
            arg->work.talk.line[0] = lines0[c1->chara].talk + 6;
            arg->work.talk.line[1] = lines1[c0->chara].talk + 6;
        } else {
            arg->work.talk.side[0] = 1;
            arg->work.talk.side[1] = 0;
            arg->work.talk.chara[0] = c1->chara;
            arg->work.talk.chara[1] = c0->chara;
            arg->work.talk.line[0] = lines1[c0->chara].talk + 6;
            arg->work.talk.line[1] = lines0[c1->chara].talk + 6;
        }
    } else {
        arg->work.talk.side[0] = 0;
        arg->work.talk.side[1] = 1;
        arg->work.talk.chara[0] = c0->chara;
        arg->work.talk.chara[1] = c1->chara;
        arg->work.talk.line[0] = rand() % 2;
        arg->work.talk.line[1] = rand() % 2;
    }
    arg->work.step = 0;
    gBattle->flags |= 0x200;
    func_0029BAC0(&arg->work.talk.timer, 10.0f, 0.0f, 1.0f);
    return 1;
}

s32 BattlePhaseTalk_Update(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
            func_0020CDC8(arg->work.talk.side[0]);
            func_0029BAC0(&arg->work.talk.timer, 10.0f, 0.0f, 1.0f);
            func_0025ADD0(arg->work.talk.side[0], 0);
            AdxSe_Play(arg->work.talk.side[0], arg->work.talk.chara[0], arg->work.talk.line[0], 0, 0);
            func_00267550(&(*D_00387A40)[arg->work.talk.side[0]], 2, arg->work.talk.line[0]);
            arg->work.step++;
            break;
        case 2:
            func_0020CDC8(arg->work.talk.side[1]);
            func_0029BAC0(&arg->work.talk.timer, 10.0f, 0.0f, 1.0f);
            func_0025ADD0(arg->work.talk.side[1], 0);
            AdxSe_Play(arg->work.talk.side[1], arg->work.talk.chara[1], arg->work.talk.line[1], 0, 0);
            func_00267550(&(*D_00387A40)[arg->work.talk.side[1]], 2, arg->work.talk.line[1]);
            arg->work.step++;
            break;
        case 1:
        case 3:
        case 4:
            break;
    }
    return 1;
}

s32 BattlePhaseTalk_Next(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
        case 1:
            if (func_0020ADA0(arg->work.talk.side[0])) {
                if (AdxSe_GetStat(arg->work.talk.side[0]) == 5) {
                    func_0027ABE8(1.0f);
                    arg->work.step++;
                } else if (func_0029BAF8(&arg->work.talk.timer)) {
                    func_0027ABE8(1.0f);
                    arg->work.step++;
                }
            }
            break;
        case 2:
        case 3:
            if (func_0020ADA0(arg->work.talk.side[1])) {
                if (AdxSe_GetStat(arg->work.talk.side[1]) == 5) {
                    func_0027ABE8(1.0f);
                    arg->work.step++;
                } else if (func_0029BAF8(&arg->work.talk.timer)) {
                    arg->work.step++;
                }
            }
            break;
        case 4:
            return 2;
    }
    if (arg->check != NULL && arg->check(arg->players)) {
        AdxSe_Stop(0);
        AdxSe_Stop(1);
        func_00267550(&(*D_00387A40)[0], 0, 0);
        func_00267550(&(*D_00387A40)[1], 0, 0);
        return 2;
    }
    return 1;
}

s32 BattlePhaseTalk_End(BattlePhaseArg *arg) {
    func_0027ABE8(1.0f);
    func_0025AC40();
    func_0020CE20(arg->work.talk.side[0]);
    func_0020CE20(arg->work.talk.side[1]);
    return 1;
}

s32 BattlePhaseWin_Begin(BattlePhaseArg *arg) {
    PhaseChar *winner;
    PhaseChar *loser;
    VoiceLine *lines;
    VoiceLine *loserLines;
    s32 side;
    s32 other;

    side = BattleResult_Side1Won();
    other = side == 0;
    winner = &(*D_00387A40)[side];
    loser = &(*D_00387A40)[other];
    lines = winner->lines;
    loserLines = loser->lines;
    if (BattleResult_PlayerWon()) {
        if (lines == NULL || loserLines == NULL || func_0020B328(side) || func_0020B328(other)) {
            arg->work.talk.side[0] = side;
            if (func_0020B328(side)) {
                arg->work.talk.chara[0] = 22;
            } else {
                arg->work.talk.chara[0] = winner->chara;
            }
            arg->work.talk.line[0] = rand() % 2 + 3;
            arg->work.step = 0;
        } else if (lines[loser->chara].win != -1) {
            arg->work.talk.side[0] = side;
            arg->work.talk.chara[0] = winner->chara;
            arg->work.talk.line[0] = lines[loser->chara].win + 30;
            arg->work.step = 0;
        } else {
            arg->work.talk.side[0] = side;
            arg->work.talk.chara[0] = winner->chara;
            arg->work.talk.line[0] = rand() % 2 + 3;
            arg->work.step = 0;
        }
        func_0010B428();
    } else {
        arg->work.talk.side[0] = other;
        if (func_0020B328(other)) {
            arg->work.talk.chara[0] = 22;
        } else {
            arg->work.talk.chara[0] = loser->chara;
        }
        arg->work.step = 0;
        arg->work.talk.line[0] = 42;
        func_0010B490();
    }
    gBattle->flags |= 0x200;
    func_0029BAC0(&arg->work.talk.timer, 10.0f, 0.0f, 1.0f);
    func_0010B658();
    func_0010B638();
    return 1;
}

s32 BattlePhaseWin_Update(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
            if (BattleResult_PlayerWon()) {
                func_0020CE78(arg->work.talk.side[0]);
                func_0025ADD0(arg->work.talk.side[0], 1);
                func_0025ADB0(1);
            } else {
                func_0020CF28(arg->work.talk.side[0]);
                func_0025ADD0(arg->work.talk.side[0], 2);
            }
            func_0029BAC0(&arg->work.talk.timer, 10.0f, 0.0f, 1.0f);
            AdxSe_Play(arg->work.talk.side[0], arg->work.talk.chara[0], arg->work.talk.line[0], 0, 0);
            func_00267550(&(*D_00387A40)[arg->work.talk.side[0]], 2, arg->work.talk.line[0]);
            arg->work.step++;
            break;
        case 2:
            func_0029BAC0(&arg->work.talk.timer, 1.5f, 0.0f, 1.0f);
            arg->work.step++;
            break;
    }
    return 5;
}

s32 BattlePhaseWin_Next(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
        case 1:
            if (func_0020ADA0(arg->work.talk.side[0])) {
                if (AdxSe_GetStat(arg->work.talk.side[0]) == 5) {
                    arg->work.step = 2;
                } else if (func_0029BAF8(&arg->work.talk.timer)) {
                    arg->work.step = 2;
                }
            }
            break;
        case 2:
        case 3:
            if (func_0029BAF8(&arg->work.talk.timer)) {
                arg->work.step = 4;
            }
            break;
        case 4:
            return 6;
    }
    if (arg->check != NULL && arg->check(arg->players)) {
        AdxSe_Stop(arg->work.talk.side[0]);
        return 6;
    }
    return 5;
}

s32 BattlePhaseWin_End(BattlePhaseArg *arg) {
    AdxSe_Stop(0);
    AdxSe_Stop(1);
    func_00267550(&(*D_00387A40)[0], 0, 0);
    func_00267550(&(*D_00387A40)[1], 0, 0);
    return 1;
}

s32 BattlePhaseFight_Begin(BattlePhaseArg *arg) {
    gBattle->flags &= ~0x200;
    gBattle->flags &= ~0x400;
    func_0010B568();
    return 1;
}

s32 BattlePhaseFight_Update(BattlePhaseArg *arg) {
    return 3;
}

s32 BattlePhaseFight_Next(BattlePhaseArg *arg) {
    if (gBattle->setup.mode == 6) {
        if (BattlePlayers_CheckSkip(arg->players)) {
            Battle_SetWinner(8, 0x10);
        }
    } else {
        if (gBattle->setup.mode == 4 && func_0020BF00(0)) {
            func_0010B4F8();
        }
        if (!BattleMenu_Update(arg->players->pausedBy, 0)) {
            if (arg->check != NULL && arg->check(arg->players)) {
                gBattle->flags ^= 0x100;
                Adx_PauseVoices();
            }
        }
    }
    if (Battle_CheckEnd()) {
        if (gBattle->setup.mode == 6) {
            return 6;
        }
        return BattleResult_IsQuit() ? 6 : 4;
    }
    return 3;
}

s32 BattlePhaseFight_End(BattlePhaseArg *arg) {
    return 1;
}

s32 BattlePhaseOver_Begin(BattlePhaseArg *arg) {
    BattleResult *result;

    gBattle->flags |= 0x200;
    func_0029BAC0(&arg->work.wait.timer, 3.5f, 0.0f, 1.0f);
    if (BattleResult_IsKo()) {
        result = &gBattle->result;
        if (result->unk8[BattleResult_Side1Won()] & 0x4000000000000LL) {
            func_0010B278();
        } else {
            func_0010B1E8();
        }
    } else if (BattleResult_IsTimeUp()) {
        func_0010B308();
    } else if (BattleResult_IsRingOut()) {
        func_0010B398();
    }
    return 1;
}

s32 BattlePhaseOver_Update(BattlePhaseArg *arg) {
    return 4;
}

s32 BattlePhaseOver_Next(BattlePhaseArg *arg) {
    if (func_0029BAF8(&arg->work.wait.timer)) {
        return BattleResult_HasWinner() ? 5 : 6;
    }
    return 4;
}

s32 BattlePhaseOver_End(BattlePhaseArg *arg) {
    return 1;
}

s32 BattlePhaseReady_Begin(BattlePhaseArg *arg) {
    gBattle->flags |= 0x200;
    arg->work.step = 0;
    func_0029BAC0(&arg->work.wait.timer, 0.8f, 0.0f, 1.0f);
    func_0010B5D0();
    return 1;
}

s32 BattlePhaseReady_Update(BattlePhaseArg *arg) {
    return 2;
}

s32 BattlePhaseReady_Next(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
            if (func_0029BAF8(&arg->work.wait.timer)) {
                func_0010B0C8();
                gBattle->flags &= ~0x200;
                gBattle->flags |= 0x400;
                func_0029BAC0(&arg->work.wait.timer, 2.0f, 0.0f, 1.0f);
                arg->work.step++;
            }
            break;
        case 1:
            if (func_0029BAF8(&arg->work.wait.timer)) {
                return 3;
            }
            break;
    }
    return 2;
}

s32 BattlePhaseReady_End(BattlePhaseArg *arg) {
    func_0010B158();
    return 1;
}

s32 BattlePhaseMenu_Begin(BattlePhaseArg *arg) {
    gBattle->flags |= 0x200;
    if (BattleResult_IsQuit()) {
        func_00284E68(0, 0, 1.0f);
        func_0029BAC0(&arg->work.wait.timer, 1.2f, 0.0f, 1.0f);
        arg->work.step = 1;
    } else if (gBattle->setup.mode == 0) {
        arg->work.step = 0;
    } else {
        func_00284E68(0, 0, 1.0f);
        func_0029BAC0(&arg->work.wait.timer, 1.2f, 0.0f, 1.0f);
        arg->work.step = 1;
    }
    return 1;
}

s32 BattlePhaseMenu_Update(BattlePhaseArg *arg) {
    return 6;
}

s32 BattlePhaseMenu_Next(BattlePhaseArg *arg) {
    switch (arg->work.step) {
        case 0:
            arg->check(arg->players);
            BattleMenu_Update(arg->players->pausedBy, 1);
            if (BattleResult_IsQuit()) {
                func_00284E68(0, 0, 1.0f);
                func_0029BAC0(&arg->work.wait.timer, 1.2f, 0.0f, 1.0f);
                arg->work.step = 1;
            }
            break;
        case 1:
            if (func_0029BAF8(&arg->work.wait.timer)) {
                return BATTLE_PHASE_EXIT;
            }
            break;
    }
    return 6;
}

s32 BattlePhaseMenu_End(BattlePhaseArg *arg) {
    if (func_0025ABA8()) {
        func_0025AC40();
    }
    func_0025ADB0(0);
    return 1;
}

s32 BattlePlayers_CheckPause(BattlePlayers *players) {
    s32 i;

    if (func_0028C648()) {
        return 0;
    }
    for (i = 0; i < players->playerNum; i++) {
        if (gPad[i].pressed & PAD_START) {
            players->pausedBy = i;
            func_0028C3B0(i);
            return 1;
        }
    }
    return 0;
}

s32 BattlePlayers_CheckSkip(BattlePlayers *players) {
    s32 i;

    if (func_0028C648()) {
        return 0;
    }
    for (i = 0; i < players->playerNum; i++) {
        if (gPad[i].pressed & PAD_START) {
            return 1;
        }
    }
    return 0;
}

s32 BattlePlayers_ChooseWinner(BattlePlayers *players) {
    if (func_0028C648()) {
        return 0;
    }
    if (players->playerNum == 1) {
        players->pausedBy = 0;
    } else {
        players->pausedBy = BattleResult_Side1Won();
    }
    return 0;
}
