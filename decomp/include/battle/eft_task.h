#ifndef BATTLE_EFT_TASK_H
#define BATTLE_EFT_TASK_H

#include "types.h"

/* The effects' tasks: each belongs to a group, has a class with its functions, and may have a group of its own. */

typedef struct EftTask EftTask;

typedef struct {
    void (*update)(EftTask *task);
    void (*init)(EftTask *task, void *param);
    void (*term)(EftTask *task);
    void *unkC;
    void (*unk10)(EftTask *task);
    void (*draw)(EftTask *task);
} EftClass; /* 0x18 */

typedef struct {
    s32 unk0;
    EftTask *first;
} EftGroup;

struct EftTask {
    u8 flags; /* bit 0: is about to be freed (guess) */
    u8 state;
    u8 unk2[0x22];
    EftGroup *group; /* 0x24 */
    EftClass *cls;
    u8 unk2C[0xC];
    void *work; /* 0x38 */
};

EftGroup *func_001F3048(EftTask *parent, s32 max, s32 workSize);
EftTask *func_001F3398(EftGroup *group, EftClass *cls, void *param); /* creates a task */
void func_001F3638(EftTask *task);

#endif
