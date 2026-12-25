#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_task.h"
#include "battle/com.h"
#include "battle/eft_root.h"
#include "battle/shot.h"
#include "battle/stg_break.h"
#include "game/save_data.h"
#include "sys/file.h"

/*
 * Changing a fighter, an item model or the stage while the battle goes on. Each change is a task that is called once
 * per frame until it returns 1: it queues the files, waits for them, waits until the fighter is ready, then switches.
 */

typedef struct {
    void *data;
    s32 unk4[3];
} FaceImage;

void *Fighter_Get(s32 side); /* the fighter in play */
void Fighter_SetBit(void *chara, s32 a, s32 bit, s32 on);
s32 Fighter_IsBit(void *chara, s32 a, s32 bit);
void Fighter_InitChanged(s32 side);
void Fighter_InitRestored(s32 side);
void Fighter_InitFused(s32 side);
void Fighter_ResetAll(void);
void func_00206E60(void *chara, s32 slot, s32 b);
s32 func_00208228(s32 side, s32 *a, s32 *b, s32 *c);
s32 func_00208508(s32 side);
s32 func_002085C8(s32 side);
s32 func_0020C5E8(s32 side);
s32 func_0020C6D0(s32 side);
s32 CharaModel_FindFree(void);
void ModelLoad_Clear(void);
void ModelLoad_Init(s32 a);
void ModelLoad_Start(s32 a, s32 b, u16 side, s32 model, s32 d, s32 e);
void ModelLoad_StartChange(s32 a, u16 side, s32 c, s32 d, s32 e);
void ModelLoad_SwapSpare(void);
s32 ModelLoad_FindFree(void);
void SceneModel_Create(s32 a, u16 b, u16 c);
void Stage_InitFile(void);
void Stage_Term(void);
void StageSound_Stop(void);
void StageSound_Restart(void);
void func_00280BB0(s32 a);
void func_00280BC0(void);
s32 Curtain_IsDone(s32 a);
void Curtain_Start(s32 a, s32 b, f32 c);
void TexFile_Fix(FaceImage *image, void *a, void *b);
void SpuMem_Push(void);
void Sound_LoadBankStep(s32 a, void *data, s32 b);
s32 Sound_IsSending(void);
void Sound_RequestSwap(s32 a, void *data);
s32 Sound_IsSwapOver(void);
void SndBank_SetLoopBits(void *data, s64 *a);
void func_002A86E8(BattleTask *task, s32 (*step)(BattleTask *), s32 a);

/* The team entry of the fighter in play, or NULL. */
BattleMember *Battle_GetCurrentMember(s32 idx) {
    BattleSide *side;
    s32 current;

    side = &gBattle->side[idx];
    current = func_0020C5E8(idx);
    if (current >= side->memberNum || current < 0) {
        return NULL;
    }
    return &side->member[current];
}

/* Another fighter with voice and picture, each optional. */
s32 BattleTask_ChangeFighter(BattleTask *task) {
    BattleWork *work;
    BattleMember *member;
    FaceImage image;
    void *data;

    switch (task->state) {
    case 0:
        StageSound_Stop();
        work = gBattle;
        ModelLoad_StartChange(1, task->side, task->unk4, task->unk8, task->unkC);
        if (task->voiceFile >= 0) {
            work->unkC = File_QueueAdd(task->voiceFile, work->unkC, 0);
        }
        if (task->faceFile >= 0) {
            member = Battle_GetCurrentMember(task->side);
            if (member != NULL) {
                member->faceWork = File_QueueAdd(task->faceFile, member->faceWork, 0);
            } else {
                task->faceFile = -1;
            }
        }
        File_QueueStep(1);
        gBattle->flags |= 0x800;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        Fighter_SetBit(Fighter_Get(task->side), 0xC, 4, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!Fighter_IsBit(Fighter_Get(task->side), 0xC, 8)) {
            return 0;
        }
        work = gBattle;
        ModelLoad_SwapSpare();
        SceneModel_Create(0, task->side, task->side);
        Fighter_InitChanged(task->side);
        Com_RebindSide(task->side);
        if (task->unkC >= 0) {
            ShotChar_Start(task->side);
        }
        if (task->voiceFile >= 0) {
            if (task->side == 0) {
                gBattle->unkA0 = 0;
                SndBank_SetLoopBits(work->unkC, &gBattle->unkA0);
            } else {
                gBattle->unkA8 = 0;
                SndBank_SetLoopBits(work->unkC, &gBattle->unkA8);
            }
            Sound_RequestSwap(task->side + 3, work->unkC);
        }
        if (task->faceFile >= 0) {
            member = Battle_GetCurrentMember(task->side);
            if (member != NULL) {
                data = member->faceWork;
                image.data = data;
                TexFile_Fix(&image, data, data);
                member->face = member->faceWork;
            }
        }
        gBattle->flags &= ~0x800;
        StageSound_Restart();
        if (task->side == 0) {
            gBattle->flags2 &= ~1;
        } else if (task->side == 1) {
            gBattle->flags2 &= ~2;
        }
        return 1;
    }
    return 1;
}

/* A second model for the fighter in play. */
s32 BattleTask_LoadItem(BattleTask *task) {
    s32 slot;

    switch (task->state) {
    case 0:
        StageSound_Stop();
        task->unk4 = ModelLoad_FindFree();
        if (task->unk4 == -1) {
            return 1;
        }
        ModelLoad_Start(1, 0, (u16)task->unk4, task->unkC, -1, -1);
        File_QueueStep(1);
        gBattle->flags |= 0x1000;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        Fighter_SetBit(Fighter_Get(task->side), 0xC, 0x40, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!Fighter_IsBit(Fighter_Get(task->side), 0xC, 0x80)) {
            return 0;
        }
        slot = CharaModel_FindFree();
        SceneModel_Create(1, slot, task->unk4);
        func_00206E60(Fighter_Get(task->side), slot, task->unk4);
        gBattle->flags &= ~0x1000;
        StageSound_Restart();
        if (task->side == 0) {
            gBattle->flags2 &= ~1;
        } else if (task->side == 1) {
            gBattle->flags2 &= ~2;
        }
        return 1;
    }
    return 1;
}

/* The next member of the team. */
s32 BattleTask_SwitchMember(BattleTask *task) {
    BattleWork *work;
    BattleMember *member;
    FaceImage image;
    void *data;

    switch (task->state) {
    case 0:
        StageSound_Stop();
        if (!Fighter_IsBit(Fighter_Get(task->side), 0xC, 0x100)) {
            return 0;
        }
        work = gBattle;
        ModelLoad_StartChange(1, task->side, task->unk4, task->unk8, task->unkC);
        work->unkC = File_QueueAdd(task->voiceFile, work->unkC, 0);
        if (task->faceFile >= 0) {
            member = Battle_GetCurrentMember(task->side);
            if (member != NULL) {
                member->faceWork = File_QueueAdd(task->faceFile, member->faceWork, 0);
            } else {
                task->faceFile = -1;
            }
        }
        File_QueueStep(1);
        gBattle->flags |= 0x800;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        Fighter_SetBit(Fighter_Get(task->side), 0xC, 0x200, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!Fighter_IsBit(Fighter_Get(task->side), 0xC, 0x400)) {
            return 0;
        }
        work = gBattle;
        ModelLoad_SwapSpare();
        SceneModel_Create(0, task->side, task->side);
        Fighter_InitFused(task->side);
        Com_RebindSide(task->side);
        ShotChar_Start(task->side);
        if (task->side == 0) {
            gBattle->unkA0 = 0;
            SndBank_SetLoopBits(work->unkC, &gBattle->unkA0);
        } else {
            gBattle->unkA8 = 0;
            SndBank_SetLoopBits(work->unkC, &gBattle->unkA8);
        }
        Sound_RequestSwap(task->side + 3, work->unkC);
        if (task->faceFile >= 0) {
            member = Battle_GetCurrentMember(task->side);
            if (member != NULL) {
                data = member->faceWork;
                image.data = data;
                TexFile_Fix(&image, data, data);
                member->face = member->faceWork;
            }
        }
        gBattle->flags &= ~0x800;
        StageSound_Restart();
        if (task->side == 0) {
            gBattle->flags2 &= ~1;
        } else if (task->side == 1) {
            gBattle->flags2 &= ~2;
        }
        return 1;
    }
    return 1;
}

/* The second model, announced to both fighters. */
s32 BattleTask_LoadItemBoth(BattleTask *task) {
    s32 slot;

    switch (task->state) {
    case 0:
        task->unk4 = ModelLoad_FindFree();
        if (task->unk4 == -1) {
            return 1;
        }
        ModelLoad_Start(1, 0, (u16)task->unk4, task->unkC, -1, -1);
        File_QueueStep(1);
        gBattle->flags |= 0x1000;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        Fighter_SetBit(Fighter_Get(0), 0xC, 0x2000, 1);
        Fighter_SetBit(Fighter_Get(1), 0xC, 0x2000, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!Fighter_IsBit(Fighter_Get(task->side), 0xC, 0x4000)) {
            return 0;
        }
        slot = CharaModel_FindFree();
        SceneModel_Create(1, slot, task->unk4);
        func_00206E60(Fighter_Get(task->side), slot, task->unk4);
        gBattle->flags &= ~0x1000;
        return 1;
    }
    return 1;
}

/* Another fighter without a new picture. */
s32 BattleTask_ReloadFighter(BattleTask *task) {
    BattleWork *work;

    switch (task->state) {
    case 0:
        work = gBattle;
        ModelLoad_StartChange(1, task->side, task->unk4, task->unk8, task->unkC);
        if (task->voiceFile >= 0) {
            work->unkC = File_QueueAdd(task->voiceFile, work->unkC, 0);
        }
        File_QueueStep(1);
        gBattle->flags |= 0x800;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        Fighter_SetBit(Fighter_Get(task->side), 0xC, 0x10000, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!Fighter_IsBit(Fighter_Get(task->side), 0xC, 0x20000)) {
            return 0;
        }
        work = gBattle;
        ModelLoad_SwapSpare();
        SceneModel_Create(0, task->side, task->side);
        Fighter_InitRestored(task->side);
        Com_RebindSide(task->side);
        if (task->unkC >= 0) {
            ShotChar_Start(task->side);
        }
        if (task->voiceFile >= 0) {
            if (task->side == 0) {
                gBattle->unkA0 = 0;
                SndBank_SetLoopBits(work->unkC, &gBattle->unkA0);
            } else {
                gBattle->unkA8 = 0;
                SndBank_SetLoopBits(work->unkC, &gBattle->unkA8);
            }
            Sound_RequestSwap(task->side + 3, work->unkC);
        }
        gBattle->flags &= ~0x800;
        if (task->side == 0) {
            gBattle->flags2 &= ~1;
        } else if (task->side == 1) {
            gBattle->flags2 &= ~2;
        }
        return 1;
    }
    return 1;
}

/* A new stage, with the scene of the old one's destruction. */
s32 BattleTask_ChangeStage(BattleTask *task) {
    BattleWork *work;

    switch (task->state) {
    case 0:
        gBattle->flags |= 0x2000;
        task->state++;
        break;
    case 1:
        work = gBattle;
        if (task->unk4 == 3) {
            work->unk2C = File_QueueAdd(0x3E0A, NULL, 1);
        } else {
            work->unk2C = File_QueueAdd(0x3E09, NULL, 1);
        }
        File_QueueStep(1);
        StageEft_Clear();
        Stage_Term();
        func_00280BB0(1);
        task->state++;
        break;
    case 2:
        if (!File_QueueStep(0)) {
            return 0;
        }
        task->state++;
        break;
    case 3:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        StgBreak_Start();
        task->state++;
        return 0;
    case 4:
        work = gBattle;
        work->unk4 = File_QueueAdd(work->setup.stageLoaded + 0x3DE7, work->unk4, 1);
        work->unkC = File_QueueAdd(gBattle->setup.stageLoaded + 0x33D4, work->unkC, 0);
        File_QueueStep(1);
        task->state++;
        return 0;
    case 5:
        if (!File_QueueStep(0)) {
            return 0;
        }
        task->state++;
        /* fallthrough */
    case 6:
        Sound_RequestSwap(2, gBattle->unkC);
        task->state++;
        break;
    case 7:
        if (Sound_IsSwapOver()) {
            task->state++;
        }
        break;
    case 8:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (StgBreak_IsRunning()) {
            return 0;
        }
        Curtain_Start(2, 0, 1.0f);
        task->state++;
        break;
    case 9:
        if (Curtain_IsDone(2)) {
            StgBreak_Stop();
            task->state++;
        }
        break;
    case 10:
        work = gBattle;
        if (work->flags & 0x100) {
            return 0;
        }
        work->flags &= ~0x2000;
        Stage_InitFile();
        Fighter_ResetAll();
        Com_Rebind();
        StageEft_Restart();
        func_00280BC0();
        Mem_Free(work->unk2C);
        work->unk2C = NULL;
        task->state++;
        break;
    case 11:
        Curtain_Start(2, 1, 1.0f);
        return 1;
    default:
        return 1;
    }
    return 0;
}

/* The same without the scene. */
s32 BattleTask_ReloadStage(BattleTask *task) {
    BattleWork *work;

    switch (task->state) {
    case 0:
        gBattle->flags |= 0x2000;
        task->state++;
        break;
    case 1:
        StageEft_Clear();
        Stage_Term();
        func_00280BB0(1);
        work = gBattle;
        work->unk4 = File_QueueAdd(work->setup.stageLoaded + 0x3DE7, work->unk4, 1);
        work->unkC = File_QueueAdd(gBattle->setup.stageLoaded + 0x33D4, work->unkC, 0);
        File_QueueStep(1);
        task->state++;
        return 0;
    case 2:
        if (!File_QueueStep(0)) {
            return 0;
        }
        task->state++;
        break;
    case 3:
        Sound_RequestSwap(2, gBattle->unkC);
        task->state++;
        break;
    case 4:
        if (Sound_IsSwapOver()) {
            task->state++;
        }
        break;
    case 5:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        gBattle->flags &= ~0x2000;
        Stage_InitFile();
        Fighter_ResetAll();
        Com_Rebind();
        StageEft_Restart();
        func_00280BC0();
        return 1;
    default:
        return 1;
    }
    return 0;
}

/* Starts BattleTask_ChangeStage. Returns 0 if there is nothing to change. */
s32 Battle_ChangeStage(s32 stage) {
    BattleTask task;

    if (stage < 0) {
        return 0;
    }
    if (gBattle->setup.stageLoaded == stage) {
        return 0;
    }
    Curtain_Start(2, 1, 1.0f);
    task.state = 0;
    task.unk4 = stage;
    gBattle->setup.stageLoaded = stage;
    func_002A86E8(&task, BattleTask_ChangeStage, 0);
    return 1;
}

/* Files per character: 9 for each of the 140 character files. The voices exist once per language. */
#define FILE_MODEL 0xACBB
#define FILE_MODEL_B 0xACC1
#define FILE_MODEL_C 0xACC2
#define FILE_FACE 0x3CC2
#define VOICE_FILE(idx) ((gSaveData->flags & 1) ? (idx) + 0xAC2F : (idx) + 0xABA3)

s32 Battle_ReloadStage(s32 stage) {
    BattleTask task;

    task.state = 0;
    task.unk4 = stage;
    if (gBattle->setup.stageLoaded == stage) {
        return 0;
    }
    gBattle->setup.stageLoaded = stage;
    func_002A86E8(&task, BattleTask_ReloadStage, 0);
    return 0;
}

void Battle_CheckChangeFighter(s32 side) {
    BattleTask task;
    BattleSide *work;
    s32 a;
    s32 b;
    s32 idx;
    s32 chara;
    s32 unused;
    s32 face;

    if (Fighter_IsBit(Fighter_Get(side), 0xC, 1)) {
        chara = func_00208228(side, &a, &b, &idx);
        unused = chara / 9;
        if (b >= 0) {
            ShotChar_Stop(side);
        }
        task.unk4 = chara + FILE_MODEL;
        task.state = 0;
        task.side = side;
        if (a < 0) {
            task.unk8 = -1;
        } else {
            task.unk8 = a * 9 + FILE_MODEL_B;
        }
        if (b < 0) {
            task.unkC = -1;
        } else {
            task.unkC = b * 9 + FILE_MODEL_C;
        }
        if (idx < 0) {
            task.voiceFile = -1;
        } else {
            task.voiceFile = VOICE_FILE(idx);
        }
        work = &gBattle->side[side];
        if (work->memberNum >= 2 && !func_0020C6D0(side)) {
            face = idx * 2;
            if (side == 1) {
                face++;
            }
            task.faceFile = face + FILE_FACE;
        } else {
            task.faceFile = -1;
        }
        gBattle->side[side].charaLoaded = chara;
        if (side == 0) {
            gBattle->flags2 |= 1;
        } else if (side == 1) {
            gBattle->flags2 |= 2;
        }
        func_002A86E8(&task, BattleTask_ChangeFighter, 0);
        Fighter_SetBit(Fighter_Get(side), 0xC, 1, 0);
    }
}

#ifdef NON_MATCHING
/* The stores of task.state and task.unkC come out swapped; the rest is identical. */
void Battle_CheckSwitchMember(s32 side) {
    BattleTask task;
    BattleSide *work;
    s32 chara;
    s32 idx;
    s32 item;
    s32 face;
    s32 unused;

    if (Fighter_IsBit(Fighter_Get(side), 0xC, 0x20)) {
        ShotChar_Stop(side);
        chara = func_00208228(side, NULL, NULL, NULL);
        idx = chara / 9;
        item = func_00208508(side);
        unused = item / 9;
        task.faceFile = -1;
        task.state = 0;
        task.voiceFile = -1;
        task.unkC = item + FILE_MODEL;
        task.side = side;
        func_002A86E8(&task, BattleTask_LoadItem, 0);
        task.state = 0;
        task.unk4 = chara + FILE_MODEL;
        task.unk8 = idx * 9 + FILE_MODEL_B;
        task.unkC = idx * 9 + FILE_MODEL_C;
        task.side = side;
        task.voiceFile = VOICE_FILE(idx);
        gBattle->side[side].charaLoaded = chara;
        work = &gBattle->side[side];
        if (work->memberNum >= 2 && !func_0020C6D0(side)) {
            face = idx * 2;
            if (side == 1) {
                face++;
            }
            task.faceFile = face + FILE_FACE;
        } else {
            task.faceFile = -1;
        }
        func_002A86E8(&task, BattleTask_SwitchMember, 0);
        Fighter_SetBit(Fighter_Get(side), 0xC, 0x20, 0);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/battle_task", Battle_CheckSwitchMember);
#endif

void Battle_CheckLoadItem(s32 side) {
    BattleTask task;
    s32 item;

    if (Fighter_IsBit(Fighter_Get(side), 0xC, 0x1000)) {
        item = func_002085C8(side);
        task.state = 0;
        task.side = side;
        if (item < 140) {
            task.unkC = item * 9 + FILE_MODEL;
        } else {
            task.unkC = item * 2 + 0x3B16;
        }
        task.voiceFile = -1;
        task.faceFile = -1;
        func_002A86E8(&task, BattleTask_LoadItemBoth, 0);
        Fighter_SetBit(Fighter_Get(side), 0xC, 0x1000, 0);
    }
}

void Battle_CheckReloadFighter(s32 side) {
    BattleTask task;
    s32 a;
    s32 b;
    s32 idx;
    s32 chara;
    s32 unused;

    if (Fighter_IsBit(Fighter_Get(side), 0xC, 0x8000)) {
        chara = func_00208228(side, &a, &b, &idx);
        unused = chara / 9;
        if (b >= 0) {
            ShotChar_Stop(side);
        }
        task.unk4 = chara + FILE_MODEL;
        task.state = 0;
        task.side = side;
        if (a < 0) {
            task.unk8 = -1;
        } else {
            task.unk8 = a * 9 + FILE_MODEL_B;
        }
        if (b < 0) {
            task.unkC = -1;
        } else {
            task.unkC = b * 9 + FILE_MODEL_C;
        }
        if (idx < 0) {
            task.voiceFile = -1;
        } else {
            task.voiceFile = VOICE_FILE(idx);
        }
        gBattle->side[side].charaLoaded = chara;
        func_002A86E8(&task, BattleTask_ReloadFighter, 0);
        Fighter_SetBit(Fighter_Get(side), 0xC, 0x8000, 0);
    }
}

s32 BattleTask_RestoreFighter(BattleTask *task) {
    BattleWork *work;
    BattleWork *work2;

    switch (task->state) {
    case 0:
        work = gBattle;
        ModelLoad_Start(1, 1, task->side, task->unk4, task->unk8, task->unkC);
        work->unkC = File_QueueAdd(task->voiceFile, work->unkC, 0);
        File_QueueStep(1);
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        task->state++;
        /* fallthrough */
    case 2:
        work2 = gBattle;
        SceneModel_Create(0, task->side, task->side);
        if (task->side == 0) {
            gBattle->unkA0 = 0;
            SndBank_SetLoopBits(work2->unkC, &gBattle->unkA0);
        } else {
            gBattle->unkA8 = 0;
            SndBank_SetLoopBits(work2->unkC, &gBattle->unkA8);
        }
        Sound_RequestSwap(task->side + 3, work2->unkC);
        task->state++;
        break;
    case 3:
        if (Sound_IsSwapOver()) {
            return 1;
        }
        break;
    default:
        return 1;
    }
    return 0;
}

/* Loads the fighter the battle began with, for a new round. */
void Battle_RestoreFighter(s32 side, s32 chara) {
    BattleTask task;
    s32 idx;

    task.state = 0;
    task.side = side;
    task.unk4 = chara + FILE_MODEL;
    idx = chara / 9;
    task.unk8 = idx * 9 + FILE_MODEL_B;
    idx = chara / 9;
    task.unkC = idx * 9 + FILE_MODEL_C;
    idx = chara / 9;
    task.voiceFile = VOICE_FILE(idx);
    func_002A86E8(&task, BattleTask_RestoreFighter, 0);
}

/* Reads up to four sound files and sends them to the sound processor one after the other. */
s32 BattleTask_LoadSounds(BattleTask *task) {
    BattleWork *work;

    work = gBattle;
    switch (task->state) {
    case 0:
        work->unk10 = File_QueueAdd(0x33D3, NULL, 1);
        if (task->unk8 > 0) {
            work->unk14 = File_QueueAdd(task->unk8, NULL, 0);
        }
        if (task->unkC > 0) {
            work->unk18 = File_QueueAdd(task->unkC, NULL, 0);
        }
        if (task->voiceFile > 0) {
            work->unk1C = File_QueueAdd(task->voiceFile, NULL, 0);
        }
        File_QueueStep(1);
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        task->state++;
        /* fallthrough */
    case 2:
        memset(gBattle->unk90, 0, sizeof(gBattle->unk90));
        gBattle->unkA0 = 0;
        gBattle->unkA8 = 0;
        SndBank_SetLoopBits(work->unk10, gBattle->unk90);
        if (task->unkC > 0) {
            SndBank_SetLoopBits(work->unk18, &gBattle->unkA0);
        }
        if (task->voiceFile > 0) {
            SndBank_SetLoopBits(work->unk1C, &gBattle->unkA8);
        }
        SpuMem_Push();
        Sound_LoadBankStep(0, work->unk10, 0);
        task->state++;
        break;
    case 3:
        if (!Sound_IsSending()) {
            break;
        }
        Mem_Free(work->unk10);
        if (task->unk8 > 0) {
            Sound_LoadBankStep(0, work->unk14, 0);
            task->state = 4;
            break;
        }
        if (task->unkC > 0) {
            Sound_LoadBankStep(0, work->unk18, 0);
            task->state = 5;
            break;
        }
        if (task->voiceFile > 0) {
            Sound_LoadBankStep(0, work->unk1C, 0);
            task->state = 6;
            break;
        }
        return 1;
    case 4:
        if (!Sound_IsSending()) {
            break;
        }
        Mem_Free(work->unk14);
        if (task->unkC > 0) {
            Sound_LoadBankStep(0, work->unk18, 0);
            task->state = 5;
            break;
        }
        if (task->voiceFile > 0) {
            Sound_LoadBankStep(0, work->unk1C, 0);
            task->state = 6;
            break;
        }
        return 1;
    case 5:
        if (!Sound_IsSending()) {
            break;
        }
        Mem_Free(work->unk18);
        if (task->voiceFile > 0) {
            Sound_LoadBankStep(0, work->unk1C, 0);
            task->state = 6;
            break;
        }
        return 1;
    case 6:
        if (!Sound_IsSending()) {
            break;
        }
        Mem_Free(work->unk1C);
        task->state = 6;
        return 1;
    default:
        return 1;
    }
    return 0;
}

void Battle_LoadSounds(s32 stage, s32 chara0, s32 chara1) {
    BattleTask task;
    s32 idx;

    task.state = 0;
    task.unk4 = 0x33D3;
    task.unk8 = stage + 0x33D4;
    idx = chara0 / 9;
    task.unkC = VOICE_FILE(idx);
    idx = chara1 / 9;
    task.voiceFile = VOICE_FILE(idx);
    func_002A86E8(&task, BattleTask_LoadSounds, 0);
}

/* Everything a battle needs: scene, both fighters, stage and pictures. */
s32 BattleTask_LoadAll(BattleTask *task) {
    BattleWork *work;
    s32 i;
    s32 chara;

    work = gBattle;
    switch (task->state) {
    case 0:
        ModelLoad_Clear();
        ModelLoad_Init(0);
        work->unkC = Mem_Alloc(0x74800);
        work->archive = File_QueueAdd(0x3C2B, NULL, 1);
        for (i = 0; i < BATTLE_SIDES; i++) {
            chara = (gBattle->side + i)->charaLoaded;
            ModelLoad_Start(0, 1, i, chara + FILE_MODEL, chara / 9 * 9 + FILE_MODEL_B, chara / 9 * 9 + FILE_MODEL_C);
        }
        work->unk4 = Mem_Alloc(0x6DC800);
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            work->unk4 = File_QueueAdd(gBattle->setup.stageLoaded + 0x3DF7, work->unk4, 0);
        } else {
            work->unk4 = File_QueueAdd(gBattle->setup.stageLoaded + 0x3DE7, work->unk4, 0);
        }
        if (gBattle->setup.mode == 6) {
            work->unk24 = File_QueueAdd(0x33CB, NULL, 0);
        } else {
            work->unk24 = File_QueueAdd(0x33CA, NULL, 0);
        }
        Battle_LoadFaces();
        File_QueueStep(1);
        task->state++;
        break;
    case 1:
        return File_QueueStep(0) != 0;
    default:
        return 1;
    }
    return 0;
}

void Battle_LoadAll(void) {
    BattleTask task;

    task.state = 0;
    func_002A86E8(&task, BattleTask_LoadAll, 0);
}
