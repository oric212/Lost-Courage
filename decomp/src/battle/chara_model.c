#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_model.h"
#include "game/save_data.h"
#include "sys/lib.h"

/*
 * The models of fighters and things: taking the parts of a loaded file, palettes, the list of the model's parts.
 * The original file goes on behind 0x25E2D0.
 */

#define FILE_MODEL 0xACBB
#define MODELS_PER_CHARA 9

#define SLOT_COLORS 20 /* colour numbers for each palette slot */

CharaModelWork *gCharaModels = NULL;

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

void PoseBody_Init(CharaModel *model);
void CharaFace_Reset(CharaModel *model);
ModelExtra *CharaShadow_Alloc(void); /* a free one */
void CharaModel_MoveTex(u8 mode, void *data, s32 vramA, s32 vramB, s32 vramC, s32 vramD, u32 a, u32 b);
void CharaSway_Init(CharaModel *model);
void TexFile_Fix(ModelTex **out, void *file, void *base); /* turns a file's offsets into addresses */

s32 CharaModel_FindView(CharaModel *model) {
    s32 i;

    for (i = 0; i < MODEL_VIEWS; i++) {
        if (gCharaModels->view[i] == model) {
            return i;
        }
    }
    return 0;
}

s32 ModelSlot_Take(s32 slot) {
    s32 mask = 1 << slot;

    if (!(gCharaModels->slotMask & mask)) {
        gCharaModels->slotMask |= mask;
        return 1;
    }
    return 0;
}

s32 ModelSlot_Alloc(void) {
    s32 i;

    for (i = 1; i < MODEL_SLOTS; i++) {
        s32 mask = 1 << i;

        if (!(gCharaModels->slotMask & mask)) {
            gCharaModels->slotMask |= mask;
            return i;
        }
    }
    return 0;
}

void ModelSlot_Free(s32 slot) {
    gCharaModels->slotMask &= ~(1 << slot);
}

void CharaModel_LoadColors(CharaModel *model, s32 slot) {
    s32 first = model->files.data->texFirst;
    s32 num = model->files.data->texNum;
    ModelTex *tex = model->files.tex;
    s32 n = 0;
    s32 i;

    for (i = 0; i < tex->num; i++) {
        if (i >= first && i < first + num) {
            model->draw.oldColor[n] = gCharaModels->color[slot * SLOT_COLORS + 1 + n];
            n++;
        }
    }
}

/* The last bytes of the palettes become numbers; `color` keeps what stood there. */
void CharaModel_NumberColors(CharaModel *model, s32 slot) {
    ModelFiles *files = &model->files;
    ModelTex *texB = model->files.texB;
    u8 *clutC = NULL;
    ModelTex *tex = model->files.tex;
    s32 first = model->files.data->texFirst;
    s32 n = 0;
    s32 num = model->files.data->texNum;
    s32 color = slot * SLOT_COLORS >= 256 ? slot * SLOT_COLORS - 256 : slot * SLOT_COLORS;
    s32 skip = files->data->unk2C;
    s32 i;
    s32 j;

    if (skip == 0) {
        skip = -1;
    }
    for (i = 0; i < tex->num; i++) {
        if (i >= first && i < first + num) {
            u8 *clut = tex->entry[i].clut;
            u8 *clutB = tex->entry[i + num].clut;
            s32 old;

            if (texB != NULL) {
                clutC = texB->entry[i].clut + CLUT_HEAD;
            }
            old = 0;
            if (skip != i) {
                for (j = 0; j < 16; j++) {
                    old = clut[CLUT_HEAD + j * 4 + 3];
                    clut[CLUT_HEAD + j * 4 + 3] = color + n + 1;
                    clutB[CLUT_HEAD + j * 4 + 3] = color + n + 1;
                    if (texB != NULL) {
                        clutC[j * 4 + 3] = color + n + 1;
                    }
                }
            }
            gCharaModels->color[slot * SLOT_COLORS + n + 1] = old;
            n++;
        }
    }
    {
        ModelTex *texC = files->texC;

        if (texC != NULL) {
            u8 *clut = tex->entry[files->data->unk22].clut + CLUT_HEAD;

            for (i = 0; i < texC->num; i++) {
                ModelColor *out = (ModelColor *)(texC->entry[i].clut + CLUT_HEAD);

                for (j = 0; j < 16; j++) {
                    out[j].a = clut[j * 4 + 3];
                }
            }
        }
    }
}

ModelNode *ModelNode_GetLast(ModelNode **list) {
    ModelNode *node = *list;
    ModelNode *last = NULL;
    ModelNode *next;

    if (node != NULL) {
        do {
            last = node;
            next = last->next;
            node = next;
        } while (next != NULL);
    }
    return last;
}

#ifdef NON_MATCHING
/* The code is the original's; only our assembler moves the last `move` into the delay slot of `jr`, where the original
 * has a nop. */
ModelNode *ModelNode_Alloc(void) {
    ModelNode *node;

    if (gCharaModels->freeNodes != NULL) {
        node = gCharaModels->freeNodes;
        gCharaModels->freeNodes = node->next;
    } else {
        if (gCharaModels->nodeNum < MODEL_NODES - 1) {
            node = &gCharaModels->node[gCharaModels->nodeNum++];
        } else {
            return NULL;
        }
    }
    return node;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/chara_model", ModelNode_Alloc);
#endif

void CharaModel_FreeNodes(CharaModel *model) {
    ModelNode **list = &model->nodes.first;
    ModelNode *node;
    ModelNode *next;

    while (*list != NULL) {
        node = *list;
        *list = node->next;
        next = gCharaModels->freeNodes;
        node->prev = NULL;
        node->next = next;
        gCharaModels->freeNodes = node;
    }
}

void CharaModel_MakeNodes(CharaModel *model) {
    ModelNodeList *list = &model->nodes;
    ModelPart *part = (ModelPart *)model->files.mesh;
    ModelNode *node;
    ModelNode *last;

    for (;;) {
        node = ModelNode_Alloc();
        node->id = part->id;
        last = ModelNode_GetLast(&list->first);
        if (last == NULL) {
            list->first = node;
            node->prev = NULL;
            node->next = NULL;
        } else {
            last->next = node;
            node->prev = last;
            node->next = NULL;
        }
        if (part->isLast) {
            break;
        }
        part = (ModelPart *)((u8 *)part + part->size);
    }
    list->cur = list->first;
}

/* Part `n` of a file; it is empty when the next one begins at the same place. */
#define HAS_PART(file, n) ((file)[(n) + 1] != (file)[n])
#define GET_PART(file, n) ((file) + ((file)[n] >> 2))

void CharaModel_Setup(CharaModel *model) {
    ModelFiles *files = &model->files;
    ModelCoord *coord = &model->coord;
    ModelDraw *draw = &model->draw;
    VuVec *unkD20 = &model->unkD20;
    u8 *unkD60 = model->unkD60;
    ModelDesc *desc;
    s32 voices;
    s32 i;

    model->isUsed = 1;
    model->unk14 = 0;
    desc = model->desc;
    files->model = (ModelData *)GET_PART(desc->file, 3);
    files->texFile = (ModelTex *)GET_PART(desc->file, 4);
    if (HAS_PART(desc->file, 18)) {
        files->unk93C = GET_PART(desc->file, 18);
    }
    if (HAS_PART(desc->file, 23)) {
        files->unk940 = GET_PART(desc->file, 23);
    }
    if (HAS_PART(desc->file, 20)) {
        files->unk95C = GET_PART(desc->file, 20);
    }
    if (HAS_PART(desc->file, 24)) {
        files->unk964 = GET_PART(desc->file, 24);
    }
    if (HAS_PART(desc->file, 25)) {
        files->unk968 = GET_PART(desc->file, 25);
    }
    if (HAS_PART(desc->file, 19)) {
        files->unk958 = GET_PART(desc->file, 19);
    }
    if (HAS_PART(desc->file, 21)) {
        files->unk970 = GET_PART(desc->file, 21);
    }
    if (HAS_PART(desc->file, 1)) {
        if (HAS_PART(desc->file, 250)) {
            files->unk96C = GET_PART(desc->file, 250);
        }
        if (HAS_PART(desc->file, 249)) {
            files->unk974 = GET_PART(desc->file, 249);
        }
    } else {
        files->unk96C = NULL;
        files->unk974 = NULL;
    }
    if (HAS_PART(desc->file, 2)) {
        files->unk728 = GET_PART(desc->file, 2);
    } else {
        files->unk728 = NULL;
    }
    if (desc->motions != NULL) {
        if (gBattle->flags & 3) {
            for (i = 0; i < MODEL_MOTIONS; i++) {
                if (HAS_PART(desc->motions, i + 1)) {
                    files->motion[i] = GET_PART(desc->motions, i + 1);
                }
            }
        } else {
            for (i = 0; i < 50; i++) {
                if (HAS_PART(desc->motions, i + 1)) {
                    files->motion[i] = GET_PART(desc->motions, i + 1);
                }
            }
        }
    }
    for (i = 0; i < 8; i++) {
        if (HAS_PART(desc->file, i + 26)) {
            files->unk708[i] = GET_PART(desc->file, i + 26);
        }
    }
    if (desc->extra != NULL) {
        for (i = 0; i < 6; i++) {
            if (i == 5) {
                files->unk924[i] = NULL;
            } else if (HAS_PART(desc->extra, i + 1)) {
                files->unk924[i] = GET_PART(desc->extra, i + 1);
            }
            if (files->unk924[i] != NULL) {
                if (HAS_PART(files->unk924[i], 1)) {
                    files->unk944[i] = GET_PART(files->unk924[i], 1);
                }
            }
        }
    }
    if (HAS_PART(desc->file, 38)) {
        files->unk72C = GET_PART(desc->file, 38);
    } else {
        files->unk72C = NULL;
    }
    if (HAS_PART(desc->file, 39)) {
        files->unk730 = GET_PART(desc->file, 39);
    } else {
        files->unk730 = NULL;
    }
    if (HAS_PART(desc->file, 40)) {
        files->unk734 = GET_PART(desc->file, 40);
    } else {
        files->unk734 = NULL;
    }
    for (i = 0; i < 8; i++) {
        if (HAS_PART(desc->file, i + 26)) {
            files->unk8F4[i] = GET_PART(desc->file, i + 26);
        } else {
            files->unk8F4[i] = NULL;
        }
    }
    for (i = 0; i < 4; i++) {
        if (HAS_PART(desc->file, i + 34)) {
            files->unk914[i] = GET_PART(desc->file, i + 34);
        } else {
            files->unk914[i] = NULL;
        }
    }
    if (HAS_PART(desc->file, 22)) {
        files->unk960 = GET_PART(desc->file, 22);
    } else {
        files->unk960 = NULL;
    }
    voices = gSaveData->flags & 1 ? MODEL_VOICES : 0;
    if (HAS_PART(desc->file, 1)) {
        for (i = 0; i < MODEL_VOICES; i++) {
            if (HAS_PART(desc->file, voices + i + 49)) {
                files->voice[i] = GET_PART(desc->file, voices + i + 49);
            } else {
                files->voice[i] = NULL;
            }
        }
    } else {
        for (i = 0; i < 70; i++) {
            if (HAS_PART(desc->file, voices + i + 49)) {
                files->voice[i] = GET_PART(desc->file, voices + i + 49);
            } else {
                files->voice[i] = NULL;
            }
        }
    }
    for (i = 0; i < 11; i++) {
        if (HAS_PART(desc->file, i + 7)) {
            files->unk738[i] = GET_PART(desc->file, i + 7);
        } else {
            files->unk738[i] = NULL;
        }
    }
    if (HAS_PART(desc->file, 48)) {
        files->unk40 = GET_PART(desc->file, 48);
    } else {
        files->unk40 = NULL;
    }
    files->data = files->model;
    files->mesh = (u8 *)files->data + files->data->mesh;
    switch (model->idx % 2) {
        case 0:
            draw->vramA = 0x3480;
            draw->vramB = 0x3C00;
            draw->vramE = 0x3D00;
            draw->vramC = 0x3D40;
            draw->vramD = 0x3E40;
            break;
        case 1:
            draw->vramA = 0x30C0;
            draw->vramB = 0x3AC0;
            draw->vramE = 0x3BC0;
            draw->vramC = 0x3DC0;
            draw->vramD = 0x3E44;
            break;
    }
    draw->unkAC = files->data->unk30 == 0.0f ? 18.0f : files->data->unk30;
    draw->unkB0 = files->data->unk34 == 0.0f ? 120.0f : files->data->unk34;
    draw->unkB4 = files->data->unk38 == 0.0f ? 40.0f : files->data->unk38;
    draw->unkB8 = files->data->unk3C == 0.0f ? 120.0f : files->data->unk3C;
    TexFile_Fix(&files->tex, files->texFile, files->texFile);
    if (HAS_PART(desc->file, 5)) {
        files->texB = (ModelTex *)GET_PART(desc->file, 5);
        TexFile_Fix(&files->texB, files->texB, files->texB);
    } else {
        files->texB = NULL;
    }
    if (HAS_PART(desc->file, 6)) {
        files->texC = (ModelTex *)GET_PART(desc->file, 6);
        TexFile_Fix(&files->texC, files->texC, files->texC);
    } else {
        files->texC = NULL;
    }
    if (HAS_PART(desc->file, 1)) {
        files->texD = (ModelTex *)GET_PART(desc->file, 1);
        TexFile_Fix(&files->texD, files->texD, files->texD);
    } else {
        files->texD = NULL;
    }
    if (!(files->data->flags & MODEL_FLAG_READY)) {
        CharaModel_MoveTex(0, files->mesh, draw->vramA, draw->vramB, 0x3D40, draw->vramE, 0x7FFFFFFF, 0x7FFFFFFF);
        for (i = 0; i < 11; i++) {
            if (files->unk738[i] != NULL) {
                CharaModel_MoveTex(1, files->unk738[i], draw->vramA, draw->vramB, 0x3D40, draw->vramE, 0, 0);
            }
        }
        draw->slot = ModelSlot_Alloc();
        CharaModel_NumberColors(model, draw->slot);
        files->data->vram[0] = draw->vramA;
        files->data->vram[1] = draw->vramB;
        files->data->vram[2] = draw->vramE;
        files->data->vram[3] = draw->vramC;
        files->data->vram[4] = draw->vramD;
        files->data->slot = draw->slot;
        files->data->flags |= MODEL_FLAG_READY;
    } else {
        draw->vramA = files->data->vram[0];
        draw->vramB = files->data->vram[1];
        draw->vramE = files->data->vram[2];
        draw->vramC = files->data->vram[3];
        draw->vramD = files->data->vram[4];
        draw->slot = files->data->slot;
        ModelSlot_Take(draw->slot);
    }
    CharaModel_LoadColors(model, draw->slot);
    CharaModel_MakeNodes(model);
    if (HAS_PART(desc->file, 23)) {
        CharaSway_Init(model);
    }
    CharaModel_SetDraw(model, 0);
    sceVu0CopyVector(coord->pos, gVecZeroPoint);
    sceVu0CopyVector(coord->unk20, gVecZeroPoint);
    sceVu0CopyVector(coord->angle, gVecZeroPoint);
    sceVu0UnitMatrix(coord->mtx);
    sceVu0CopyVector(unkD20[0], gVecZeroPoint);
    sceVu0CopyVector(unkD20[1], gVecZeroPoint);
    sceVu0CopyVector(unkD20[2], gVecZeroPoint);
    coord->unk54 = 1.0f;
    *(f32 *)&unkD60[0x24] = 1.0f;
    model->unkBE8 = 2.0f;
    PoseBody_Init(model);
    CharaFace_Reset(model);
}

/* The voices again, from a file of the battle. */
void CharaModel_SetVoices(CharaModel *model) {
    ModelFiles *files = &model->files;
    s32 voices = gSaveData->flags & 1 ? MODEL_VOICES : 0;
    BattleFiles *battleFiles = &gBattle->files;
    s32 i;

    for (i = 0; i < MODEL_VOICES; i++) {
        u32 *file = battleFiles->unk8;
        s32 part = voices + i + 5;

        if (HAS_PART(file, part)) {
            files->voice[i] = GET_PART(file, part);
        } else {
            files->voice[i] = NULL;
        }
    }
    {
        u32 *file = battleFiles->unk8;

        if (HAS_PART(file, 3)) {
            files->unk730 = GET_PART(file, 3);
        } else {
            files->unk730 = NULL;
        }
    }
}

void CharaModel_Create(s32 idx, CharaModel *model, ModelDesc *desc, u8 hasExtra) {
    ModelExtra **extra = &model->extra;

    memset(model, 0, sizeof(CharaModel));
    model->idx = idx;
    model->view = CharaModel_FindView(model);
    model->isUsed = 1;
    model->desc = desc;
    CharaModel_Setup(model);
    if (hasExtra) {
        *extra = CharaShadow_Alloc();
    }
}

/* Another model, other textures, or both. */
void CharaModel_Change(CharaModel *model, ModelData *data, ModelTex *tex) {
    ModelFiles *files = &model->files;
    ModelDraw *draw = &model->draw;
    ModelCoord *coord = &model->coord;

    if (data != NULL) {
        CharaModel_FreeNodes(model);
        files->model = data;
        files->data = data;
        files->mesh = (u8 *)data + data->mesh;
        CharaModel_MoveTex(0, files->mesh, draw->vramA, draw->vramB, 0x3D40, draw->vramE, 0x7FFFFFFF, 0x7FFFFFFF);
        if (files->data->flags & MODEL_FLAG_1000000) {
            draw->flags = 0x2001E;
        } else {
            draw->flags = 0x1001E;
        }
        CharaModel_MakeNodes(model);
        draw->unkAC = files->data->unk30 == 0.0f ? 18.0f : files->data->unk30;
        draw->unkB0 = files->data->unk34 == 0.0f ? 120.0f : files->data->unk34;
        draw->unkB4 = files->data->unk38 == 0.0f ? 40.0f : files->data->unk38;
        draw->unkB8 = files->data->unk3C == 0.0f ? 120.0f : files->data->unk3C;
    }
    if (tex != NULL) {
        ModelSlot_Free(draw->slot);
        draw->slot = ModelSlot_Alloc();
        files->texFile = tex;
        TexFile_Fix(&files->tex, files->texFile, files->texFile);
        CharaModel_NumberColors(model, draw->slot);
        CharaModel_LoadColors(model, draw->slot);
    }
    sceVu0CopyVector(coord->pos, gVecZeroPoint);
    sceVu0CopyVector(coord->unk20, gVecZeroPoint);
    sceVu0CopyVector(coord->angle, gVecZeroPoint);
    sceVu0UnitMatrix(coord->mtx);
    coord->unk20[0] = model->idx == 0 ? 1.0f : -1.0f;
    coord->unk20[1] = 0.0f;
}

void CharaModel_SetDraw(CharaModel *model, s32 mode) {
    ModelDraw *draw = &model->draw;
    ModelFiles *files = &model->files;

    draw->flags = 0x1E;
    if (mode == 1) {
        draw->flags = 0x2000001E;
    }
    if (files->data->flags & MODEL_FLAG_1000000) {
        draw->flags |= MODEL_DRAW_20000;
    } else {
        draw->flags |= MODEL_DRAW_10000;
    }
}

void CharaModel_SetDrawAll(s32 mode) {
    s32 i;

    for (i = 0; i < gCharaModels->charaNum; i++) {
        CharaModel_SetDraw((CharaModel *)gCharaModels->chara[i], mode);
    }
}

void Chara_Create(s32 idx, CharaModel *chara, ModelDesc *desc) {
    ModelDraw *draw = &chara->draw;
    ModelExtra **extra = &chara->extra;

    CharaModel_FreeNodes(chara);
    ModelSlot_Free(draw->slot);
    if (*extra != NULL) {
        (*extra)->isUsed = 0;
    }
    memset(chara, 0, CHARA_SIZE);
    CharaModel_Create(idx, chara, desc, 1);
    chara->chara = ((u8 *)chara->files.unk93C)[0x3D];
    chara->variant = (desc->fileId - FILE_MODEL) % MODELS_PER_CHARA;
}

/* A model that is not used, -1: none. */
s32 CharaModel_FindFree(void) {
    s32 i;

    for (i = 0; i < gCharaModels->modelNum; i++) {
        if (!gCharaModels->model[i].isUsed) {
            return i;
        }
    }
    return -1;
}

void CharaModel_Load(s32 idx, CharaModel *model, ModelDesc *desc) {
    ModelDraw *draw = &model->draw;
    ModelExtra **extra = &model->extra;

    CharaModel_FreeNodes(model);
    ModelSlot_Free(draw->slot);
    if (*extra != NULL) {
        (*extra)->isUsed = 0;
    }
    memset(model, 0, sizeof(CharaModel));
    CharaModel_Create(idx, model, desc, 1);
    model->chara = (desc->fileId - FILE_MODEL) / MODELS_PER_CHARA;
    model->variant = (desc->fileId - FILE_MODEL) % MODELS_PER_CHARA;
}

void CharaModel_Free(CharaModel *model, s32 unused) {
    ModelExtra **extra = &model->extra;
    ModelDraw *draw = &model->draw;

    CharaModel_FreeNodes(model);
    ModelSlot_Free(draw->slot);
    if (*extra != NULL) {
        (*extra)->isUsed = 0;
    }
    memset(model, 0, sizeof(CharaModel));
}

void CharaModel_FreeAll(void) {
    s32 i;

    for (i = 0; i < gCharaModels->modelNum; i++) {
        CharaModel *model = gCharaModels->model + i;

        if (model->isUsed) {
            CharaModel_Free(model, 0);
        }
    }
}

void CharaModel_Stub(void) {
}

void CharaModel_Restart(s32 idx, CharaModel *model, ModelDesc *desc) {
    ModelSlot_Free(model->draw.slot);
    CharaModel_FreeNodes(model);
    memset(model, 0, sizeof(CharaModel));
    model->idx = idx;
    model->desc = desc;
    CharaModel_Setup(model);
}
