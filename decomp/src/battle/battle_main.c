#include "common.h"
#include "battle/battle_main.h"
#include "battle/effect.h"
#include "battle/battle_scene.h"
#include "battle/battle_state.h"
#include "battle/battle_task.h"
#include "battle/com.h"
#include "game/game_work.h"
#ifdef BT2_PC
#include "gfx/look.h"
#include "gfx/sprite.h"
#include "pc_settings.h"
#endif
#include "game/save_data.h"
#include "sys/adx.h"
#include "sys/file.h"

/* Setting up a battle, its main loop and its end. */

typedef struct {
    u8 unk0[0x254];
    s32 unk254;
    u8 unk258[0x6C];
    f32 unk2C4;
} BattleView; /* guess: what one half of the screen shows */

typedef struct {
    u8 unk0[0x600];
    BattleView *view;
} BattleViewWork;

/* One fighter in battle. */
typedef struct {
    u8 unk0[0xE5C];
    u8 unkE5C;
    u8 unkE5D[0x6D7];
    s32 unk1534;
    u8 unk1538[0x17048];
} BattleChar; /* 0x18580 */

extern BattleViewWork *gBattleView;
extern BattleChar **gCharaModels;

void Fighter_InitAll(void);
void Fighter_Init(s32 a);
void Fighter_Term(void);
void Fighter_Update(void);
void Fighter_PostUpdate(void);
void Fighter_FinishUpdate(void);
void Fighter_UpdateSounds(void);
void func_001F86F8(void);
s32 Side_IsInBeamStruggle(s32 side);
BattleChar *Fighter_GetOfView(s32 side);
void DropItem_Reset(void);
void DropItem_Init(void);
void DropItem_Term(void);
void DropItem_Update(void);
void Sim_Reset(void);
void Sim_Init(void);
void Sim_Term(void);
void Sim_Update(void);
void CamAnim_Reset(void);
void CamAnim_Init(void);
void CamAnim_Term(void);
s32 CamAnim_Update(void);
s32 CamAnim_CheckOn(void);
void BattleView_Reset(void);
void BattleView_Init(void);
void BattleView_Term(void);
void BattleView_Select(s32 side);
void BattleView_SetHalf(s32 side);
void BattleView_Load(void);
void BattleView_Update(s32 a);
s32 BattleView_GetFirst(void);
void CharaWork_Init(s32 a);
void CharaWork_Term(void);
void SceneModel_UpdateAll(void);
void ModelLoad_Term(void);
void SceneModel_Create(u16 kind, u16 idx, u16 desc);
void CharaDraw_Update(void);
void CharaDraw_SetViews(s32 side, s32 a, f32 b);
void CharaDraw_Draw(s32 a);
void Movie_Open(void *dst, u32 *src, void *picture);
void Gfx_ShowFrame(void);
void Gfx_WaitFrame(void);
void GsReg_SetScissor(s32 left, s32 right, s32 top, s32 bottom);
void Stage_Reset(void);
void Stage_InitFile(void);
void Stage_Term(void);
void Stage_MarkSeen(BattleView *view);
void Stage_Draw(BattleView *view);
void Stage_Update(void);
void Packet_Init(void);
void Packet_Term(void);
void Packet_Send(void);
void PostFx_Reset(void);
void PostFx_Init(void);
void PostFx_Term(void);
void PostFx_Update(void);
void PostFx_DrawStage(void);
void PostFx_UpdateFade(void);
void PostFx_DrawViews(void);
void PostFx_DrawLast(void);
void Curtain_Reset(void);
void Curtain_Init(void);
void VifList_Send(void);
void VifList_Reset(void);
void SpuMem_Pop(void);
void Pad_Update(void);
void Sound_Update(void);
void Sound_StopAll(void);
void Sound_FreeBank(void);
void func_00298158(s32 a);
void Loading_RunSequence(void);
void Text_InitDefault(s32 a);
void Text_Draw(void);
void PadMissing_Draw(void);
void TaskQueue_Clear(void);
void TaskQueue_Init(void);
void TaskQueue_Term(void);
s32 TaskQueue_Update(void);

BattleWork *gBattle = NULL;
GameWork *gGameWork = NULL;
u8 gBattleFlagA8 = 0;
u8 gBattleFilesLoaded = 0;
s32 gFileLoadStep = 0; /* only used by the menus, from 0x249E50 on */

/* Clears set-up, sides, result and isReady. */
void Battle_ClearSetup(void) {
    memset(&gBattle->setup, 0, 0x420);
}

void Battle_ClearResult(void) {
    memset(&gBattle->result, 0, sizeof(BattleResult));
}

void Battle_SetSetup(s32 mode, s32 bgm, s32 c, s32 d, s32 rule, s32 stage) {
    BattleSetup *setup;

    setup = &gBattle->setup;
    setup->mode = mode;
    setup->bgm = bgm;
    setup->unk8 = c;
    setup->unkC = d;
    setup->unk10 = rule;
    setup->stage = stage;
    setup->stageLoaded = stage;
}

BattleSide *Battle_GetSide(s32 side) {
    return &gBattle->side[side];
}

void Battle_SetSide(s32 side, s32 memberNum, u8 c, s32 current) {
    BattleSide *p;

    p = Battle_GetSide(side);
    p->memberNum = memberNum;
    p->current = current;
    p->unk1C4 = c;
}

void Battle_SetMember(BattleMember *member, s32 chara, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6, s32 a7, s32 a8, s32 a9,
                      s32 a10, s32 a11, s32 a12, s32 a13, s64 a14, s32 a15, s32 a16, s32 a17) {
    memset(member, 0, sizeof(BattleMember));
    member->chara = chara;
    member->unk4 = a2;
    member->unk8 = a3;
    member->unkC = a4;
    member->unk10 = a5;
    member->unk14 = a6;
    member->unk18 = a7;
    member->unk1C = a8;
    member->unk20 = a9;
    member->unk24 = a10;
    member->unk28 = a11;
    member->unk2C = a12;
    member->unk30 = a13;
    member->unk38 = a14;
    member->unk44 = a15;
    member->unk48 = a16;
    member->unk40 = a17;
}

void Battle_FinishSetup(void) {
    BattleSetup *setup;
    BattleSide *side;
    s32 i;
    s32 j;

    setup = &gBattle->setup;
    memset(&gBattle->result, 0, sizeof(BattleResult));
    setup->flags = 0;
    if (setup->unk10 == 2) {
        setup->flags = 1;
    }
    if (setup->unk10 == 3) {
        setup->flags |= 2;
    }
    for (i = 0; i < BATTLE_SIDES; i++) {
        side = &gBattle->side[i];
        side->charaLoaded = side->chara = side->member[side->current].chara;
        for (j = 0; j < side->memberNum; j++) {
        }
    }
    if (setup->mode == 0) {
        if (gSaveData->unk81C == 0) {
            setup->unk18 = rand() % 4 + 8;
        }
    } else if (setup->mode == 1) {
        for (i = 0; i < 7; i++) {
            if (gSaveData->unk24C0[i].unk2 == 0) {
                setup->unk18 = i + 1;
                break;
            }
        }
    }
    gBattle->isReady = 1;
}

void Battle_UpdateResult(void) {
    BattleSetup *setup;
    BattleResult *result;

    setup = &gBattle->setup;
    result = &gBattle->result;
    if (setup->mode == 6) {
        memset(result, 0, sizeof(BattleResult));
        return;
    }
    if (result->flags2 & 0x40) {
        result->flags |= 2;
    }
    if (result->flags2 & 0x80) {
        result->flags |= 1;
    }
    if (!(result->flags & 8)) {
        if (setup->flags & 2) {
            if (result->flags & 1) {
                result->flags2 |= 0x10000;
            }
            result->flags = 1;
        } else if (result->flags & 1) {
            result->flags2 |= 0x10000;
        }
    }
}

void Battle_SetResult(s32 flags, s32 flags2) {
    BattleResult *result;

    result = &gBattle->result;
    result->flags = flags;
    result->flags2 = flags2;
}

s32 Battle_GetResultFlag3(void) {
    return (gBattle->result.flags >> 3) & 1;
}

s32 Battle_GetResultFlag14(void) {
    return (gBattle->result.flags2 >> 14) & 1;
}

void Battle_SetSetup18(s32 value) {
    gBattle->setup.unk18 = value;
}

s32 Battle_GetSetup18(void) {
    return gBattle->setup.unk18;
}

/* `player` 1: a player, others: the computer, with a level for the whole team. */
void Battle_SetSideCpu(s32 side, u8 player, s32 level) {
    BattleSide *p;
    s32 i;

    p = Battle_GetSide(side);
    p->isCpu = player != 1;
    for (i = 0; i < p->memberNum; i++) {
        p->member[i].unk8 = level;
    }
}

void Battle_GetSideCpu(s32 side, u8 *player, s32 *level) {
    BattleSide *p;

    p = Battle_GetSide(side);
    *player = p->isCpu != 1;
    *level = p->member[0].unk8;
}

/* In team battles every member shows the picture loaded for it. */
void Battle_ResetFaces(void) {
    BattleSide *side;
    s32 i;
    s32 j;

    for (i = 0; i < BATTLE_SIDES; i++) {
        side = Battle_GetSide(i);
        if (side->memberNum >= 2) {
            for (j = 0; j < side->memberNum; j++) {
                side->member[j].face = side->member[j].faceFile;
            }
        }
    }
}

void Battle_LoadFaces(void) {
    BattleSide *side;
    s32 i;
    s32 j;
    s32 id;

    for (i = 0; i < BATTLE_SIDES; i++) {
        side = Battle_GetSide(i);
        for (j = 0; j < BATTLE_TEAM_MAX; j++) {
            side->member[j].faceFile = Mem_Alloc(0x1000);
            side->member[j].faceWork = Mem_Alloc(0x1000);
        }
    }
    for (i = 0; i < BATTLE_SIDES; i++) {
        side = Battle_GetSide(i);
        if (side->memberNum >= 2) {
            for (j = 0; j < side->memberNum; j++) {
                id = side->member[j].chara / 9 * 2;
                if (i == 1) {
                    id++;
                }
                side->member[j].faceFile = File_QueueAdd(id + 0x3CC2, side->member[j].faceFile, 0);
            }
        }
    }
    Battle_ResetFaces();
}

void Battle_FreeFaces(void) {
    BattleSide *side;
    s32 i;
    s32 j;

    for (i = 0; i < BATTLE_SIDES; i++) {
        side = Battle_GetSide(i);
        for (j = 0; j < BATTLE_TEAM_MAX; j++) {
            if (side->member[j].faceFile != NULL) {
                Mem_Free(side->member[j].faceFile);
                side->member[j].faceFile = NULL;
            }
            if (side->member[j].faceWork != NULL) {
                Mem_Free(side->member[j].faceWork);
                side->member[j].faceWork = NULL;
            }
        }
    }
}

void Battle_InitFiles(void) {
    BattleFiles *files;

    files = &gBattle->files;
    memset(files, 0, sizeof(BattleFiles));
    files->unk0 = File_Load(0x542);
    files->unk8 = Mem_Alloc(0x5000);
    files->unkC = Mem_Alloc(0x12C800);
    files->unk4 = Mem_Alloc(0x1000);
}

void Battle_InitWork(void) {
    s32 i;

    gBattle = Mem_Alloc(sizeof(BattleWork));
    memset(gBattle, 0, sizeof(BattleWork));
    gGameWork = Mem_Alloc(sizeof(GameWork));
    memset(gGameWork, 0, sizeof(GameWork));
    gGameWork->fileBase = 0x544;
    gGameWork->unk14 = Mem_Alloc(0x6800);
    gGameWork->unk14 = File_Load(gGameWork->fileBase + 0x16);
    Battle_InitFiles();
    Text_InitDefault(1);
    Curtain_Init();
    gGameWork->archive = File_Load(gGameWork->fileBase);
    gGameWork->unkC = Mem_Alloc(0x28);
    Movie_Open(gGameWork->unkC, gGameWork->archive + (gGameWork->archive[2] >> 2), 0);
    gGameWork->unk1C = 1;
    gGameWork->flags |= GAME_FLAG_40;
    for (i = 0; i < 5; i++) {
        gGameWork->unk390[i] = 0;
        gGameWork->unk3A4[i] = 1;
    }
    gGameWork->unk4D0 = Mem_Alloc(0xB28);
    gGameWork->unk4D4 = Mem_Alloc(0x90C);
}

void Battle_SetFlagA8(void) {
    gBattleFlagA8 = 1;
}

void Battle_ClearFlagA8(void) {
    gBattleFlagA8 = 0;
}

s32 Battle_IsFlagA8Clear(void) {
    return gBattleFlagA8 == 0;
}

/* Everything in the work area but the loaded files. */
void GameWork_Reset(void) {
    s32 i;

    if (gGameWork != NULL) {
        gGameWork->unk28 = 0;
        memset(&gGameWork->unk2C, 0, sizeof(gGameWork->unk2C));
        memset(gGameWork->unk40, 0, sizeof(gGameWork->unk40));
        memset(gGameWork->unk88, 0, sizeof(gGameWork->unk88));
        memset(gGameWork->unk390, 0, 0xE8);
        memset(&gGameWork->unk478, 0, sizeof(gGameWork->unk478));
        memset(&gGameWork->edit, 0, sizeof(gGameWork->edit));
        memset(gGameWork->unk4B4, 0, sizeof(gGameWork->unk4B4));
        gGameWork->unk4C0 = 0;
        gGameWork->unk4C4 = 0;
        for (i = 0; i < 5; i++) {
            gGameWork->unk390[i] = 0;
            gGameWork->unk3A4[i] = 1;
        }
    }
}

/* Files 0x3C29, 0x3C2A and 0x3C2C, once. */
void Battle_LoadFiles(void) {
    BattleFiles *files;

    files = &gBattle->files;
    if (gBattleFilesLoaded != 1) {
        File_ResetQueue();
        files->unk8 = File_QueueAdd(0x3C29, files->unk8, 1);
        files->unkC = File_QueueAdd(0x3C2A, files->unkC, 0);
        files->unk4 = File_QueueAdd(0x3C2C, files->unk4, 0);
        File_QueueStep(1);
        while (!File_QueueStep(0)) {
        }
        File_ResetQueue();
        gBattleFilesLoaded = 1;
    }
}

void Battle_FreeWork(void) {
    BattleWork *work;

    work = gBattle;
    Mem_Free(work->archive);
    Mem_Free(work->unk4);
    work->unk4 = NULL;
    Mem_Free(work->unk24);
    Mem_Free(work->unkC);
    if (work->unk30 != NULL) {
        Mem_Free(work->unk30);
    }
    if (work->unk2C != NULL) {
        Mem_Free(work->unk2C);
        work->unk2C = NULL;
    }
    ModelLoad_Term();
    Battle_FreeFaces();
}

void Battle_InitScene(void) {
    Stage_InitFile();
    CharaWork_Init(0);
    SceneModel_Create(0, 0, 0);
    SceneModel_Create(0, 1, 1);
    Fighter_Init(2);
    Com_Init(2);
    BattleView_Init();
    CamAnim_Init();
    PostFx_Init();
    Packet_Init();
    BattleState_Init();
    Sim_Init();
    DropItem_Init();
    BtlScene_Init(0);
    gBattle->unkB0 = gBattle->archive + (gBattle->archive[2] >> 2);
    gBattle->unkB4 = gBattle->archive + (gBattle->archive[4] >> 2);
    gBattle->unk2C = NULL;
}

/* Puts everything back to the start of the battle; reads only the fighters and the stage that changed. */
void Battle_Restart(void) {
    BattleWork *work;
    s32 loaded;
    s32 i;

    work = gBattle;
    loaded = 0;
    gBattle->flags &= ~0x8000;
    gBattle->flags &= ~0x100;
    gBattle->flags &= ~0x800;
    gBattle->flags &= ~0x1000;
    gBattle->flags &= ~0x2000;
    File_ResetQueue();
    BtlScene_Reset(0);
    if (work->unk2C != NULL) {
        Mem_Free(work->unk2C);
        work->unk2C = NULL;
    }
    TaskQueue_Clear();
    for (i = 0; i < BATTLE_SIDES; i++) {
        /* The original shifts flags2 where a test of bit i was probably meant. */
        if ((gBattle->side + i)->chara != (gBattle->side + i)->charaLoaded || (*gCharaModels)[i].unkE5C != 0 ||
            (gBattle->flags2 << (1 << i)) != 0) {
            loaded |= 1 << (i + 1);
            Battle_RestoreFighter(i, (gBattle->side + i)->chara);
            (gBattle->side + i)->charaLoaded = (gBattle->side + i)->chara;
        }
    }
    if (gBattle->setup.stage != gBattle->setup.stageLoaded) {
        loaded |= 1;
        Battle_ReloadStage(gBattle->setup.stage);
        gBattle->setup.stageLoaded = gBattle->setup.stage;
    }
    if (loaded) {
        Loading_RunSequence();
    }
    if (!(loaded & 1)) {
        Stage_Reset();
    }
    SceneModel_Create(0, 0, 0);
    SceneModel_Create(0, 1, 1);
    Fighter_InitAll();
    Com_ResetAll();
    BattleView_Reset();
    CamAnim_Reset();
    BtlScene_Reset(loaded != 0);
    PostFx_Reset();
    BattleState_Reset();
    DropItem_Reset();
    Sim_Reset();
    TaskQueue_Clear();
    Curtain_Reset();
    Battle_ResetFaces();
}

void Battle_ExitScene(void) {
    DropItem_Term();
    Sim_Term();
    Stage_Term();
    PostFx_Term();
    BattleView_Term();
    CamAnim_Term();
    BtlScene_Term();
    Com_Term();
    Fighter_Term();
    CharaWork_Term();
    Packet_Term();
    BattleState_Exit();
    Curtain_Reset();
}

void Battle_Begin(void) {
    memset(gBattle, 0, 0x70);
    Battle_FinishSetup();
    Sound_StopAll();
    TaskQueue_Clear();
    Battle_LoadSounds(gBattle->setup.stageLoaded, gBattle->side[0].charaLoaded, gBattle->side[1].charaLoaded);
    Battle_LoadAll();
    Loading_RunSequence();
    Battle_InitScene();
}

void Battle_End(void) {
    Adx_StopAll();
    Sound_FreeBank();
    Sound_FreeBank();
    Sound_FreeBank();
    Sound_FreeBank();
    SpuMem_Pop();
    Battle_ExitScene();
    Battle_FreeWork();
    Sound_StopAll();
    func_00298158(0);
    VifList_Reset();
}

void Battle_Retry(void) {
    VifList_Reset();
    Adx_StopAll();
    Sound_StopAll();
    Battle_Restart();
    Bgm_Play(gBattle->setup.bgm + 0x3E1F);
    gBattle->flags &= ~0x8000;
    gBattle->flags &= ~0x100;
    gBattle->flags &= ~0x800;
    gBattle->flags &= ~0x1000;
    gBattle->flags &= ~0x2000;
    gBattle->flags2 &= ~1;
    gBattle->flags2 &= ~2;
}

/* One frame of the game's logic. Returns 1 if a single full-screen view is to be drawn although the screen is split. */
s32 Battle_Update(void) {
    s32 single;
    s32 view;
    s32 side;

    single = 0;
    Fighter_Update();
    Fighter_PostUpdate();
    BtlScene_Update();
    SceneModel_UpdateAll();
    EffectHit_Update();
    BtlScene_PostUpdate();
    Fighter_FinishUpdate();
    BtlScene_CheckStageChange();
    BattleView_Select(0);
    BattleView_Update(Fighter_GetOfView(0)->unk1534);
    BattleView_Select(1);
    BattleView_Update(Fighter_GetOfView(1)->unk1534);
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        side = BattleView_GetFirst();
        if (side >= 0) {
            view = side;
        } else {
            view = 0;
        }
        BattleView_Select(view);
        BattleView_Load();
    } else {
        view = BattleView_GetFirst();
        if (view >= 0) {
            single = 1;
            BattleView_Select(view);
            BattleView_SetHalf(0);
            BattleView_Load();
        }
    }
    if (CamAnim_CheckOn()) {
        single = 1;
        BattleView_SetHalf(0);
        BattleView_Load();
        CamAnim_Update();
    }
    Fighter_UpdateSounds();
    func_001F86F8();
    Com_Update();
    Battle_CheckChangeFighter(0);
    Battle_CheckChangeFighter(1);
    Battle_CheckSwitchMember(0);
    Battle_CheckSwitchMember(1);
    Battle_CheckLoadItem(0);
    Battle_CheckLoadItem(1);
    Battle_CheckReloadFighter(0);
    Battle_CheckReloadFighter(1);
    Stage_Update();
    Sim_Update();
    DropItem_Update();
    PostFx_Update();
    BtlScene_SetSingleView(single);
    return single;
}

/* Draws one frame on the whole screen. Returns 1 when the battle is over. */
s32 Battle_Draw(void) {
    Stage_MarkSeen(gBattleView->view);
    Stage_Draw(gBattleView->view);
    PostFx_DrawStage();
    CharaDraw_Update();
    if (Side_IsInBeamStruggle(0) || Side_IsInBeamStruggle(1)) {
        CharaDraw_SetViews(0, -1, 0.0f);
    } else {
        CharaDraw_SetViews(0, gBattleView->view->unk254, gBattleView->view->unk2C4);
    }
    CharaDraw_Draw(0);
    PostFx_UpdateFade();
    BtlScene_Draw(1);
    Packet_Send();
    PostFx_DrawViews();
#ifdef BT2_PC
    Look_Draw();
#endif
    if (BattleState_Next()) {
        return 1;
    }
    Text_Draw();
    PadMissing_Draw();
    PostFx_DrawLast();
    return 0;
}

/* The same with a view for each player. */
s32 Battle_DrawSplit(void) {
    BattleView_Select(0);
    BattleView_Load();
    Stage_MarkSeen(gBattleView->view);
    Stage_Draw(gBattleView->view);
    BattleView_Select(1);
    BattleView_Load();
    Stage_MarkSeen(gBattleView->view);
    Stage_Draw(gBattleView->view);
    PostFx_DrawStage();
    CharaDraw_Update();
    BattleView_Select(0);
    BattleView_Load();
    CharaDraw_SetViews(0, gBattleView->view->unk254, gBattleView->view->unk2C4);
    BattleView_Select(1);
    BattleView_Load();
    CharaDraw_SetViews(1, gBattleView->view->unk254, gBattleView->view->unk2C4);
    CharaDraw_Draw(1);
    PostFx_UpdateFade();
    BattleView_Select(0);
    BattleView_Load();
    BtlScene_Draw(1);
    Packet_Send();
    BattleView_Select(1);
    BattleView_Load();
    BtlScene_Draw(0);
    Packet_Send();
    PostFx_DrawViews();
    GsReg_SetScissor(0, 0x1FF, 0, 0x1BF);
#ifdef BT2_PC
    Look_Draw();
#endif
    if (BattleState_Next()) {
        return 1;
    }
    Text_Draw();
    PadMissing_Draw();
    PostFx_DrawLast();
    return 0;
}

void Battle_Loop(void) {
    s32 done;
#ifdef BT2_PC
    s32 stepKind;
#endif

    done = 0;
    Bgm_Play(gBattle->setup.bgm + 0x3E1F);
#ifdef BT2_PC
    gHudIsFight = 1;
    PC_SETTINGS->fightsBegun++;
    stepKind = PC_SETTINGS->stepKind;
    PC_SETTINGS->stepKind = PC_STEP_FIGHT;
#endif
    do {
        if (gBattle->flags & BATTLE_FLAG_RETRY) {
            Battle_Retry();
        }
        Gfx_ShowFrame();
        TaskQueue_Update();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        BattleState_Update();
        Battle_Update();
        if (Battle_Draw()) {
            done = 1;
        }
        Gfx_WaitFrame();
    } while (!done);
#ifdef BT2_PC
    gHudIsFight = 0;
    PC_SETTINGS->stepKind = stepKind;
#endif
}

void Battle_LoopSplit(void) {
    s32 done;
#ifdef BT2_PC
    s32 stepKind;
#endif

    done = 0;
    Bgm_Play(gBattle->setup.bgm + 0x3E1F);
#ifdef BT2_PC
    gHudIsFight = 1;
    PC_SETTINGS->fightsBegun++;
    stepKind = PC_SETTINGS->stepKind;
    PC_SETTINGS->stepKind = PC_STEP_FIGHT;
#endif
    do {
        if (gBattle->flags & BATTLE_FLAG_RETRY) {
            Battle_Retry();
        }
        Gfx_ShowFrame();
        TaskQueue_Update();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        BattleState_Update();
        if (Battle_Update()) {
            if (Battle_Draw()) {
                done = 1;
            }
        } else {
            if (Battle_DrawSplit()) {
                done = 1;
            }
        }
        Gfx_WaitFrame();
    } while (!done);
#ifdef BT2_PC
    gHudIsFight = 0;
    PC_SETTINGS->stepKind = stepKind;
#endif
}

/* One battle from loading to the end; the set-up was filled in before. */
s32 Battle_Main(void) {
    TaskQueue_Init();
    gBattle->flags &= ~0x8000;
    gBattle->flags &= ~0x100;
    gBattle->flags &= ~0x800;
    gBattle->flags &= ~0x1000;
    gBattle->flags &= ~0x2000;
    gBattle->flags2 &= ~1;
    gBattle->flags2 &= ~2;
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        gBattle->flags |= BATTLE_FLAG_1;
    }
    Battle_Begin();
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        Battle_LoopSplit();
    } else {
        Battle_Loop();
    }
    func_00298158(1);
    Battle_End();
    gBattle->flags &= ~BATTLE_FLAG_1;
    gBattle->flags &= ~BATTLE_FLAG_SPLIT;
    gBattle->flags2 &= ~1;
    gBattle->flags2 &= ~2;
    TaskQueue_Term();
    return 1;
}
