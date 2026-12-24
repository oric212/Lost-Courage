#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_state.h"
#include "battle/battle_task.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/pad.h"

typedef struct {
    u8 unk0[0xAF0];
    s32 unkAF0;
} ModelTestChar;

typedef struct {
    u8 unk0[8];
    ModelTestChar *chara;
    u8 unkC[0x38024];
    f32 unk38030;
    f32 unk38034;
    f32 unk38038;
} ModelTestView;

typedef struct {
    s32 unk0[3];
    s32 fileId;
    s32 unk10[5];
    void *data;
    s32 unk28[2];
} ModelTestDesc;

typedef struct {
    s32 unk0;
    f32 unk4;
    f32 unk8;
    f32 unkC;
} ModelTestCamera; /* guess */

typedef struct {
    s32 state;
    s32 fade; /* guess: 0..80 */
    void *data;
    ModelTestDesc desc;
    ModelTestCamera *camera; /* file 0x3C2D, one entry per character */
} ModelTest; /* 0x40 */

typedef struct {
    void (*unk0)(void); /* the phase's fifth function */
    s32 *unk4;
} BattlePhaseArg;

typedef s32 (*BattlePhaseFunc)(BattlePhaseArg *arg);

typedef struct {
    BattlePhaseFunc begin;
    BattlePhaseFunc update;
    BattlePhaseFunc next; /* returns the phase to go on with */
    BattlePhaseFunc end;
    void (*unk10)(void); /* passed to the other four */
} BattlePhase; /* 0x14 */

typedef struct {
    s32 phase;
    BattlePhaseArg arg;
    u8 unkC[0xF8];
    BattlePhase *table;
    s32 playerNum;
    s32 pausedBy;
    u8 unk110;
} BattleState; /* 0x114 */

extern ModelTestView *D_00387A40;

s32 func_00109BC8(BattlePhaseArg *arg);
s32 func_00109BE8(BattlePhaseArg *arg);
s32 func_00109C60(BattlePhaseArg *arg);
s32 func_00109D38(BattlePhaseArg *arg);
s32 func_00109D78(BattlePhaseArg *arg);
s32 func_00109F00(BattlePhaseArg *arg);
s32 func_0010A030(BattlePhaseArg *arg);
s32 func_0010A1A0(BattlePhaseArg *arg);
s32 func_0010A1E8(BattlePhaseArg *arg);
s32 func_0010A3B0(BattlePhaseArg *arg);
s32 func_0010A4D0(BattlePhaseArg *arg);
s32 func_0010A598(BattlePhaseArg *arg);
s32 func_0010A5F8(BattlePhaseArg *arg);
s32 func_0010A640(BattlePhaseArg *arg);
s32 func_0010A648(BattlePhaseArg *arg);
s32 func_0010A748(BattlePhaseArg *arg);
s32 func_0010A750(BattlePhaseArg *arg);
s32 func_0010A838(BattlePhaseArg *arg);
s32 func_0010A840(BattlePhaseArg *arg);
s32 func_0010A880(BattlePhaseArg *arg);
s32 func_0010A888(BattlePhaseArg *arg);
s32 func_0010A8E0(BattlePhaseArg *arg);
s32 func_0010A8E8(BattlePhaseArg *arg);
s32 func_0010A9B8(BattlePhaseArg *arg);
s32 func_0010A9D8(BattlePhaseArg *arg);
s32 func_0010AA80(BattlePhaseArg *arg);
s32 func_0010AA88(BattlePhaseArg *arg);
s32 func_0010AB40(BattlePhaseArg *arg);
void func_0010AB78(void);
void func_0010AC08(void);
void func_0010AC90(void);
void func_00106680(void);
void func_001066B8(s32 a);
void func_001066D0(void);
void func_00107740(void);
s32 func_001081E0(void);
void func_0010ACE0(void);
void func_0010AD18(void);
void func_0010AED8(void);
void func_0010AF00(void);
void func_0010AF08(void);
void func_0010B008(void);
void func_001F8760(BattleResult *result);
s32 func_0020A658(s32 side);
s32 func_0020A758(s32 side);
s32 func_0020AE88(s32 side);
s32 func_0020AF80(s32 side);
s32 func_0020B218(s32 side);
void func_0025A400(void);
void func_0025A468(void);
void func_0025C6B8(void);
void func_0025C740(void);
void func_0025C770(void);
void func_0025CB50(f32 a, f32 b, f32 c);
void func_0025CB70(f32 a, f32 b, f32 c);
void func_0025CB90(f32 a);
void func_0025CBA0(f32 a, f32 b);
void func_0025CBC8(s32 a);
void func_0025CC68(void);
void func_0025E0B8(s32 a, ModelTestChar *chara, ModelTestDesc *desc);
void func_0025E190(ModelTestChar *chara, s32 a);
void func_0025E2D0(s32 a);
void func_0025E5D8(void);
void func_0025FED8(ModelTestChar *chara, s32 a, s32 b, s32 c, s32 d);
void func_00260100(ModelTestChar *chara, f32 a);
void func_00260F80(void);
void func_00261B18(void);
void func_00261D10(void);
void func_00265BC8(void);
void func_00265D40(s32 side, s32 a, f32 b);
void func_00265EB8(s32 a);
void func_0027D7B8(s32 a);
void func_00280CD8(void);
void func_00280DE8(void);
void func_00284CD8(void);
void func_00284E68(s32 a, s32 b, f32 c);
u32 func_0028C648(void);
void func_00297FE0(s32 a, s32 b, s32 c, s32 d, s32 e);
void func_002A85B0(void);
void func_002A85D0(void);
void func_002A8648(void);
void func_002A8678(void);
void func_002A86E8(BattleTask *task, s32 (*func)(BattleTask *task), s32 a);

ModelTest *gModelTest = NULL;
BattleState *gBattleState = NULL;

/* Seconds, by the rule chosen in the set-up. The first one means no limit. */
s16 sTimeLimit[] = {-1, 60, 90, 120, 180, 45};

/* begin, update, next, end, and the function passed to them */
BattlePhase sPhases[7] = {
    { func_00109BC8, func_00109BE8, func_00109C60, func_00109D38, func_0010AC08 },
    { func_00109D78, func_00109F00, func_0010A030, func_0010A1A0, func_0010AC08 },
    { func_0010A888, func_0010A8E0, func_0010A8E8, func_0010A9B8, NULL },
    { func_0010A5F8, func_0010A640, func_0010A648, func_0010A748, func_0010AB78 },
    { func_0010A750, func_0010A838, func_0010A840, func_0010A880, NULL },
    { func_0010A1E8, func_0010A3B0, func_0010A4D0, func_0010A598, func_0010AC08 },
    { func_0010A9D8, func_0010AA80, func_0010AA88, func_0010AB40, func_0010AC90 },
};

/* Modes 1, 4 and 5: starts with phase 2. */
BattlePhase sPhasesShort[7] = {
    { NULL },
    { NULL },
    { func_0010A888, func_0010A8E0, func_0010A8E8, func_0010A9B8, NULL },
    { func_0010A5F8, func_0010A640, func_0010A648, func_0010A748, func_0010AB78 },
    { func_0010A750, func_0010A838, func_0010A840, func_0010A880, NULL },
    { NULL },
    { func_0010A9D8, func_0010AA80, func_0010AA88, func_0010AB40, func_0010AC90 },
};

/* Mode 6: the fight only. */
BattlePhase sPhasesFight[7] = {
    { NULL },
    { NULL },
    { NULL },
    { func_0010A5F8, func_0010A640, func_0010A648, func_0010A748, func_0010AB78 },
    { func_0010A750, func_0010A838, func_0010A840, func_0010A880, NULL },
    { NULL },
    { func_0010A9D8, func_0010AA80, func_0010AA88, func_0010AB40, func_0010AC90 },
};

void ModelTest_SetView(void) {
    D_00387A40->unk38030 = -0.687f;
    D_00387A40->unk38034 = -0.035f;
    D_00387A40->unk38038 = -0.726f;
}

s32 ModelTestTask_Load(BattleTask *task) {
    switch (task->state) {
    case 0:
        gModelTest->data = File_QueueAdd(task->unkC, gModelTest->data, 1);
        File_QueueStep(1);
        gBattle->flags |= 0x1000;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        task->state++;
        /* fallthrough */
    case 2:
        gBattle->flags &= ~0x1000;
        gModelTest->state++;
        return 1;
    default:
        return 1;
    }
}

#ifdef NON_MATCHING
/* The same instructions in another order: the constant -1 is loaded too early. */
s32 ModelTest_Load(s32 fileId) {
    BattleTask task;

    task.state = 0;
    task.unkC = fileId;
    task.voiceFile = -1;
    task.faceFile = -1;
    func_002A86E8(&task, ModelTestTask_Load, 0);
    return 0;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/battle_state", ModelTest_Load);
#endif

s32 ModelTest_Step(void) {
    ModelTest_SetView();
    func_00260F80();
    func_0025CBC8(0);
    func_00265BC8();
    func_00265D40(0, -1, 0.0f);
    func_00265EB8(0);
    if (gPad[0].pressed & 1) {
        func_0025CC68();
    }
    if (gPad[0].pressed & 0x3000) {
        func_00297FE0(0, 2, 0x40, 0x40, 1);
        return 1;
    }
    return 0;
}

void ModelTest_Init(void) {
    gBattle->flags &= ~0x8000;
    gBattle->flags &= ~0x100;
    gBattle->flags &= ~0x800;
    gBattle->flags &= ~0x1000;
    gBattle->flags &= ~0x2000;
    gBattle->flags &= ~0x200;
    gBattle->flags &= ~0x400;
    gBattle->flags &= ~1;
    gBattle->flags &= ~2;
    func_002A85D0();
    func_002A85B0();
    func_00261B18();
    func_0025A400();
    func_0025E2D0(2);
    func_00280CD8();
    func_0025C740();
    gModelTest = Mem_Alloc(sizeof(ModelTest));
    memset(gModelTest, 0, sizeof(ModelTest));
    gModelTest->data = Mem_Alloc(0xE9800);
    memset(gModelTest->data, 0, 0xE9800);
    gModelTest->camera = File_Load(0x3C2D);
}

void ModelTest_Exit(void) {
    Mem_Free(gModelTest->camera);
    Mem_Free(gModelTest->data);
    Mem_Free(gModelTest);
    gModelTest = NULL;
    func_0025A468();
    func_00280DE8();
    func_0025E5D8();
    func_00261D10();
    func_002A8648();
    func_0025C770();
}

void ModelTest_Update(void) {
    func_002A8678();
}

/* Loads, shows and leaves one character. Returns 1 at the end. */
s32 ModelTest_Show(s32 idx) {
    if (gModelTest->fade < 0) {
        gModelTest->fade = 0;
    }
    if (gModelTest->fade > 80) {
        gModelTest->fade = 80;
    }
    switch (gModelTest->state) {
    case 0:
        gBattle->flags &= ~0x100;
        func_0027D7B8(1);
        ModelTest_Load(idx * 9 + 0xACBB);
        gModelTest->fade = 0;
        gModelTest->state++;
        break;
    case 1:
        gModelTest->fade += 5;
        break;
    case 2:
        memset(&gModelTest->desc, 0, sizeof(ModelTestDesc));
        gModelTest->desc.fileId = 0xACD6;
        gModelTest->desc.data = gModelTest->data;
        func_0025E0B8(0, D_00387A40->chara, &gModelTest->desc);
        func_0025FED8(D_00387A40->chara, 7, 2, 1, 1);
        D_00387A40->chara->unkAF0 |= 0x20000000;
        D_00387A40->chara->unkAF0 |= 0x1000000;
        func_00260100(D_00387A40->chara, 1.0f);
        func_0025C6B8();
        func_0025CB50(0.0f, gModelTest->camera[idx].unk4, 0.0f);
        func_0025CB70(0.0f, 0.0f, 0.0f);
        func_0025CB90(gModelTest->camera[idx].unk8);
        func_0025CBA0(gModelTest->camera[idx].unkC, gModelTest->camera[idx].unk8);
        gModelTest->fade += 5;
        gModelTest->state++;
        break;
    case 3:
        if (ModelTest_Step()) {
            gModelTest->state++;
        }
        gModelTest->fade += 5;
        break;
    case 4:
        gModelTest->fade -= 5;
        if (gModelTest->fade < 0) {
            gModelTest->state++;
        }
        break;
    case 5:
        func_0025E190(D_00387A40->chara, 0);
        gModelTest->state = 0;
        return 1;
    }
    return 0;
}

/* Calls one of the four functions of a phase. */
s32 BattleState_Call(BattlePhaseFunc func, s32 phase) {
    void (*extra)(void);

    if (func == NULL) {
        return -1;
    }
    extra = gBattleState->table[phase].unk10;
    if (extra != NULL) {
        gBattleState->arg.unk0 = extra;
        gBattleState->arg.unk4 = &gBattleState->playerNum;
    } else {
        gBattleState->arg.unk0 = NULL;
        gBattleState->arg.unk4 = NULL;
    }
    return func(&gBattleState->arg);
}

void BattleState_Reset(void) {
    AdxSe_Stop(0);
    AdxSe_Stop(1);
    memset(gBattleState, 0, sizeof(BattleState));
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        gBattleState->playerNum = 2;
    } else {
        gBattleState->playerNum = 1;
    }
    switch (gBattle->setup.mode) {
    case 6:
        gBattleState->phase = 3;
        gBattleState->table = sPhasesFight;
        break;
    case 1:
    case 4:
    case 5:
        gBattleState->phase = 2;
        gBattleState->table = sPhasesShort;
        break;
    default:
        gBattleState->table = sPhases;
        break;
    }
    Battle_ClearResult();
    func_00106680();
    func_0010ACE0();
    BattleTime_Reset(&gBattle->result.time);
    BattleState_Call(gBattleState->table[gBattleState->phase].begin, gBattleState->phase);
}

void BattleState_Init(void) {
    gBattleState = Mem_Alloc(sizeof(BattleState));
    memset(gBattleState, 0, sizeof(BattleState));
    func_0010AD18();
    func_001066B8(0);
    BattleState_Reset();
}

void BattleState_Exit(void) {
    AdxSe_Stop(0);
    AdxSe_Stop(1);
    Battle_UpdateResult();
    Mem_Free(gBattleState);
    gBattleState = NULL;
    func_001066D0();
    func_0010AED8();
}

/* Pauses the battle when a player asks for it. */
s32 BattleState_CheckPause(void) {
    switch (func_0028C648()) {
    case 1:
        if (!(gBattle->flags & 0x100)) {
            gBattleState->pausedBy = 0;
            gBattle->flags ^= 0x100;
            Adx_PauseVoices();
        }
        break;
    case 2:
        if (!(gBattle->flags & 0x100)) {
            gBattleState->pausedBy = 1;
            gBattle->flags ^= 0x100;
            Adx_PauseVoices();
        }
        break;
    case 3:
        if (!(gBattle->flags & 0x100)) {
            gBattleState->pausedBy = 0;
            gBattle->flags ^= 0x100;
            Adx_PauseVoices();
        }
        break;
    case 0:
        return 0;
    }
    return 1;
}

void BattleState_Update(void) {
    if (gBattle->setup.mode != 6 && gBattleState->phase == 3) {
        BattleState_CheckPause();
    }
    BattleState_Call(gBattleState->table[gBattleState->phase].update, gBattleState->phase);
}

/* Goes on to the next phase when the present one says so. Returns 1 when the battle is to be left. */
s32 BattleState_Next(void) {
    s32 next;

    if (!gBattleState->unk110) {
        func_00284E68(0, 1, 1.0f);
        gBattleState->unk110 = 1;
    }
    next = BattleState_Call(gBattleState->table[gBattleState->phase].next, gBattleState->phase);
    if (next != gBattleState->phase) {
        BattleState_Call(gBattleState->table[gBattleState->phase].end, gBattleState->phase);
        gBattleState->phase = next;
        if (gBattleState->phase == BATTLE_PHASE_EXIT) {
            if (BattleResult_IsRetry() || (gBattle->setup.mode == 5 && BattleResult_IsRingOut())) {
                gBattle->flags |= BATTLE_FLAG_RETRY;
                return 0;
            }
            if (BattleResult_IsGivenUp()) {
                func_001F8760(Battle_GetResult());
            }
            return 1;
        }
        if (gBattleState->table[gBattleState->phase].begin == NULL) {
            gBattleState->phase = 6;
        }
        BattleState_Call(gBattleState->table[gBattleState->phase].begin, gBattleState->phase);
    }
    if (gBattle->setup.mode == 6) {
        func_0010B008();
        return 0;
    }
    func_0010AF00();
    if (!(gBattle->flags & 0x2000)) {
        func_0010AF08();
    }
    func_00284CD8();
    if (func_001081E0()) {
        func_00107740();
    }
    return 0;
}

s32 BattleState_GetPhase(void) {
    if (gBattle->flags & 0x1000000000000000) {
        return -1;
    }
    return gBattleState->phase;
}

BattleTime *Battle_GetTime(void) {
    return &gBattle->result.time;
}

BattleResult *Battle_GetResult(void) {
    return &gBattle->result;
}

s32 BattleState_IsPhase3(void) {
    if (gBattleState == NULL) {
        return 0;
    }
    return gBattleState->phase == 3;
}

s32 Battle_IsMode0(void) {
    return gBattle->setup.mode == 0;
}

/* Time is up, or both are down: picks the winner. */
void Battle_DecideWinner(BattleResult *result) {
    if (result->unk30[0] == result->unk30[1]) {
        if (result->unk8[0] & 0x400000000) {
            result->flags = 1;
        } else if (result->unk8[1] & 0x400000000) {
            result->flags = 2;
        } else if (Battle_IsMode0()) {
            result->flags = 4;
        } else if (rand() & 1) {
            result->flags = 1;
        } else {
            result->flags = 2;
        }
    } else if (result->unk30[0] > result->unk30[1]) {
        result->flags = 1;
    } else {
        result->flags = 2;
    }
}

void Battle_SetWinner(s32 flags, s32 flags2) {
    BattleResult *result;

    result = Battle_GetResult();
    result->flags = flags;
    result->flags2 = flags2;
}

/* Whether the battle has ended; fills in the result when it just did. */
#ifdef NON_MATCHING
/* Only which of the equal endings are shared differs. */
s32 Battle_CheckEnd(void) {
    BattleResult *result;

    result = Battle_GetResult();
    if (result->flags & 0xF) {
        return 1;
    }
    if (gBattle->flags & 0x100) {
        return 0;
    }
    if (BattleTime_Update(Battle_GetTime())) {
        func_001F8760(result);
        if (gBattle->setup.unk10 == 1) {
            result->flags = 1;
            result->flags2 = 4;
        } else {
            Battle_DecideWinner(result);
            result->flags2 = 4;
        }
        return 1;
    }
    if (func_0020A758(0) || func_0020A758(1)) {
        return 0;
    }
    if (func_0020B218(0) && func_0020AE88(1)) {
        func_001F8760(result);
        Battle_DecideWinner(result);
        result->flags2 = 8;
        return 1;
    }
    if (func_0020B218(1)) {
        func_001F8760(result);
        result->flags = 1;
        result->flags2 = 8;
        return 1;
    }
    if (func_0020B218(0)) {
        func_001F8760(result);
        result->flags = 2;
        result->flags2 = 8;
        return 1;
    }
    if (func_0020AE88(0) && func_0020AE88(1)) {
        func_001F8760(result);
        Battle_DecideWinner(result);
        result->flags2 = 1;
        return 1;
    }
    if (func_0020AE88(1)) {
        func_001F8760(result);
        result->flags = 1;
        result->flags2 = 1;
        return 1;
    }
    if (func_0020AE88(0)) {
        func_001F8760(result);
        result->flags = 2;
        result->flags2 = 1;
        return 1;
    }
    return 0;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/battle_state", Battle_CheckEnd);
#endif

s32 BattleResult_IsQuit(void) {
    if (Battle_GetResult()->flags & 8) {
        return 1;
    }
    return 0;
}

s32 BattleResult_IsRetry(void) {
    if (Battle_GetResult()->flags2 & 0x8000) {
        return 1;
    }
    return 0;
}

s32 BattleResult_HasWinner(void) {
    return (Battle_GetResult()->flags & 3) != 0;
}

s32 BattleResult_Side0Won(void) {
    BattleResult *result;

    result = Battle_GetResult();
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return 1;
    }
    if (result->flags & 1) {
        return 1;
    }
    return 0;
}

s32 BattleResult_Side1Won(void) {
    BattleResult *result;

    result = Battle_GetResult();
    if (result->flags & 1) {
        return 0;
    }
    if (result->flags & 2) {
        return 1;
    }
    return 0;
}

s32 BattleResult_IsKo(void) {
    return Battle_GetResult()->flags2 & 1;
}

s32 BattleResult_IsTimeUp(void) {
    return (Battle_GetResult()->flags2 >> 2) & 1;
}

s32 BattleResult_IsRingOut(void) {
    return (Battle_GetResult()->flags2 >> 3) & 1;
}

s32 BattleResult_IsGivenUp(void) {
    return (Battle_GetResult()->flags2 & 0xC0) != 0;
}

void BattleTime_Reset(BattleTime *time) {
    memset(time, 0, sizeof(BattleTime));
    time->left = sTimeLimit[gBattle->setup.unk8];
}

/* Counts one frame. Returns 1 when the time is up. */
s32 BattleTime_Update(BattleTime *time) {
    if (func_0020A658(0) || func_0020A658(1) || func_0020AF80(0) || func_0020AF80(1)) {
        return 0;
    }
    if (gBattle->flags & 0x2000) {
        return 0;
    }
    {
        s32 step[3] = {34, 32, 34}; /* three frames are 100 ms */
        s32 msec;

        msec = step[time->frame++ % 3];
        time->msec += msec;
        if (time->hour >= 9 && time->minute >= 59 && time->second >= 59 && time->msec >= 999) {
            time->hour = 9;
            time->minute = 59;
            time->second = 59;
            time->msec = 999;
        } else {
            if (time->msec >= 1000) {
                time->msec -= 1000;
                time->second++;
            }
            if (time->second >= 60) {
                time->second -= 60;
                time->minute++;
            }
            if (time->minute >= 60) {
                time->minute -= 60;
                time->hour++;
            }
        }
        if (gBattle->setup.unk8 == 0) {
            time->left = 0;
            return 0;
        }
        if (time->minute * 60 + time->second >= sTimeLimit[gBattle->setup.unk8]) {
            time->left = 0;
            return 1;
        }
        time->left = sTimeLimit[gBattle->setup.unk8] - (time->minute * 60 + time->second);
        return 0;
    }
}

s32 Battle_GetTimeLeft(void) {
    return Battle_GetTime()->left;
}
