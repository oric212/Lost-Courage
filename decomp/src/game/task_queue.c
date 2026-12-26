#include "common.h"
#include "game/task_queue.h"
#include "sys/file.h"
#include "sys/lib.h"

/* A row of tasks, and the list with a fixed number of entries that it uses. */

typedef struct SlotNode {
    struct SlotNode *next;
    void *data;
} SlotNode; /* 8 */

typedef struct {
    s32 num;
    SlotNode *node;
    SlotNode *free; /* 8: those given back */
    SlotNode *first;
    s32 used; /* 0x10: from here on none was taken yet */
} SlotList; /* 0x14 */

#define TASK_NUM 4

typedef struct {
    Task task[TASK_NUM];
    SlotList list; /* 0xA0 */
} TaskQueue; /* 0xB4 */

TaskQueue *gTaskQueue = NULL;

SlotNode *SlotList_Take(SlotList *list);
SlotNode *SlotList_GetLast(SlotList *list);
void SlotList_Init(SlotList *list, s32 num);
void SlotList_Term(SlotList *list);
void SlotList_Clear(SlotList *list);
void *SlotList_Add(SlotList *list, void *data);
void *SlotList_GetFirst(SlotList *list);
void *SlotList_RemoveFirst(SlotList *list);
s32 SlotList_Count(SlotList *list);

void TaskQueue_Clear(void) {
    SlotList_Clear(&gTaskQueue->list);
}

void TaskQueue_Init(void) {
    s32 i;

    gTaskQueue = Mem_Alloc(sizeof(TaskQueue));
    memset(gTaskQueue, 0, sizeof(TaskQueue));
    SlotList_Init(&gTaskQueue->list, TASK_NUM);
    for (i = 0; i < TASK_NUM; i++) {
        gTaskQueue->list.node[i].data = &gTaskQueue->task[i];
    }
    TaskQueue_Clear();
}

void TaskQueue_Term(void) {
    SlotList_Term(&gTaskQueue->list);
    Mem_Free(gTaskQueue);
    gTaskQueue = NULL;
}

s32 TaskQueue_Update(void) {
    Task *task = SlotList_GetFirst(&gTaskQueue->list);

    if (task == NULL) {
        return 0;
    }
    if (task->step(task) == 1) {
        if (task->end != NULL) {
            task->end(task);
        }
        SlotList_RemoveFirst(&gTaskQueue->list);
    }
    return 1;
}

s32 TaskQueue_Add(TaskData *data, TaskFunc step, TaskFunc end) {
    Task *task = SlotList_Add(&gTaskQueue->list, NULL);

    task->data = *data;
    task->step = step;
    task->end = end;
    if (SlotList_Count(&gTaskQueue->list) != 1) {
        return 0;
    }
    task->step(task);
    return 1;
}

SlotNode *SlotList_Take(SlotList *list) {
    SlotNode *node;

    if (list->free != NULL) {
        node = list->free;
        list->free = node->next;
    } else if (list->used < list->num - 1) {
        node = &list->node[list->used++];
    } else {
        return NULL;
    }
    return node;
}

SlotNode *SlotList_GetLast(SlotList *list) {
    SlotNode *node = list->first;
    SlotNode *last = NULL;

    while (node != NULL) {
        last = node;
        node = node->next;
    }
    return last;
}

void SlotList_Init(SlotList *list, s32 num) {
    memset(list, 0, sizeof(SlotList));
    list->num = num;
    list->node = Mem_Alloc(num * sizeof(SlotNode));
    memset(list->node, 0, list->num * sizeof(SlotNode));
}

void SlotList_Term(SlotList *list) {
    if (list->node != NULL) {
        Mem_Free(list->node);
        list->node = NULL;
    }
}

void SlotList_Clear(SlotList *list) {
    list->free = 0;
    list->first = 0;
    list->used = 0;
}

/* The new entry becomes the last one. Without `data` it keeps what it has. */
void *SlotList_Add(SlotList *list, void *data) {
    SlotNode *node = SlotList_Take(list);
    SlotNode *last;

    if (node == NULL) {
        return NULL;
    }
    if (data != NULL) {
        node->data = data;
    }
    last = SlotList_GetLast(list);
    if (last == NULL) {
        list->first = node;
    } else {
        last->next = node;
    }
    node->next = NULL;
    return node->data;
}

void *SlotList_GetFirst(SlotList *list) {
    if (list->first == NULL) {
        return NULL;
    }
    return list->first->data;
}

void *SlotList_RemoveFirst(SlotList *list) {
    SlotNode *node = list->first;

    if (node == NULL) {
        return NULL;
    }
    if (node->next != NULL) {
        list->first = node->next;
        node->next = list->free;
    } else {
        list->first = NULL;
        node->next = list->free;
    }
    list->free = node;
    return node->data;
}

s32 SlotList_Count(SlotList *list) {
    SlotNode *node = list->first;
    s32 num = 0;
    SlotNode *next;

    if (node != NULL) {
        do {
            next = node->next;
            num++;
            node = next;
        } while (next != NULL);
    }
    return num;
}
