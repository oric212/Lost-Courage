#include "common.h"
#include "battle/battle_task.h"
#include "sys/file.h"

/*
 * Changing a fighter, an item model or the stage while the battle goes on. Each change is a task that is called once
 * per frame until it returns 1: it queues the files, waits for them, waits until the fighter is ready, then switches.
 */

typedef struct {
    void *data;
    s32 unk4[3];
} FaceImage;

void *func_00211288(s32 side); /* the fighter in play */
void func_002113C0(void *chara, s32 a, s32 bit, s32 on);
s32 func_00211310(void *chara, s32 a, s32 bit);
void func_0011E7F8(void);
void func_0011E828(s32 side);
void func_00132938(void);
void func_00132960(void);
void func_00134688(void);
s32 func_00134720(void);
void func_00134748(void);
void func_00148888(s32 side);
void func_001F5FD8(s32 side);
void func_001F63D8(s32 side);
void func_001F65E8(s32 side);
void func_001F6B00(void);
void func_00206E60(void *chara, s32 slot, s32 b);
s32 func_0020C5E8(s32 side);
s32 func_0025E068(void);
void func_00261F38(s32 a, s32 b, u16 c, s32 d, s32 e, s32 f);
void func_002621B8(s32 a, u16 side, s32 c, s32 d, s32 e);
void func_00262280(void);
s32 func_002622F0(void);
void func_00262330(s32 a, u16 b, u16 c);
void func_00272070(void);
void func_002720B8(void);
void func_00277E28(void);
void func_00277E50(void);
void func_00280BB0(s32 a);
void func_00280BC0(void);
s32 func_00284E08(s32 a);
void func_00284E68(s32 a, s32 b, f32 c);
void func_00286568(FaceImage *image, void *a, void *b);
void func_002980A8(s32 a, void *data);
s32 func_002980C0(void);
void func_00298240(void *data, s64 *a);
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
        func_00277E28();
        work = gBattle;
        func_002621B8(1, task->side, task->unk4, task->unk8, task->unkC);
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
        func_002113C0(func_00211288(task->side), 0xC, 4, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!func_00211310(func_00211288(task->side), 0xC, 8)) {
            return 0;
        }
        work = gBattle;
        func_00262280();
        func_00262330(0, task->side, task->side);
        func_001F5FD8(task->side);
        func_0011E828(task->side);
        if (task->unkC >= 0) {
            func_00148888(task->side);
        }
        if (task->voiceFile >= 0) {
            if (task->side == 0) {
                gBattle->unkA0 = 0;
                func_00298240(work->unkC, &gBattle->unkA0);
            } else {
                gBattle->unkA8 = 0;
                func_00298240(work->unkC, &gBattle->unkA8);
            }
            func_002980A8(task->side + 3, work->unkC);
        }
        if (task->faceFile >= 0) {
            member = Battle_GetCurrentMember(task->side);
            if (member != NULL) {
                data = member->faceWork;
                image.data = data;
                func_00286568(&image, data, data);
                member->face = member->faceWork;
            }
        }
        gBattle->flags &= ~0x800;
        func_00277E50();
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
        func_00277E28();
        task->unk4 = func_002622F0();
        if (task->unk4 == -1) {
            return 1;
        }
        func_00261F38(1, 0, (u16)task->unk4, task->unkC, -1, -1);
        File_QueueStep(1);
        gBattle->flags |= 0x1000;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        func_002113C0(func_00211288(task->side), 0xC, 0x40, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!func_00211310(func_00211288(task->side), 0xC, 0x80)) {
            return 0;
        }
        slot = func_0025E068();
        func_00262330(1, slot, task->unk4);
        func_00206E60(func_00211288(task->side), slot, task->unk4);
        gBattle->flags &= ~0x1000;
        func_00277E50();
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
        func_00277E28();
        if (!func_00211310(func_00211288(task->side), 0xC, 0x100)) {
            return 0;
        }
        work = gBattle;
        func_002621B8(1, task->side, task->unk4, task->unk8, task->unkC);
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
        func_002113C0(func_00211288(task->side), 0xC, 0x200, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!func_00211310(func_00211288(task->side), 0xC, 0x400)) {
            return 0;
        }
        work = gBattle;
        func_00262280();
        func_00262330(0, task->side, task->side);
        func_001F65E8(task->side);
        func_0011E828(task->side);
        func_00148888(task->side);
        if (task->side == 0) {
            gBattle->unkA0 = 0;
            func_00298240(work->unkC, &gBattle->unkA0);
        } else {
            gBattle->unkA8 = 0;
            func_00298240(work->unkC, &gBattle->unkA8);
        }
        func_002980A8(task->side + 3, work->unkC);
        if (task->faceFile >= 0) {
            member = Battle_GetCurrentMember(task->side);
            if (member != NULL) {
                data = member->faceWork;
                image.data = data;
                func_00286568(&image, data, data);
                member->face = member->faceWork;
            }
        }
        gBattle->flags &= ~0x800;
        func_00277E50();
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
        task->unk4 = func_002622F0();
        if (task->unk4 == -1) {
            return 1;
        }
        func_00261F38(1, 0, (u16)task->unk4, task->unkC, -1, -1);
        File_QueueStep(1);
        gBattle->flags |= 0x1000;
        task->state++;
        return 0;
    case 1:
        if (!File_QueueStep(0)) {
            return 0;
        }
        func_002113C0(func_00211288(0), 0xC, 0x2000, 1);
        func_002113C0(func_00211288(1), 0xC, 0x2000, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!func_00211310(func_00211288(task->side), 0xC, 0x4000)) {
            return 0;
        }
        slot = func_0025E068();
        func_00262330(1, slot, task->unk4);
        func_00206E60(func_00211288(task->side), slot, task->unk4);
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
        func_002621B8(1, task->side, task->unk4, task->unk8, task->unkC);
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
        func_002113C0(func_00211288(task->side), 0xC, 0x10000, 1);
        task->state++;
        /* fallthrough */
    case 2:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (!func_00211310(func_00211288(task->side), 0xC, 0x20000)) {
            return 0;
        }
        work = gBattle;
        func_00262280();
        func_00262330(0, task->side, task->side);
        func_001F63D8(task->side);
        func_0011E828(task->side);
        if (task->unkC >= 0) {
            func_00148888(task->side);
        }
        if (task->voiceFile >= 0) {
            if (task->side == 0) {
                gBattle->unkA0 = 0;
                func_00298240(work->unkC, &gBattle->unkA0);
            } else {
                gBattle->unkA8 = 0;
                func_00298240(work->unkC, &gBattle->unkA8);
            }
            func_002980A8(task->side + 3, work->unkC);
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
        func_00132960();
        func_002720B8();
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
        func_00134688();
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
        func_002980A8(2, gBattle->unkC);
        task->state++;
        break;
    case 7:
        if (func_002980C0()) {
            task->state++;
        }
        break;
    case 8:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        if (func_00134720()) {
            return 0;
        }
        func_00284E68(2, 0, 1.0f);
        task->state++;
        break;
    case 9:
        if (func_00284E08(2)) {
            func_00134748();
            task->state++;
        }
        break;
    case 10:
        work = gBattle;
        if (work->flags & 0x100) {
            return 0;
        }
        work->flags &= ~0x2000;
        func_00272070();
        func_001F6B00();
        func_0011E7F8();
        func_00132938();
        func_00280BC0();
        Mem_Free(work->unk2C);
        work->unk2C = NULL;
        task->state++;
        break;
    case 11:
        func_00284E68(2, 1, 1.0f);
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
        func_00132960();
        func_002720B8();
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
        func_002980A8(2, gBattle->unkC);
        task->state++;
        break;
    case 4:
        if (func_002980C0()) {
            task->state++;
        }
        break;
    case 5:
        if (gBattle->flags & 0x100) {
            return 0;
        }
        gBattle->flags &= ~0x2000;
        func_00272070();
        func_001F6B00();
        func_0011E7F8();
        func_00132938();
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
    func_00284E68(2, 1, 1.0f);
    task.state = 0;
    task.unk4 = stage;
    gBattle->setup.stageLoaded = stage;
    func_002A86E8(&task, BattleTask_ChangeStage, 0);
    return 1;
}
