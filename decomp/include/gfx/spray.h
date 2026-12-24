#ifndef GFX_SPRAY_H
#define GFX_SPRAY_H

#include "battle/eft_task.h"
#include "sys/vu0.h"

/* A vector as the effects' settings hold it. */
typedef union {
    f32 f[4];
    struct {
        f32 x;
        f32 y;
        f32 z;
        f32 w;
    } v;
} __attribute__((aligned(16))) EftVec;

/* The "ranges" say how far a value may be off by chance. */
typedef struct {
    EftVec pos;
    EftVec dir; /* 0x10: not used */
    EftVec color;
    f32 speed; /* 0x30 */
    f32 gravity;
    f32 size;
    s32 life; /* 0x3C: pictures */
    f32 posRange;
    f32 dirRange;
    f32 speedRange;
    f32 sizeRange;
    s32 lifeRange; /* 0x50 */
} SprayParam; /* 0x60 */

EftTask *Spray_Create(SprayParam *param);
void Spray_Stop(EftTask *task); /* it ends when the last drop is gone */
void Spray_SetPaused(EftTask *task, u8 isPaused);
void *Spray_GetWork(EftTask *task);
void Spray_SetPos(EftTask *task, f32 *pos);

extern EftClass gSpraySetClass;

#endif
