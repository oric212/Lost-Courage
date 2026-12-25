#ifndef GFX_EFT_MODEL_H
#define GFX_EFT_MODEL_H

#include "gfx/tex_set.h"
#include "sys/vu0.h"

/* A model of an effect: its file, how it is placed and how it is drawn. */
typedef struct {
    u8 unk0[0x48];
    TexSet *tex;
    u8 unk4C[0x34];
} EftModel; /* 0x80 */

void func_001EC288(EftModel *model, void *file);
void func_001EC308(EftModel *model, TexSet *tex);
void func_001EC310(EftModel *model, VuMtx mtx);
void func_001EC370(EftModel *model, s32 value);
void func_001EC378(EftModel *model, u8 isOn);
void func_001EC3A0(EftModel *model, u8 isOn);
void func_001EC420(EftModel *model, f32 s, f32 t);
void func_001EC440(EftModel *model, f32 range);
void func_001EC488(EftModel *model, u8 arg1);

#endif
