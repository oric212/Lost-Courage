#ifndef GFX_EFT_MODEL_H
#define GFX_EFT_MODEL_H

#include "gfx/tex_set.h"
#include "sys/vu0.h"

typedef struct {
    VuVec pos;
    VuVec color; /* 0x10 */
    VuVec st; /* 0x20 */
} ModelVtx; /* 0x30 */

typedef struct {
    s32 vtx[3];
    s32 tex; /* negative: none */
} ModelTri; /* 0x10 */

typedef struct {
    s32 triNum;
    s32 unk4;
    s32 first; /* 0x8 */
    s32 unkC;
} ModelMesh; /* 0x10 */

typedef struct {
    s32 unk0;
    s32 meshNum;
    s32 triOfs; /* from the start of the file */
    s32 vtxOfs;
    ModelMesh mesh[1]; /* 0x10 */
} EftModelFile;

/* A model of an effect: its file, how it is placed and how it is drawn. */
typedef struct {
    VuMtx mtx;
    u8 r; /* 0x40 */
    u8 g;
    u8 b;
    u8 a;
    s32 layer;
    TexSet *tex;
    s32 unk4C;
    VuVec scroll; /* 0x50 */
    f32 range; /* 0x60 */
    s32 frame;
    s32 flags;
    s32 offset; /* in the order of depth */
    EftModelFile *file; /* 0x70 */
    ModelMesh *mesh;
    ModelTri *tri;
    ModelVtx *vtx;
} EftModel; /* 0x80 */

void EftModel_Init(EftModel *model, void *file);
void EftModel_SetTex(EftModel *model, TexSet *tex);
void EftModel_SetMtx(EftModel *model, VuMtx mtx);
void EftModel_SetFrame(EftModel *model, s32 value);
void EftModel_SetClip(EftModel *model, u8 isOn);
void EftModel_SetClamp(EftModel *model, u8 isOn);
void EftModel_SetScroll(EftModel *model, f32 s, f32 t);
void EftModel_SetRange(EftModel *model, f32 range);
void EftModel_Write(EftModel *model, u8 arg1);

#endif
