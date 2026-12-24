#include "common.h"
#include "battle/battle_main.h"
#include "game/game_work.h"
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

extern BattleViewWork *D_00387A38;
extern BattleChar **D_00387A40;

void func_001041A0(s32 side);
void func_001043A8(s32 side);
void func_00104570(s32 side);
void func_00104628(s32 side);
void func_00104150(s32 stage);
void func_001048F0(s32 side, s32 chara);
void func_00104C10(s32 stage, s32 chara0, s32 chara1);
void func_00104E60(void);
void func_00105570(void);
void func_00105698(void);
void func_001056D8(void);
void func_001057F8(void);
s32 func_00105860(void);
void func_0011AD58(void);
void func_0011E6C0(void);
void func_0011E868(s32 a);
void func_0011E928(void);
void func_0011E988(void);
void func_00126098(s32 a);
void func_001261E0(void);
void func_00126258(void);
void func_001262A0(void);
void func_001262D0(s32 a);
void func_001263D0(s32 a);
void func_00126688(s32 a);
void func_001268E8(void);
void func_001F5A98(void);
void func_001F6C38(s32 a);
void func_001F6CF8(void);
void func_001F71B0(void);
void func_001F7860(void);
void func_001F7FE0(void);
void func_001F8420(void);
void func_001F86F8(void);
s32 func_0020A830(s32 side);
BattleChar *func_002112A0(s32 side);
void func_002422C8(void);
void func_00242300(void);
void func_002423C8(void);
void func_002423F8(void);
void func_00242F28(void);
void func_00242F60(void);
void func_00242FC8(void);
void func_00243680(void);
void func_0025A310(void);
void func_0025A400(void);
void func_0025A468(void);
void func_0025A4E0(void);
s32 func_0025AB48(void);
void func_0025BE48(void);
void func_0025BEB8(void);
void func_0025BEE0(void);
void func_0025BF08(s32 side);
void func_0025BF98(s32 side);
void func_0025C058(void);
void func_0025C098(s32 a);
s32 func_0025C1B0(void);
void func_0025E2D0(s32 a);
void func_0025E5D8(void);
void func_00260F80(void);
void func_00261D10(void);
void func_00262330(s32 a, s32 b, s32 c);
void func_00265BC8(void);
void func_00265D40(s32 side, s32 a, f32 b);
void func_00265EB8(s32 a);
void func_0026E7F0(void *dst, u32 *src, s32 a);
void func_002711A0(void);
void func_002711E8(void);
void func_00271560(s32 left, s32 right, s32 top, s32 bottom);
void func_00271FD8(void);
void func_00272070(void);
void func_002720B8(void);
void func_00273630(BattleView *view);
void func_00275068(BattleView *view);
void func_00276F38(void);
void func_00278C80(void);
void func_00278D40(void);
void func_00278F00(void);
void func_00280BC0(void);
void func_00280CD8(void);
void func_00280DE8(void);
void func_00280E30(void);
void func_00280F18(void);
void func_002810B0(void);
void func_002810E8(void);
void func_00281360(void);
void func_00284AC8(void);
void func_00284B18(void);
void func_0028B090(void);
void func_0028B218(void);
void func_0028BCE8(void);
void func_0028BDA0(void);
void func_00297978(void);
void func_00297A30(void);
void func_00297EC8(void);
void func_00298158(s32 a);
void func_002998D8(void);
void func_002A0618(s32 a);
void func_002A0800(void);
void func_002A2AF0(void);
void func_002A85B0(void);
void func_002A85D0(void);
void func_002A8648(void);
void func_002A8678(void);

BattleWork *gBattle = NULL;
GameWork *gGameWork = NULL;
u8 gBattleFlagA8 = 0;
u8 gBattleFilesLoaded = 0;
s32 D_003876AC = 0; /* only used by the menus, from 0x249E50 on */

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
    func_002A0618(1);
    func_00284B18();
    gGameWork->archive = File_Load(gGameWork->fileBase);
    gGameWork->unkC = Mem_Alloc(0x28);
    func_0026E7F0(gGameWork->unkC, gGameWork->archive + (gGameWork->archive[2] >> 2), 0);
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
        memset(gGameWork->unk2C, 0, sizeof(gGameWork->unk2C));
        memset(gGameWork->unk40, 0, sizeof(gGameWork->unk40));
        memset(gGameWork->unk88, 0, sizeof(gGameWork->unk88));
        memset(gGameWork->unk390, 0, 0xE8);
        memset(gGameWork->unk478, 0, sizeof(gGameWork->unk478));
        memset(gGameWork->unk48C, 0, sizeof(gGameWork->unk48C));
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
    func_00261D10();
    Battle_FreeFaces();
}

void Battle_InitScene(void) {
    func_00272070();
    func_0025E2D0(0);
    func_00262330(0, 0, 0);
    func_00262330(0, 1, 1);
    func_001F6C38(2);
    func_0011E868(2);
    func_0025BEB8();
    func_0025A400();
    func_00280CD8();
    func_00278C80();
    func_00105698();
    func_00242F60();
    func_00242300();
    func_00126098(0);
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
    func_001262D0(0);
    if (work->unk2C != NULL) {
        Mem_Free(work->unk2C);
        work->unk2C = NULL;
    }
    func_002A85B0();
    for (i = 0; i < BATTLE_SIDES; i++) {
        /* The original shifts flags2 where a test of bit i was probably meant. */
        if ((gBattle->side + i)->chara != (gBattle->side + i)->charaLoaded || (*D_00387A40)[i].unkE5C != 0 ||
            (gBattle->flags2 << (1 << i)) != 0) {
            loaded |= 1 << (i + 1);
            func_001048F0(i, (gBattle->side + i)->chara);
            (gBattle->side + i)->charaLoaded = (gBattle->side + i)->chara;
        }
    }
    if (gBattle->setup.stage != gBattle->setup.stageLoaded) {
        loaded |= 1;
        func_00104150(gBattle->setup.stage);
        gBattle->setup.stageLoaded = gBattle->setup.stage;
    }
    if (loaded) {
        func_002998D8();
    }
    if (!(loaded & 1)) {
        func_00271FD8();
    }
    func_00262330(0, 0, 0);
    func_00262330(0, 1, 1);
    func_001F5A98();
    func_0011E6C0();
    func_0025BE48();
    func_0025A310();
    func_001262D0(loaded != 0);
    func_00280BC0();
    func_00105570();
    func_002422C8();
    func_00242F28();
    func_002A85B0();
    func_00284AC8();
    Battle_ResetFaces();
}

void Battle_ExitScene(void) {
    func_002423C8();
    func_00242FC8();
    func_002720B8();
    func_00280DE8();
    func_0025BEE0();
    func_0025A468();
    func_001261E0();
    func_0011E928();
    func_001F6CF8();
    func_0025E5D8();
    func_00278D40();
    func_001056D8();
    func_00284AC8();
}

void Battle_Begin(void) {
    memset(gBattle, 0, 0x70);
    Battle_FinishSetup();
    func_00297A30();
    func_002A85B0();
    func_00104C10(gBattle->setup.stageLoaded, gBattle->side[0].charaLoaded, gBattle->side[1].charaLoaded);
    func_00104E60();
    func_002998D8();
    Battle_InitScene();
}

void Battle_End(void) {
    Adx_StopAll();
    func_00297EC8();
    func_00297EC8();
    func_00297EC8();
    func_00297EC8();
    func_0028BCE8();
    Battle_ExitScene();
    Battle_FreeWork();
    func_00297A30();
    func_00298158(0);
    func_0028B218();
}

void Battle_Retry(void) {
    func_0028B218();
    Adx_StopAll();
    func_00297A30();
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
    func_001F71B0();
    func_001F7860();
    func_00126258();
    func_00260F80();
    func_0011AD58();
    func_001262A0();
    func_001F7FE0();
    func_001268E8();
    func_0025BF08(0);
    func_0025C098(func_002112A0(0)->unk1534);
    func_0025BF08(1);
    func_0025C098(func_002112A0(1)->unk1534);
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        side = func_0025C1B0();
        if (side >= 0) {
            view = side;
        } else {
            view = 0;
        }
        func_0025BF08(view);
        func_0025C058();
    } else {
        view = func_0025C1B0();
        if (view >= 0) {
            single = 1;
            func_0025BF08(view);
            func_0025BF98(0);
            func_0025C058();
        }
    }
    if (func_0025AB48()) {
        single = 1;
        func_0025BF98(0);
        func_0025C058();
        func_0025A4E0();
    }
    func_001F8420();
    func_001F86F8();
    func_0011E988();
    func_001041A0(0);
    func_001041A0(1);
    func_001043A8(0);
    func_001043A8(1);
    func_00104570(0);
    func_00104570(1);
    func_00104628(0);
    func_00104628(1);
    func_00276F38();
    func_00243680();
    func_002423F8();
    func_00280E30();
    func_00126688(single);
    return single;
}

/* Draws one frame on the whole screen. Returns 1 when the battle is over. */
s32 Battle_Draw(void) {
    func_00273630(D_00387A38->view);
    func_00275068(D_00387A38->view);
    func_00280F18();
    func_00265BC8();
    if (func_0020A830(0) || func_0020A830(1)) {
        func_00265D40(0, -1, 0.0f);
    } else {
        func_00265D40(0, D_00387A38->view->unk254, D_00387A38->view->unk2C4);
    }
    func_00265EB8(0);
    func_002810B0();
    func_001263D0(1);
    func_00278F00();
    func_002810E8();
    if (func_00105860()) {
        return 1;
    }
    func_002A0800();
    func_002A2AF0();
    func_00281360();
    return 0;
}

/* The same with a view for each player. */
s32 Battle_DrawSplit(void) {
    func_0025BF08(0);
    func_0025C058();
    func_00273630(D_00387A38->view);
    func_00275068(D_00387A38->view);
    func_0025BF08(1);
    func_0025C058();
    func_00273630(D_00387A38->view);
    func_00275068(D_00387A38->view);
    func_00280F18();
    func_00265BC8();
    func_0025BF08(0);
    func_0025C058();
    func_00265D40(0, D_00387A38->view->unk254, D_00387A38->view->unk2C4);
    func_0025BF08(1);
    func_0025C058();
    func_00265D40(1, D_00387A38->view->unk254, D_00387A38->view->unk2C4);
    func_00265EB8(1);
    func_002810B0();
    func_0025BF08(0);
    func_0025C058();
    func_001263D0(1);
    func_00278F00();
    func_0025BF08(1);
    func_0025C058();
    func_001263D0(0);
    func_00278F00();
    func_002810E8();
    func_00271560(0, 0x1FF, 0, 0x1BF);
    if (func_00105860()) {
        return 1;
    }
    func_002A0800();
    func_002A2AF0();
    func_00281360();
    return 0;
}

void Battle_Loop(void) {
    s32 done;

    done = 0;
    Bgm_Play(gBattle->setup.bgm + 0x3E1F);
    do {
        if (gBattle->flags & BATTLE_FLAG_RETRY) {
            Battle_Retry();
        }
        func_002711A0();
        func_002A8678();
        func_0028B090();
        func_0028BDA0();
        func_00297978();
        func_001057F8();
        Battle_Update();
        if (Battle_Draw()) {
            done = 1;
        }
        func_002711E8();
    } while (!done);
}

void Battle_LoopSplit(void) {
    s32 done;

    done = 0;
    Bgm_Play(gBattle->setup.bgm + 0x3E1F);
    do {
        if (gBattle->flags & BATTLE_FLAG_RETRY) {
            Battle_Retry();
        }
        func_002711A0();
        func_002A8678();
        func_0028B090();
        func_0028BDA0();
        func_00297978();
        func_001057F8();
        if (Battle_Update()) {
            if (Battle_Draw()) {
                done = 1;
            }
        } else {
            if (Battle_DrawSplit()) {
                done = 1;
            }
        }
        func_002711E8();
    } while (!done);
}

/* One battle from loading to the end; the set-up was filled in before. */
s32 Battle_Main(void) {
    func_002A85D0();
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
    func_002A8648();
    return 1;
}
