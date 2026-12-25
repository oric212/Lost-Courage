#include "common.h"
#include "gfx/camera.h"
#include "gfx/stage.h"

/* Things of a stage that have a model with a movement of their own. */

#define ITEM_BLOCK 0x3480 /* their textures' place in the graphics chip's memory */
#define ITEM_CLUT_BLOCK 0x3700
#define ITEM_KEEPS 0x40000000 /* can not be broken */

/* A box that is turned, with its corners. */
typedef struct {
    VuVec center;
    VuVec half;
    VuVec axis[3];
    VuMtx mtx;        /* 0x50 */
    VuVec corner[8];  /* 0x90 */
    VuVec turned[8];  /* 0x110 */
} ItemBox; /* 0x190 */

/* A part of a model; the next one follows it. */
typedef struct {
    s32 size;
    s32 unk4;
    s32 isLast;
    s32 unkC[0x21];
    VuMtx mtx;    /* 0x90 */
    VuVec origin; /* 0xD0 */
} ItemNode;

/* The space that a part of the model takes. */
typedef struct {
    f32 pos[3];
    s32 node;
    f32 half[3];
    s32 unk1C[4];
    s32 isLast; /* 0x2C */
} ItemBound; /* 0x30 */

typedef struct {
    u8 unk0[0xC];
    u16 length;
} ItemAnim;

void TexFile_Fix(void *out, void *file, void *base);
void TexFile_PlaceAll(void *tex, s32 block, s32 clutBlock);
void func_0029C8A8(void);
void func_0029D2D8(f32 *pos, f32 *angle);
void func_0029D5B0(VuMtx mtx);
void func_0029D920(VuMtx mtx);
void func_0029D9A0(VuMtx mtx);
void func_0029DEB8(f32 *out, VuMtx mtx, f32 *in);
void func_0029E9F0(void *model, s32 block, s32 clutBlock);
void func_0029EA78(void *model, void *anim, VuMtx mtx, f32 time);
void func_0029ED88(void *model);
u8 *func_0029EE90(void);
void StageDraw_SetItems(void);

Pack *gStageItemPack = NULL;

void ItemBox_Set(ItemBox *box, f32 x, f32 y, f32 z) {
    box->half[0] = x;
    box->half[1] = y;
    box->half[2] = z;
    box->half[3] = 0;
    box->corner[0][0] = x;
    box->corner[0][1] = y;
    box->corner[0][2] = z;
    box->corner[0][3] = 1.0f;
    box->corner[1][0] = -x;
    box->corner[1][1] = y;
    box->corner[1][2] = z;
    box->corner[1][3] = 1.0f;
    box->corner[2][0] = x;
    box->corner[2][1] = -y;
    box->corner[2][2] = z;
    box->corner[2][3] = 1.0f;
    box->corner[3][0] = -x;
    box->corner[3][1] = -y;
    box->corner[3][2] = z;
    box->corner[3][3] = 1.0f;
    box->corner[4][0] = x;
    box->corner[4][1] = y;
    box->corner[4][2] = -z;
    box->corner[4][3] = 1.0f;
    box->corner[5][0] = -x;
    box->corner[5][1] = y;
    box->corner[5][2] = -z;
    box->corner[5][3] = 1.0f;
    box->corner[6][0] = x;
    box->corner[6][1] = -y;
    box->corner[6][2] = -z;
    box->corner[6][3] = 1.0f;
    box->corner[7][0] = -x;
    box->corner[7][1] = -y;
    box->corner[7][2] = -z;
    box->corner[7][3] = 1.0f;
}

void ItemBox_Turn(ItemBox *box, VuMtx mtx) {
    sceVu0CopyMatrix(box->mtx, mtx);
    sceVu0ApplyMatrix(box->turned[0], box->mtx, box->corner[0]);
    sceVu0ApplyMatrix(box->turned[1], box->mtx, box->corner[1]);
    sceVu0ApplyMatrix(box->turned[2], box->mtx, box->corner[2]);
    sceVu0ApplyMatrix(box->turned[3], box->mtx, box->corner[3]);
    sceVu0ApplyMatrix(box->turned[4], box->mtx, box->corner[4]);
    sceVu0ApplyMatrix(box->turned[5], box->mtx, box->corner[5]);
    sceVu0ApplyMatrix(box->turned[6], box->mtx, box->corner[6]);
    sceVu0ApplyMatrix(box->turned[7], box->mtx, box->corner[7]);
}

void StageItem_Project(f32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf1, 0x0(%1)\n"
        "lqc2 $vf2, 0x10(%1)\n"
        "lqc2 $vf3, 0x20(%1)\n"
        "lqc2 $vf4, 0x30(%1)\n"
        "lqc2 $vf5, 0x0(%2)\n"
        "vmulax.xyzw $ACC, $vf1, $vf5x\n"
        "vmadday.xyzw $ACC, $vf2, $vf5y\n"
        "vmaddaz.xyzw $ACC, $vf3, $vf5z\n"
        "vmaddw.xyzw $vf6, $vf4, $vf0w\n"
        "vdiv $Q, $vf0w, $vf6w\n"
        "vwaitq\n"
        "vmulq.xyz $vf6, $vf6, $Q\n"
        "sqc2 $vf6, 0x0(%0)\n"
        : : "r"(out), "r"(mtx), "r"(in));
}

/* All corners of the box lie beyond the same border of the picture. */
s32 StageItem_IsBoxOff(ColBox *box) {
    VuMtx toScreen;
    VuVec corner[8];
    VuVec center;
    VuVec half;
    VuVec pos;
    VuVec screen;
    s32 out[5];
    s32 i;
    s32 num = 0;
    s32 outNum = 0;
    s32 last;

    memset(out, 0, sizeof(out));
    ColBox_GetCenter(box, center);
    ColBox_GetHalf(box, half);
    corner[0][0] = half[0];
    corner[0][1] = half[1];
    corner[0][2] = half[2];
    corner[0][3] = 1.0f;
    corner[1][0] = -half[0];
    corner[1][1] = half[1];
    corner[1][2] = half[2];
    corner[1][3] = 1.0f;
    corner[2][0] = half[0];
    corner[2][1] = -half[1];
    corner[2][2] = half[2];
    corner[2][3] = 1.0f;
    corner[3][0] = -half[0];
    corner[3][1] = -half[1];
    corner[3][2] = half[2];
    corner[3][3] = 1.0f;
    corner[4][0] = half[0];
    corner[4][1] = half[1];
    corner[4][2] = -half[2];
    corner[4][3] = 1.0f;
    corner[5][0] = -half[0];
    corner[5][1] = half[1];
    corner[5][2] = -half[2];
    corner[5][3] = 1.0f;
    corner[6][0] = half[0];
    corner[6][1] = -half[1];
    corner[6][2] = -half[2];
    corner[6][3] = 1.0f;
    corner[7][0] = -half[0];
    corner[7][1] = -half[1];
    corner[7][2] = -half[2];
    corner[7][3] = 1.0f;
    func_0029D920(toScreen);
    for (i = 0; i < 8; i++) {
        sceVu0AddVector(corner[i], corner[i], center);
        StageItem_Project(pos, toScreen, corner[i]);
        screen[0] = pos[0] - 1792.0f;
        screen[1] = pos[1] - 1824.0f;
        screen[2] = pos[2];
        last = outNum;
        if (screen[2] < 0.0f) {
            out[4]++;
            outNum++;
        }
        if (screen[0] < (f32)gCamera->left) {
            out[0]++;
            outNum++;
        }
        if ((f32)(gCamera->right + 1) < screen[0]) {
            out[1]++;
            outNum++;
        }
        if (screen[1] < (f32)gCamera->top) {
            out[2]++;
            outNum++;
        }
        if ((f32)(gCamera->bottom + 1) < screen[1]) {
            out[3]++;
            outNum++;
        }
        if (last != outNum) {
            num++;
        }
    }
    if (num == 8) {
        if (out[0] == 8) {
            return 1;
        }
        if (out[1] == 8) {
            return 1;
        }
        if (out[2] == 8) {
            return 1;
        }
        if (out[3] == 8) {
            return 1;
        }
        if (out[4] == 8) {
            return 1;
        }
    }
    return 0;
}

s32 StageItem_IsOff(ItemNode *node, ItemBound *bound) {
    ColBox box;
    s32 idx = 0;
    s32 i;

    ColBox_Clear(&box);
    while (1) {
        if (bound->node == idx) {
            VuVec pos;
            VuVec rel;
            VuVec turned;
            VuMtx mtx;
            ItemBox space;

            pos[0] = bound->pos[0];
            pos[1] = bound->pos[1];
            pos[2] = bound->pos[2];
            pos[3] = 1.0f;
            sceVu0SubVector(rel, pos, node->origin);
            func_0029DEB8(turned, node->mtx, rel);
            sceVu0CopyMatrix(mtx, node->mtx);
            sceVu0CopyVector(mtx[3], turned);
            ItemBox_Set(&space, bound->half[0], bound->half[1], bound->half[2]);
            ItemBox_Turn(&space, mtx);
            for (i = 0; i < 8; i++) {
                ColBox_AddPoint(&box, space.turned[i]);
            }
            if (bound->isLast) {
                break;
            }
            bound++;
        }
        if (node->isLast) {
            break;
        }
        idx++;
        node = (ItemNode *)((u8 *)node + node->size);
    }
    return StageItem_IsBoxOff(&box);
}

#define ITEM_LIST(info) ((StageItem *)((s32 *)(info) + (info)->item))
#define ITEM_PLACE(item) ((StagePlace *)((s32 *)D_00387AB0->info + (item)->place / 4))

/* Every movement starts at a time of its own. */
void StageItem_ResetTimes(void) {
    s32 i;
    StageInfo *info;
    StageItem *item;
    StagePlace *place;
    ItemAnim *anim;
    s32 model;

    if (gStageItemPack != NULL) {
        info = D_00387AB0->info;
        item = ITEM_LIST(info);
        for (i = 0; i < info->itemNum; i++) {
            model = item->model;
            if (model <= 0) {
                item++;
                continue;
            }
            if (!(item->kind & ITEM_KEEPS) && StageObj_IsBroken(i)) {
                item++;
                continue;
            }
            place = ITEM_PLACE(item);
            item++;
            anim = Pack_Get(gStageItemPack, model * 3 - 1);
            place->time = (f32)rand() / 2147483647.0f * (f32)anim->length;
        }
    }
}

void StageItem_Init(void) {
    s32 *file = gBattle->unk4;
    s32 i;
    s32 num;
    void *tex;
    u32 *model;

    if (file[10] == file[9]) {
        gStageItemPack = NULL;
    } else {
        gStageItemPack = (Pack *)(file + ((u32)file[9] >> 2));
        Pack_Fix(gStageItemPack);
        num = Pack_GetNum(gStageItemPack);
        for (i = 0; i < num; i += 3) {
            tex = Pack_Get(gStageItemPack, i);
            TexFile_Fix(&tex, tex, tex);
            model = Pack_Get(gStageItemPack, i + 1);
            func_0029E9F0(model + (model[0] >> 2), ITEM_BLOCK, ITEM_CLUT_BLOCK);
        }
        StageItem_ResetTimes();
    }
}

void StageItem_Term(void) {
    gStageItemPack = NULL;
}

void StageItem_Update(void) {
    s32 i;
    StageInfo *info;
    StageItem *item;
    StagePlace *place;
    ItemAnim *anim;
    s32 model;

    if (gStageItemPack != NULL && !(gBattle->flags & BATTLE_FLAG_100)) {
        info = D_00387AB0->info;
        item = ITEM_LIST(info);
        for (i = 0; i < info->itemNum; i++) {
            model = item->model;
            if (model <= 0) {
                item++;
                continue;
            }
            if (!(item->kind & ITEM_KEEPS) && StageObj_IsBroken(i)) {
                item++;
                continue;
            }
            place = ITEM_PLACE(item);
            item++;
            place->time += 2.0f;
            anim = Pack_Get(gStageItemPack, model * 3 - 1);
            if ((f32)anim->length < place->time) {
                place->time = 0.0f;
            }
        }
    }
}

void StageItem_Draw(void) {
    VuMtx mtx;
    VuVec angle;
    void *tex;
    s32 idx;
    s32 num;
    s32 i;
    s32 j;
    s32 isSent;
    u8 *packet;
    StageInfo *info;
    StageItem *item;
    StagePlace *place;
    u32 *file;
    void *anim;
    ItemNode *model;
    ItemBound *bound;

    if (gStageItemPack != NULL) {
        packet = func_0029EE90();
        idx = 1;
        func_0029D920(*(VuMtx *)(packet + 0xB0));
        func_0029D9A0(*(VuMtx *)(packet + 0xF0));
        StageDraw_SetItems();
        num = Pack_GetNum(gStageItemPack);
        info = D_00387AB0->info;
        for (i = 0; i < num; i += 3, idx++) {
            isSent = 0;
            tex = Pack_Get(gStageItemPack, i);
            file = Pack_Get(gStageItemPack, i + 1);
            model = (ItemNode *)(file + (file[0] >> 2));
            bound = (ItemBound *)(file + (file[1] >> 2));
            anim = Pack_Get(gStageItemPack, i + 2);
            item = (StageItem *)((s32 *)D_00387AB0->info + info->item);
            for (j = 0; j < info->itemNum; j++) {
                if (item->model != idx) {
                    item++;
                    continue;
                }
                if (!(item->kind & ITEM_KEEPS) && StageObj_IsBroken(j)) {
                    item++;
                    continue;
                }
                place = ITEM_PLACE(item);
                angle[0] = place->angle[0] / 180.0f * STAGE_PI;
                angle[1] = place->angle[1] / 180.0f * STAGE_PI;
                angle[2] = place->angle[2] / 180.0f * STAGE_PI;
                angle[3] = 1.0f;
                func_0029C8A8();
                func_0029D2D8(place->pos, angle);
                func_0029D5B0(mtx);
                func_0029EA78(model, anim, mtx, place->time);
                if (!StageItem_IsOff(model, bound)) {
                    if (!isSent) {
                        TexFile_PlaceAll(tex, ITEM_BLOCK, ITEM_CLUT_BLOCK);
                        isSent = 1;
                    }
                    func_0029ED88(model);
                }
                item++;
            }
        }
    }
}
