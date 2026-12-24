#ifndef GFX_GEYSER_H
#define GFX_GEYSER_H

#include "battle/eft_task.h"
#include "sys/vu0.h"

typedef struct {
    VuVec pos;
    VuVec top;
    VuVec color;
    VuVec topColor;
    f32 width; /* 0x40 */
    f32 height;
    f32 unk48;
    f32 unk4C;
    f32 fallSpeed; /* 0x50 */
    f32 scrollSpeed;
    s32 stayTime; /* 0x58: pictures */
    s32 fadeTime;
    s32 pauseTime; /* 0x60 */
} GeyserParam; /* 0x70 */

EftTask *Geyser_Create(GeyserParam *param);
void *Geyser_GetWork(EftTask *task);
void Geyser_Free(EftTask *task);
void Geyser_Init(EftTask *parent, void *param);
void Geyser_Term(EftTask *task);
void Geyser_LoadTexture(EftTask *task);

extern EftClass gGeyserSetClass;

#endif
