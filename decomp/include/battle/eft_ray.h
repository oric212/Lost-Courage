#ifndef BATTLE_EFT_RAY_H
#define BATTLE_EFT_RAY_H

#include "battle/eft_task.h"
#include "gfx/tex_set.h"

/* Bundles of light rays around one point. */

#define RAY_TABLE_NUM 15

typedef struct {
    f32 angle; /* in degrees */
    f32 turn;
    f32 length;
    f32 speed;
    f32 width; /* 0x10 */
    f32 widthSpeed;
    f32 widthMax;
    f32 fullAt;
    f32 slowDown; /* 0x20 */
    TexEntry *tex;
    u8 color[4];
    s8 delay; /* 0x2C */
    s8 layer;
    s8 side;
    u8 kind;
} RayParam; /* 0x30 */

/* The start of a file. */
typedef struct {
    RayParam ray[RAY_TABLE_NUM];
    s32 num; /* 0x2D0 */
} RayTable;

typedef struct {
    u8 kind;
    s32 side;
    s32 unk8; /* the picture's number (guess) */
    RayTable *table;
    TexEntry *tex; /* 0x10 */
} RayBundleParam; /* 0x14 */

void EftRayBundle_Clear(EftTask **slot);
void EftRayBundle_Start(EftTask **slot, RayBundleParam *param);
void EftRayBundle_FadeOut(EftTask **slot, s32 time);
void EftRayBundle_End(EftTask **slot);
void EftRayBundle_SetPos(EftTask **slot, f32 *pos);
void EftRayBundle_SetSize(EftTask **slot, f32 size);

#endif
