#ifndef BATTLE_CHARA_MODEL_H
#define BATTLE_CHARA_MODEL_H

#include "sys/vu0.h"

/* A picture of a set, see func_00286568. */
typedef struct {
    u8 unk0[0x38];
    u8 *pixels;
    u8 *clut; /* 0x3C: colours of four bytes behind a head of 0x60 */
} ModelTexEntry; /* 0x40 */

typedef struct {
    u32 num;
    s32 unk4[3];
    ModelTexEntry *entry; /* 0x10 */
} ModelTex;

#define CLUT_HEAD 0x60

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} ModelColor;

/* The model in the file of a fighter. */
typedef struct {
    u32 flags; /* MODEL_FLAG_* */
    s32 mesh;  /* its place, in bytes */
    u8 unk8[8];
    f32 unk10[4];
    u8 unk20[2];
    u8 unk22; /* the picture whose palette unk54 gets */
    u8 unk23;
    u8 texFirst; /* 0x24: the pictures that have a second palette: the first one and their number */
    u8 texNum;
    u8 unk26[6];
    u8 unk2C; /* a picture that keeps its colours; 0: none */
    u8 unk2D[3];
    f32 unk30; /* 0x30: 0 means the usual value */
    f32 unk34;
    f32 unk38;
    f32 unk3C;
    u16 vram[5]; /* 0x40: kept once the model is prepared */
    u16 slot;
} ModelData;

#define MODEL_FLAG_1000000 0x1000000
#define MODEL_FLAG_READY 0x80000000 /* the addresses of the textures are filled in */

/* A part of the model in play. */
typedef struct ModelNode {
    u8 unk0[0xD4];
    s32 id;
    struct ModelNode *prev;
    struct ModelNode *next;
} ModelNode; /* 0xE0 */

typedef struct {
    ModelNode *first;
    ModelNode *cur;
} ModelNodeList;

/* A part of the model in the file. */
typedef struct {
    s32 size; /* bytes to the next one */
    u8 unk4[2];
    u16 isLast;
    u8 unk8[2];
    u16 id;
} ModelPart;

#define MODEL_MOTIONS 433
#define MODEL_VOICES 100

/* What is loaded for a model. */
typedef struct {
    s32 unk0[3];
    s32 fileId;
    u8 unk10[0x14];
    u32 *file; /* 0x24: a table of offsets */
    u32 *motions;
    u32 *extra;
} ModelDesc; /* 0x30 */

/* The parts of the files. */
typedef struct {
    ModelData *model;
    ModelTex *texFile;
    s32 unk8[8];
    ModelData *data; /* 0x28: the model in use */
    u8 *mesh;
    ModelTex *tex; /* 0x30 */
    ModelTex *texB;
    ModelTex *texC;
    ModelTex *texD;
    u32 *unk40;
    u32 *motion[MODEL_MOTIONS]; /* 0x44 */
    u32 *unk708[8];
    u32 *unk728;
    u32 *unk72C;
    u32 *unk730;
    u32 *unk734;
    u32 *unk738[11];
    u32 *voice[MODEL_VOICES]; /* 0x764 */
    u32 *unk8F4[8];
    u32 *unk914[4];
    u32 *unk924[6];
    u32 *unk93C;
    u32 *unk940;
    u32 *unk944[5];
    u32 *unk958;
    u32 *unk95C;
    u32 *unk960;
    u32 *unk964;
    u32 *unk968;
    u32 *unk96C;
    u32 *unk970;
    u32 *unk974;
} ModelFiles; /* 0x978 */

typedef struct {
    VuVec pos;
    VuVec angle;
    VuVec unk20;
    u8 unk30[0x20];
    s32 unk50;
    f32 unk54;
    u8 unk58[8];
    VuMtx mtx; /* 0x60 */
} ModelCoord; /* 0xA0 */

/* How it is drawn. */
typedef struct {
    s32 flags;
    s32 slot; /* of the palettes */
    u8 unk8[0x8D];
    u8 oldColor[0x17]; /* 0x95: the palettes' last bytes, before they became colour numbers */
    f32 unkAC;
    f32 unkB0;
    f32 unkB4;
    f32 unkB8;
    s32 vramA; /* 0xBC: places in the memory of the graphics chip */
    s32 vramB;
    s32 vramC;
    s32 vramD;
    s32 vramE;
} ModelDraw; /* 0xD0 */

#define MODEL_DRAW_10000 0x10000
#define MODEL_DRAW_20000 0x20000

typedef struct {
    u8 unk0[0xC];
    u8 isUsed;
} ModelExtra; /* 0x20C0 */

/* A model as fighters and things use it; the first part of Chara. */
typedef struct {
    s32 idx;
    s32 chara;   /* the character's number */
    s32 variant; /* its costume (guess) */
    s32 isUsed;
    s32 view; /* 0x10: see CharaModel_FindView */
    s32 unk14;
    ModelDesc *desc;
    ModelFiles files; /* 0x1C */
    u8 unk994[0xC];
    ModelCoord coord; /* 0x9A0 */
    u8 unkA40[0xB0];
    ModelDraw draw; /* 0xAF0 */
    u8 unkBC0[0x28];
    f32 unkBE8;
    u8 unkBEC[0x134];
    VuVec unkD20;
    VuVec unkD30;
    VuVec unkD40;
    u8 unkD50[0x10];
    u8 unkD60[0x24];
    f32 unkD84;
    u8 unkD88[0x60];
    ModelNodeList nodes; /* 0xDE8 */
    u8 unkDF0[0xA0];
    ModelExtra *extra; /* 0xE90 */
    u8 unkE94[0x68C];
} CharaModel; /* 0x1520 */

#define CHARA_SIZE 0x18580 /* a fighter; the model stands at its beginning */

#define MODEL_NODES 0x400
#define MODEL_VIEWS 32
#define MODEL_SLOTS 32

typedef struct {
    u8 (*chara)[CHARA_SIZE];
    s32 charaNum;
    CharaModel *model;
    s32 modelNum;
    ModelNode node[MODEL_NODES]; /* 0x10 */
    ModelNode *freeNodes;        /* 0x38010 */
    s32 nodeNum;                 /* 0x38014 */
    s32 unk38018[2];
    s32 slotMask; /* 0x38020: palettes that are taken */
    u8 unk38024[0x60];
    u8 color[256];                 /* 0x38084: what stood in the palettes, by the colour's number */
    CharaModel *view[MODEL_VIEWS]; /* 0x38184 */
    u8 unk38204[0xC];
} CharaModelWork; /* 0x38210 */

extern CharaModelWork *gCharaModels;

s32 CharaModel_FindView(CharaModel *model);
s32 ModelSlot_Take(s32 slot);
s32 ModelSlot_Alloc(void);
void ModelSlot_Free(s32 slot);
void CharaModel_LoadColors(CharaModel *model, s32 slot);
void CharaModel_NumberColors(CharaModel *model, s32 slot);
ModelNode *ModelNode_GetLast(ModelNode **list);
ModelNode *ModelNode_Alloc(void);
void CharaModel_FreeNodes(CharaModel *model);
void CharaModel_MakeNodes(CharaModel *model);
void CharaModel_Setup(CharaModel *model);
void CharaModel_SetVoices(CharaModel *model);
void CharaModel_Create(s32 idx, CharaModel *model, ModelDesc *desc, u8 hasExtra);
void CharaModel_Change(CharaModel *model, ModelData *data, ModelTex *tex);
void CharaModel_SetDraw(CharaModel *model, s32 mode);
void CharaModel_SetDrawAll(s32 mode);
void Chara_Create(s32 idx, CharaModel *chara, ModelDesc *desc);
s32 CharaModel_FindFree(void);
void CharaModel_Load(s32 idx, CharaModel *model, ModelDesc *desc);
void CharaModel_Free(CharaModel *model, s32 unused);
void CharaModel_FreeAll(void);
void CharaModel_Stub(void);
void CharaModel_Restart(s32 idx, CharaModel *model, ModelDesc *desc);

#endif
