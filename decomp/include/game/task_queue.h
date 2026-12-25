#ifndef GAME_TASK_QUEUE_H
#define GAME_TASK_QUEUE_H

#include "types.h"

/* Changes that take several frames (loading of files). They wait in a row: only the first one is stepped. */
typedef struct {
    s32 work[8];
} TaskData; /* 0x20: what it is depends on the task, see BattleTask */

typedef struct Task {
    TaskData data;
    s32 (*step)(struct Task *task); /* 0x20: returns 1 when it is over */
    s32 (*end)(struct Task *task);  /* called then; may be NULL */
} Task; /* 0x28 */

typedef s32 (*TaskFunc)(Task *task);

void TaskQueue_Clear(void);
void TaskQueue_Init(void);
void TaskQueue_Term(void);
s32 TaskQueue_Update(void);                                     /* 1: there was one */
s32 TaskQueue_Add(TaskData *data, TaskFunc step, TaskFunc end); /* steps it at once if it is the first */

#endif
