#include "common.h"
#include "battle/battle_hud.h"
#include "battle/battle_main.h"
#include "battle/battle_menu.h"
#include "battle/battle_phase.h"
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

typedef s32 (*BattlePhaseFunc)(BattlePhaseArg *arg);

typedef struct {
    BattlePhaseFunc begin;
    BattlePhaseFunc update;
    BattlePhaseFunc next; /* returns the phase to go on with */
    BattlePhaseFunc end;
    s32 (*check)(BattlePlayers *players); /* passed to the other four */
} BattlePhase; /* 0x14 */

typedef struct {
    s32 phase;
    BattlePhaseArg arg;
    BattlePhase *table;
    BattlePlayers players;
    u8 unk110;
} BattleState; /* 0x114 */

extern ModelTestView *gCharaModels;

void Fighter_FillResult(BattleResult *result);
s32 func_0020A658(s32 side);
s32 func_0020A758(s32 side);
s32 Side_IsTeamOut(s32 side);
s32 func_0020AF80(s32 side);
s32 func_0020B218(s32 side);
void CamAnim_Init(void);
void CamAnim_Term(void);
void FreeCam_Reset(void);
void FreeCam_Init(void);
void FreeCam_Term(void);
void FreeCam_SetTarget(f32 a, f32 b, f32 c);
void FreeCam_SetAngle(f32 a, f32 b, f32 c);
void FreeCam_SetDist(f32 a);
void FreeCam_SetDistRange(f32 a, f32 b);
void FreeCam_Update(s32 a);
void FreeCam_ResetAngle(void);
void CharaModel_Load(s32 a, ModelTestChar *chara, ModelTestDesc *desc);
void CharaModel_Free(ModelTestChar *chara, s32 a);
void CharaWork_Init(s32 a);
void CharaWork_Term(void);
void CharaMotion_Play(ModelTestChar *chara, s32 a, s32 b, s32 c, s32 d);
void CharaMotion_SetSpeed(ModelTestChar *chara, f32 a);
void SceneModel_UpdateAll(void);
void ModelLoad_Clear(void);
void ModelLoad_Term(void);
void CharaDraw_Update(void);
void CharaDraw_SetViews(s32 side, s32 a, f32 b);
void CharaDraw_Draw(s32 a);
void Bloom_ClearTrail(s32 a);
void func_00280CD8(void);
void func_00280DE8(void);
void Curtain_StepLast(void);
void Curtain_Start(s32 a, s32 b, f32 c);
u32 Pad_GetMissing(void);
void Sound_Play(s32 a, s32 b, s32 c, s32 d, s32 e);
void TaskQueue_Clear(void);
void TaskQueue_Init(void);
void TaskQueue_Term(void);
void TaskQueue_Update(void);
void TaskQueue_Add(BattleTask *task, s32 (*func)(BattleTask *task), s32 a);

ModelTest *gModelTest = NULL;
BattleState *gBattleState = NULL;

/* Seconds, by the rule chosen in the set-up. The first one means no limit. */
s16 sTimeLimit[] = {-1, 60, 90, 120, 180, 45};

/* begin, update, next, end, and the function passed to them */
BattlePhase sPhases[7] = {
    { BattlePhaseDemo_Begin, BattlePhaseDemo_Update, BattlePhaseDemo_Next, BattlePhaseDemo_End, BattlePlayers_CheckSkip },
    { BattlePhaseTalk_Begin, BattlePhaseTalk_Update, BattlePhaseTalk_Next, BattlePhaseTalk_End, BattlePlayers_CheckSkip },
    { BattlePhaseReady_Begin, BattlePhaseReady_Update, BattlePhaseReady_Next, BattlePhaseReady_End, NULL },
    { BattlePhaseFight_Begin, BattlePhaseFight_Update, BattlePhaseFight_Next, BattlePhaseFight_End, BattlePlayers_CheckPause },
    { BattlePhaseOver_Begin, BattlePhaseOver_Update, BattlePhaseOver_Next, BattlePhaseOver_End, NULL },
    { BattlePhaseWin_Begin, BattlePhaseWin_Update, BattlePhaseWin_Next, BattlePhaseWin_End, BattlePlayers_CheckSkip },
    { BattlePhaseMenu_Begin, BattlePhaseMenu_Update, BattlePhaseMenu_Next, BattlePhaseMenu_End, BattlePlayers_ChooseWinner },
};

/* Modes 1, 4 and 5: starts with phase 2. */
BattlePhase sPhasesShort[7] = {
    { NULL },
    { NULL },
    { BattlePhaseReady_Begin, BattlePhaseReady_Update, BattlePhaseReady_Next, BattlePhaseReady_End, NULL },
    { BattlePhaseFight_Begin, BattlePhaseFight_Update, BattlePhaseFight_Next, BattlePhaseFight_End, BattlePlayers_CheckPause },
    { BattlePhaseOver_Begin, BattlePhaseOver_Update, BattlePhaseOver_Next, BattlePhaseOver_End, NULL },
    { NULL },
    { BattlePhaseMenu_Begin, BattlePhaseMenu_Update, BattlePhaseMenu_Next, BattlePhaseMenu_End, BattlePlayers_ChooseWinner },
};

/* Mode 6: the fight only. */
BattlePhase sPhasesFight[7] = {
    { NULL },
    { NULL },
    { NULL },
    { BattlePhaseFight_Begin, BattlePhaseFight_Update, BattlePhaseFight_Next, BattlePhaseFight_End, BattlePlayers_CheckPause },
    { BattlePhaseOver_Begin, BattlePhaseOver_Update, BattlePhaseOver_Next, BattlePhaseOver_End, NULL },
    { NULL },
    { BattlePhaseMenu_Begin, BattlePhaseMenu_Update, BattlePhaseMenu_Next, BattlePhaseMenu_End, BattlePlayers_ChooseWinner },
};

void ModelTest_SetView(void) {
    gCharaModels->unk38030 = -0.687f;
    gCharaModels->unk38034 = -0.035f;
    gCharaModels->unk38038 = -0.726f;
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
    TaskQueue_Add(&task, ModelTestTask_Load, 0);
    return 0;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/battle_state", ModelTest_Load);
#endif

s32 ModelTest_Step(void) {
    ModelTest_SetView();
    SceneModel_UpdateAll();
    FreeCam_Update(0);
    CharaDraw_Update();
    CharaDraw_SetViews(0, -1, 0.0f);
    CharaDraw_Draw(0);
    if (gPad[0].pressed & 1) {
        FreeCam_ResetAngle();
    }
    if (gPad[0].pressed & 0x3000) {
        Sound_Play(0, 2, 0x40, 0x40, 1);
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
    TaskQueue_Init();
    TaskQueue_Clear();
    ModelLoad_Clear();
    CamAnim_Init();
    CharaWork_Init(2);
    func_00280CD8();
    FreeCam_Init();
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
    CamAnim_Term();
    func_00280DE8();
    CharaWork_Term();
    ModelLoad_Term();
    TaskQueue_Term();
    FreeCam_Term();
}

void ModelTest_Update(void) {
    TaskQueue_Update();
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
        Bloom_ClearTrail(1);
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
        CharaModel_Load(0, gCharaModels->chara, &gModelTest->desc);
        CharaMotion_Play(gCharaModels->chara, 7, 2, 1, 1);
        gCharaModels->chara->unkAF0 |= 0x20000000;
        gCharaModels->chara->unkAF0 |= 0x1000000;
        CharaMotion_SetSpeed(gCharaModels->chara, 1.0f);
        FreeCam_Reset();
        FreeCam_SetTarget(0.0f, gModelTest->camera[idx].unk4, 0.0f);
        FreeCam_SetAngle(0.0f, 0.0f, 0.0f);
        FreeCam_SetDist(gModelTest->camera[idx].unk8);
        FreeCam_SetDistRange(gModelTest->camera[idx].unkC, gModelTest->camera[idx].unk8);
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
        CharaModel_Free(gCharaModels->chara, 0);
        gModelTest->state = 0;
        return 1;
    }
    return 0;
}

/* Calls one of the four functions of a phase. */
s32 BattleState_Call(BattlePhaseFunc func, s32 phase) {
    s32 (*check)(BattlePlayers *players);

    if (func == NULL) {
        return -1;
    }
    check = gBattleState->table[phase].check;
    if (check != NULL) {
        gBattleState->arg.check = check;
        gBattleState->arg.players = &gBattleState->players;
    } else {
        gBattleState->arg.check = NULL;
        gBattleState->arg.players = NULL;
    }
    return func(&gBattleState->arg);
}

void BattleState_Reset(void) {
    AdxSe_Stop(0);
    AdxSe_Stop(1);
    memset(gBattleState, 0, sizeof(BattleState));
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        gBattleState->players.playerNum = 2;
    } else {
        gBattleState->players.playerNum = 1;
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
    BattleMenu_Reset();
    BattleHud_Reset();
    BattleTime_Reset(&gBattle->result.time);
    BattleState_Call(gBattleState->table[gBattleState->phase].begin, gBattleState->phase);
}

void BattleState_Init(void) {
    gBattleState = Mem_Alloc(sizeof(BattleState));
    memset(gBattleState, 0, sizeof(BattleState));
    BattleHud_Init();
    BattleMenu_Init(0);
    BattleState_Reset();
}

void BattleState_Exit(void) {
    AdxSe_Stop(0);
    AdxSe_Stop(1);
    Battle_UpdateResult();
    Mem_Free(gBattleState);
    gBattleState = NULL;
    BattleMenu_Exit();
    BattleHud_Exit();
}

/* Pauses the battle when a player asks for it. */
s32 BattleState_CheckPause(void) {
    switch (Pad_GetMissing()) {
    case 1:
        if (!(gBattle->flags & 0x100)) {
            gBattleState->players.pausedBy = 0;
            gBattle->flags ^= 0x100;
            Adx_PauseVoices();
        }
        break;
    case 2:
        if (!(gBattle->flags & 0x100)) {
            gBattleState->players.pausedBy = 1;
            gBattle->flags ^= 0x100;
            Adx_PauseVoices();
        }
        break;
    case 3:
        if (!(gBattle->flags & 0x100)) {
            gBattleState->players.pausedBy = 0;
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
        Curtain_Start(0, 1, 1.0f);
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
                Fighter_FillResult(Battle_GetResult());
            }
            return 1;
        }
        if (gBattleState->table[gBattleState->phase].begin == NULL) {
            gBattleState->phase = 6;
        }
        BattleState_Call(gBattleState->table[gBattleState->phase].begin, gBattleState->phase);
    }
    if (gBattle->setup.mode == 6) {
        BattleHud_DrawBars();
        return 0;
    }
    BattleHud_Update();
    if (!(gBattle->flags & 0x2000)) {
        BattleHud_Draw();
    }
    Curtain_StepLast();
    if (Menu_IsDirty()) {
        Menu_Draw();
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
        Fighter_FillResult(result);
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
    if (func_0020B218(0) && Side_IsTeamOut(1)) {
        Fighter_FillResult(result);
        Battle_DecideWinner(result);
        result->flags2 = 8;
        return 1;
    }
    if (func_0020B218(1)) {
        Fighter_FillResult(result);
        result->flags = 1;
        result->flags2 = 8;
        return 1;
    }
    if (func_0020B218(0)) {
        Fighter_FillResult(result);
        result->flags = 2;
        result->flags2 = 8;
        return 1;
    }
    if (Side_IsTeamOut(0) && Side_IsTeamOut(1)) {
        Fighter_FillResult(result);
        Battle_DecideWinner(result);
        result->flags2 = 1;
        return 1;
    }
    if (Side_IsTeamOut(1)) {
        Fighter_FillResult(result);
        result->flags = 1;
        result->flags2 = 1;
        return 1;
    }
    if (Side_IsTeamOut(0)) {
        Fighter_FillResult(result);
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

s32 BattleResult_PlayerWon(void) {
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
