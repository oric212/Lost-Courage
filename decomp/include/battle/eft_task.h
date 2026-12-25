#ifndef BATTLE_EFT_TASK_H
#define BATTLE_EFT_TASK_H

#include "sys/vu0.h"

/* The effects' tasks: each belongs to a group, has a class with its functions, and may have a group of its own. */

typedef struct EftTask EftTask;

typedef struct {
    void (*update)(EftTask *task);
    void (*init)(EftTask *task, void *param);
    void (*term)(EftTask *task);
    void (*unkC)(EftTask *task);
    void (*unk10)(EftTask *task);
    void (*draw)(EftTask *task);
} EftClass; /* 0x18 */

typedef struct {
    EftTask *owner;
    EftTask *first;
    EftTask *last;
    EftTask *free; /* 0xC */
    EftTask *tasks; /* 0x10: all of them */
    u8 *work;
} EftGroup; /* 0x18 */

struct EftTask {
    u8 flags; /* bit 0: is about to be freed */
    u8 state;
    u16 idx;
    s32 hit; /* 0x3F: what it hit, 0x200: that is shown already, 0x4000: hits several times */
    s16 result; /* 0x8 */
    s8 countA;
    s8 hitCount;
    s32 unkC;
    VuVec pos;
    EftGroup *home; /* 0x20: the group in which it is */
    EftGroup *group; /* its own */
    EftClass *cls;
    EftTask *prev;
    EftTask *next; /* 0x30 */
    EftTask *nextFree;
    void *work; /* 0x38 */
}; /* 0x40 */

EftGroup *EftTask_MakeGroup(EftTask *parent, s32 max, s32 workSize);
EftTask *EftTask_Add(EftGroup *group, EftClass *cls, void *param); /* creates a task */
void EftTask_End(EftTask *task);

#endif
