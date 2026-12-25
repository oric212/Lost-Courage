#ifndef BATTLE_LIMB_FX_H
#define BATTLE_LIMB_FX_H

#include "battle/battle_scene.h"
#include "battle/emitter.h"

/* What limb_fx.c and twin_fx.c have in common: three effects of one sort and one of another, at limbs of a fighter. */

#define LIMB_RING_NUM 3
#define LIMB_SLOT_NUM 3

/* The states of a task. */
#define LIMB_BEGIN 0
#define LIMB_WAIT 1
#define LIMB_RUN 2
#define LIMB_END 3

/* The flags of a task. */
#define LIMB_ON 1
#define LIMB_STOP 2
#define LIMB_FREE 4

typedef struct {
    f32 rate[LIMB_RING_NUM];
    f32 size[LIMB_RING_NUM]; /* 0xC */
    f32 glowRate; /* 0x18: guess */
    f32 glowSize;
    u8 tex[LIMB_RING_NUM]; /* 0x20 */
    u8 glowTex;
    u8 isAhead[LIMB_RING_NUM]; /* 0x24: 0: points the other way */
    u8 isGlowAhead;
    u8 unk28[0x80];
} LimbDesc; /* 0xA8 */

typedef struct {
    u8 unk0[0x164];
} LimbRingDesc;

typedef struct {
    u8 unk0[0x50];
} LimbRingColor;

typedef struct {
    u8 unk0[0x10];
} LimbGlowColor;

typedef struct {
    EmitTexSet tex;
    s32 unk108;
    LimbRingDesc *desc; /* 0x10C */
    LimbRingColor (*color)[LIMB_RING_NUM];
} LimbRingFile; /* 0x118 */

typedef struct {
    EmitTexSet tex;
    s32 unk108;
    void *desc; /* 0x10C */
    LimbGlowColor *color;
} LimbGlowFile; /* 0x118 */

typedef struct LimbSlot {
    EftTask *task;
    s32 side;
    s32 flags;
    struct LimbSlot *next; /* 0xC */
    struct LimbSlot *prev;
} LimbSlot; /* 0x14 */

typedef struct {
    LimbDesc *desc;
    LimbRingFile ring; /* 0x8 */
    LimbGlowFile glow; /* 0x120 */
    LimbSlot *first; /* 0x238 */
    LimbSlot *last;
    LimbSlot slot[LIMB_SLOT_NUM]; /* 0x240 */
    EftGroup *group; /* 0x27C */
} LimbSet; /* 0x280 */

typedef struct {
    f32 rate;
    f32 size;
    VuPoint pos; /* 0x10 */
    VuPoint dir;
    s32 tex; /* 0x30 */
    void *texSet;
    void *desc;
    void *color;
    s32 side; /* 0x40 */
} LimbRingParam; /* 0x50: as `Fx4Param` in shot_fx.c */

typedef struct {
    s32 side;
    s32 tex;
    f32 rate; /* guess */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    void *texSet; /* 0x30 */
    void *desc;
    void *color;
} LimbGlowParam; /* 0x40: as `Fx1Param` in shot_fx.c */

s32 func_001EBFD8(void);
void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
void func_001F3FD8(EmitTexSet *tex, void *file);
void func_00208DE8(s32 side, f32 *pos, s32 node);
EftTask *func_001BC440(LimbRingParam *param);
s32 func_001BC4B8(EftTask *task);
s32 func_001BC558(EftTask *task); /* still there? */
s32 func_001BC598(EftTask *task, f32 *pos);
s32 func_001BC778(EftTask *task, f32 *dir);
s32 func_001BC918(EftTask *task, void *texSet, s32 tex, s32 texNew);
s32 func_001BCA90(EftTask *task, s32 kind);
EftTask *func_001CC978(LimbGlowParam *param);
s32 func_001CC9E8(EftTask *task);
s32 func_001CCA88(EftTask *task); /* still there? */
s32 func_001CCAC8(EftTask *task, f32 *pos);
s32 func_001CCB20(EftTask *task, f32 *dir);
s32 func_001CCC68(EftTask *task, void *texSet, s32 tex, s32 texNew);
s32 func_001CCD10(EftTask *task, s32 kind);

#endif
