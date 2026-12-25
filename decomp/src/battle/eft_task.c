#include "common.h"
#include "battle/eft_task.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The tasks of the effects. A group has a fixed number of them and a piece of memory for each; it belongs to a task,
 * except for the first one. A task that ends is only marked, and freed when its group is updated.
 */

#define TASK_ENDS 0x1
#define TASK_CAN_DRAW 0x2 /* was updated once */

extern EftGroup *gEftTaskRoot;
extern EftTask *gEftTaskCur;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);

void EftGroup_Update(EftGroup *group);
EftGroup *EftGroup_Create(EftTask *owner, u32 num, u32 workSize);
void EftGroup_Delete(EftGroup *group);
EftTask *EftGroup_AddFirst(EftGroup *group, EftClass *cls, void *param);
EftTask *EftTask_AddBehind(EftTask *task, EftClass *cls, void *param);
EftTask *EftTask_AddBefore(EftTask *task, EftClass *cls, void *param);
void EftTask_Init(EftTask *task, EftClass *cls, void *param);
void EftGroup_Clear(EftGroup *group);
void EftTask_End(EftTask *task);
void EftTask_Free(EftTask *task);

static __inline__ u8 EftTask_IsEnding(EftTask *task) {
    return task->flags & TASK_ENDS;
}

EftGroup *gEftTaskRoot = NULL; /* the first group */
EftTask *gEftTaskCur = NULL; /* the task that is updated */

void EftTask_UpdateRoot(void) {
    EftGroup_Update(gEftTaskRoot);
}

/* Updates all tasks of a group and of the groups below. */
void EftGroup_Update(EftGroup *group) {
    EftTask *task = group->first;
    EftTask *next;

    while (task != NULL) {
        if (task->cls->update != NULL) {
            gEftTaskCur = task;
            task->cls->update(task);
            if (task->cls->draw != NULL) {
                task->flags |= TASK_CAN_DRAW;
            }
        }
        next = task->next;
        if (EftTask_IsEnding(task)) {
            EftTask_Free(task);
        } else if (task->group != NULL) {
            EftGroup_Update(task->group);
        }
        task = next;
    }
}

void EftGroup_PostUpdate(EftGroup *group) {
    EftTask *task = group->first;
    EftTask *next;

    while (task != NULL) {
        if (task->cls->unkC != NULL) {
            task->cls->unkC(task);
        }
        next = task->next;
        if (!EftTask_IsEnding(task) && task->group != NULL) {
            EftGroup_PostUpdate(task->group);
        }
        task = next;
    }
}

/* `kind`: 0 or the bit that a task must have. */
void EftGroup_Reset(EftGroup *group, s32 kind) {
    EftTask *task = group->first;
    EftTask *next;

    while (task != NULL) {
        if (kind == 0) {
            if (task->cls->unk10 != NULL) {
                task->cls->unk10(task);
            }
        } else if (kind == 0x800 && (task->hit & 0x800)) {
            if (task->cls->unk10 != NULL) {
                task->cls->unk10(task);
            }
        } else if (kind == 0x1000 && (task->hit & 0x1000)) {
            if (task->cls->unk10 != NULL) {
                task->cls->unk10(task);
            }
        } else if (kind == 0x2000 && (task->hit & 0x2000)) {
            if (task->cls->unk10 != NULL) {
                task->cls->unk10(task);
            }
        }
        next = task->next;
        if (EftTask_IsEnding(task)) {
            EftTask_Free(task);
        } else if (task->group != NULL) {
            EftGroup_Reset(task->group, kind);
        }
        task = next;
    }
}

void EftGroup_Draw(EftGroup *group) {
    EftTask *task = group->first;
    EftTask *next;

    while (task != NULL) {
        if (task->cls->draw != NULL && (task->flags & TASK_CAN_DRAW)) {
            task->cls->draw(task);
        }
        next = task->next;
        if (!EftTask_IsEnding(task) && task->group != NULL) {
            EftGroup_Draw(task->group);
        }
        task = next;
    }
}

void EftTask_InitRoot(s32 num, s32 workSize) {
    gEftTaskRoot = EftGroup_Create(NULL, num, workSize);
}

/* Gives a task a group of its own. */
EftGroup *EftTask_MakeGroup(EftTask *owner, s32 num, s32 workSize) {
    return owner->group = EftGroup_Create(owner, num, workSize);
}

EftGroup *EftTask_MakeCurGroup(s32 num, s32 workSize) {
    gEftTaskCur->group = EftGroup_Create(gEftTaskCur, num, workSize);
    return gEftTaskCur->group;
}

/* Makes a group with `num` free tasks. */
EftGroup *EftGroup_Create(EftTask *owner, u32 num, u32 workSize) {
    EftGroup *group;
    EftTask *task;
    u8 *work;
    u32 words;
    u16 i;

    if (owner != NULL && owner->group != NULL) {
        return NULL;
    }
    group = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftGroup));
    if (group == NULL) {
        return NULL;
    }
    task = NULL;
    if (num != 0) {
        task = EftHeap_Alloc(EftHeap_GetCur(), num * sizeof(EftTask));
    }
    if (task == NULL) {
        EftHeap_Free(EftHeap_GetCur(), group);
        return NULL;
    }
    words = (workSize + 3) / 4;
    workSize = words * 4;
    work = NULL;
    if (workSize != 0) {
        work = EftHeap_Alloc(EftHeap_GetCur(), workSize * num);
        if (work == NULL) {
            EftHeap_Free(EftHeap_GetCur(), task);
            EftHeap_Free(EftHeap_GetCur(), group);
            return NULL;
        }
    }
    group->owner = owner;
    group->first = NULL;
    group->last = NULL;
    group->free = task;
    group->tasks = task;
    group->work = work;
    for (i = 0; i < num; i++) {
        task->idx = i;
        task->work = work;
        task->nextFree = task + 1;
        if (work != NULL) {
            work += workSize;
        }
        task->home = group;
        task++;
    }
    group->tasks[num - 1].nextFree = NULL;
    return group;
}

void EftTask_TermRoot(void) {
    EftGroup_Delete(gEftTaskRoot);
    gEftTaskRoot = NULL;
}

/* Frees the group of a task. */
void EftTask_DeleteGroup(EftTask *owner) {
    EftGroup_Delete(owner->group);
    owner->group = NULL;
}

void EftGroup_Delete(EftGroup *group) {
    if (group != NULL) {
        EftGroup_Clear(group);
        if (group->work != NULL) {
            EftHeap_Free(EftHeap_GetCur(), group->work);
        }
        EftHeap_Free(EftHeap_GetCur(), group->tasks);
        EftHeap_Free(EftHeap_GetCur(), group);
    }
}

/* The first task of an empty group. */
EftTask *EftGroup_AddFirst(EftGroup *group, EftClass *cls, void *param) {
    EftTask *task = group->free;

    group->first = group->last = task;
    task->prev = NULL;
    task->next = NULL;
    group->free = task->nextFree;
    task->nextFree = NULL;
    EftTask_Init(task, cls, param);
    return task;
}

/* A new task in front of all others. */
EftTask *EftGroup_AddFront(EftGroup *group, EftClass *cls, void *param) {
    EftTask *task;

    if (group->first == NULL) {
        task = EftGroup_AddFirst(group, cls, param);
    } else {
        task = EftTask_AddBefore(group->first, cls, param);
    }
    return task;
}

/* A new task behind all others. */
EftTask *EftTask_Add(EftGroup *group, EftClass *cls, void *param) {
    EftTask *task;

    if (group->last == NULL) {
        task = EftGroup_AddFirst(group, cls, param);
    } else {
        task = EftTask_AddBehind(group->last, cls, param);
    }
    return task;
}

EftTask *EftTask_AddBehindCur(EftClass *cls, void *param) {
    return EftTask_AddBehind(gEftTaskCur, cls, param);
}

/* A new task behind `task`. */
EftTask *EftTask_AddBehind(EftTask *task, EftClass *cls, void *param) {
    EftGroup *group = task->home;
    EftTask *added = group->free;

    if (added == NULL) {
        return NULL;
    }
    if (group->first == NULL) {
        return EftGroup_AddFirst(group, cls, param);
    }
    added->next = task->next;
    added->prev = task;
    if (task == group->last) {
        group->last = added;
    } else {
        task->next->prev = added;
    }
    task->next = added;
    group->free = added->nextFree;
    added->nextFree = NULL;
    EftTask_Init(added, cls, param);
    return added;
}

EftTask *EftTask_AddBeforeCur(EftClass *cls, void *param) {
    return EftTask_AddBefore(gEftTaskCur, cls, param);
}

/* A new task in front of `task`. */
EftTask *EftTask_AddBefore(EftTask *task, EftClass *cls, void *param) {
    EftGroup *group = task->home;
    EftTask *added = group->free;

    if (added == NULL) {
        return NULL;
    }
    if (group->first == NULL) {
        return EftGroup_AddFirst(group, cls, param);
    }
    added->next = task;
    added->prev = task->prev;
    if (task == group->first) {
        group->first = added;
    } else {
        task->prev->next = added;
    }
    task->prev = added;
    group->free = added->nextFree;
    added->nextFree = NULL;
    EftTask_Init(added, cls, param);
    return added;
}

void EftTask_Init(EftTask *task, EftClass *cls, void *param) {
    task->flags = (u8)~(TASK_ENDS | TASK_CAN_DRAW);
    task->state = 0;
    task->group = NULL;
    task->cls = cls;
    task->hit = 0;
    task->result = 0;
    task->countA = 0;
    task->hitCount = 0;
    task->pos[3] = 1.0f;
    task->pos[0] = task->pos[1] = task->pos[2] = 0.0f;
    if (cls->init != NULL) {
        cls->init(task, param);
    }
}

/* Frees all tasks of a group. */
void EftGroup_Clear(EftGroup *group) {
    while (group->first != NULL) {
        EftTask_Free(group->first);
    }
}

void EftTask_EndCur(void) {
    EftTask_End(gEftTaskCur);
}

/* The task ends after its update. */
void EftTask_End(EftTask *task) {
    task->flags |= TASK_ENDS;
}

void EftTask_FreeCur(void) {
    EftTask_Free(gEftTaskCur);
}

/* Frees a task and what is below it. */
void EftTask_Free(EftTask *task) {
    EftGroup *home = task->home;

    if (task->cls->term != NULL) {
        task->cls->term(task);
    }
    if (task->group != NULL) {
        EftGroup_Clear(task->group);
        EftGroup_Delete(task->group);
        task->group = NULL;
    }
    if (task == home->first) {
        home->first = task->next;
    } else {
        task->prev->next = task->next;
    }
    if (task == home->last) {
        home->last = task->prev;
    } else {
        task->next->prev = task->prev;
    }
    task->nextFree = home->free;
    home->free = task;
}

void EftTask_AddHit(EftTask *task, s32 flags) {
    task->hit |= flags;
}

void EftTask_SetHitPos(EftTask *task, f32 *pos) {
    sceVu0CopyVector(task->pos, pos);
}

void EftTask_SetResetKind(EftTask *task, s32 flags) {
    task->hit |= flags;
}

EftGroup *EftTask_GetRoot(void) {
    return gEftTaskRoot;
}

EftTask *EftTask_GetCur(void) {
    return gEftTaskCur;
}

/* The task that owns the group in which `task` is. */
EftTask *EftTask_GetOwner(EftTask *task) {
    return task->home->owner;
}
