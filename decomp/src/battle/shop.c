#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/stg_col.h"
#include "sys/file.h"
#include "sys/vu0.h"
#include "common.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "sys/file.h"

/*
 * The screen where items are bought and sold (guess); the file goes on behind 0x244708. An item is offered from a
 * rank on, and the higher ranks pay less.
 */

#define SHOP_GROUPS 4
#define SHOP_LIST_MAX 256
#define SHOP_ITEMS 579
#define SHOP_RANKS 4
#define SHOP_TEXTURES 33
#define SHOP_ANIMS 4
#define SHOP_RANK_CARD 363 /* the first of the four items that raise the rank */

/* ShopItem.flags */
#define ITEM_HIDDEN 0x41
#define ITEM_BUY 2
#define ITEM_SELL 4

/* The part of an archive with a number. */
#define ARCHIVE_PART(archive, idx) ((archive) + ((archive)[idx] >> 2))

typedef struct {
    s32 flags;
    s32 id;
    s32 group;
    s32 rank;
    u8 unk10[0x20];
} ShopItem; /* 0x30 */

typedef struct {
    s32 rank;
    s32 percent;
} ShopRank;

typedef struct {
    u8 unk0[0x10];
    u8 *data;
} ShopTex;

typedef struct {
    u8 unk0[0x28];
} ShopAnim;

typedef struct {
    ShopAnim anim[SHOP_ANIMS];
    void *file; /* 0xA0 */
    u32 *archive;
    u32 *unkA8;
    u32 *unkAC;
    ShopTex *tex[SHOP_TEXTURES]; /* 0xB0 */
    u8 *picture[46]; /* 0x134 */
    u8 unk1EC[0x24];
    s32 list[SHOP_GROUPS][SHOP_LIST_MAX]; /* 0x210 */
    s32 listNum[SHOP_GROUPS]; /* 0x1210 */
    s32 group; /* 0x1220 */
    u8 unk1224[8];
    s32 flags; /* 0x122C */
    u8 unk1230[0x1C];
    s32 itemNum; /* 0x124C */
    ShopItem *item;
    u32 *unk1254;
    ShopRank rankTable[SHOP_RANKS]; /* 0x1258 */
    u32 *unk1278;
    u32 *unk127C;
    u32 *unk1280;
    s32 rank; /* 0x1284 */
    s32 wait;
} ShopWork; /* 0x128C */

ShopWork *gShop = NULL;

void ScreenLine_Init(u32 *data, u8 *picture);
void ScreenLine_Term(void);
void func_00250BF0(u32 *data);
void func_00250D90(void);
void func_002510E0(void);
void func_0026E7F0(ShopAnim *anim, u32 *data, u8 **picture);
void func_0026E908(ShopAnim *anim);
void func_0026E9E8(ShopAnim *anim);
void func_0026EAE0(ShopAnim *anim, u32 rate);
s32 func_0026EB70(ShopAnim *anim);
void func_00286568(ShopTex **tex, u32 *data, u32 *base);
void func_00297FE0(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void func_00298130(s32 a, s32 b);
void func_00298158(s32 a);
u32 *func_002B24C8(void *file, s32 a, s32 b); /* unpacks a file */
void *memset(void *dst, s32 value, u32 size);

/* Lists what can be bought. */
void Shop_ListBuy(void) {
    s32 i;
    s32 j;

    for (i = 0; i < SHOP_GROUPS; i++) {
        for (j = 0; j < SHOP_LIST_MAX; j++) {
            gShop->list[i][j] = -1;
        }
    }
    memset(gShop->listNum, 0, sizeof(gShop->listNum));
    for (i = 0; i < gShop->itemNum; i++) {
        if (gShop->item[i].group >= SHOP_GROUPS || (gShop->item[i].flags & ITEM_HIDDEN)) {
            continue;
        }
        if (!(gShop->item[i].flags & ITEM_BUY)) {
            continue;
        }
        if (gShop->rankTable[gShop->rank].rank >= gShop->item[i].rank) {
            gShop->list[gShop->item[i].group][gShop->listNum[gShop->item[i].group]] = gShop->item[i].id;
            gShop->listNum[gShop->item[i].group]++;
        }
    }
}

/* Lists what the player has and can sell. */
void Shop_ListSell(void) {
    s32 i;
    s32 j;

    for (i = 0; i < SHOP_GROUPS; i++) {
        for (j = 0; j < SHOP_LIST_MAX; j++) {
            gShop->list[i][j] = -1;
        }
    }
    memset(gShop->listNum, 0, sizeof(gShop->listNum));
    for (i = 0; i < SHOP_ITEMS; i++) {
        if (gShop->item[i].group >= SHOP_GROUPS || (gShop->item[i].flags & ITEM_HIDDEN)) {
            continue;
        }
        if (!(gShop->item[i].flags & ITEM_SELL)) {
            continue;
        }
        if (gSaveData->unk1F30[i].unk2 > 0) {
            gShop->list[gShop->item[i].group][gShop->listNum[gShop->item[i].group]] = gShop->item[i].id;
            gShop->listNum[gShop->item[i].group]++;
        }
    }
}

void Shop_Init(void) {
    s32 i;
    ShopWork *work = Mem_Alloc(sizeof(ShopWork));

    gShop = work;
    memset(work, 0, sizeof(ShopWork));
    gShop->rankTable[0].rank = 1;
    gShop->rankTable[0].percent = 100;
    gShop->rankTable[1].rank = 2;
    gShop->rankTable[1].percent = 90;
    gShop->rankTable[2].rank = 3;
    gShop->rankTable[2].percent = 80;
    gShop->rankTable[3].rank = 4;
    gShop->rankTable[3].percent = 50;
    if (gShop->file == NULL) {
        File_LoadStep(gGameWork->fileBase + 0xD, NULL, 1);
        do {
        } while ((gShop->file = (void *)File_LoadStep(0, NULL, 0)) == NULL);
    }
    gShop->archive = func_002B24C8(gShop->file, 0, 0);
    if (gGameWork->unk1C == 5) {
        func_00298158(0);
    } else {
        func_00298130(0, 17);
    }
    for (i = 0; i < SHOP_TEXTURES; i++) {
        s32 parts[SHOP_TEXTURES] = { 3,  14, 13, 15, 2,  4,  5,  7,  8,  9,  10, 28, 11, 12, 16, 17, 18,
                                     19, 21, 23, 26, 29, 31, 27, 24, 20, 22, 25, 33, 34, 35, 44, 45 };

        func_00286568(&gShop->tex[i], ARCHIVE_PART(gShop->archive, parts[i]), ARCHIVE_PART(gShop->archive, parts[i]));
    }
    gShop->picture[0] = gShop->tex[13]->data + 0x40;
    gShop->picture[1] = gShop->tex[13]->data;
    gShop->picture[2] = gShop->tex[3]->data + 0x140;
    gShop->picture[3] = gShop->tex[3]->data;
    gShop->picture[4] = gShop->tex[3]->data;
    gShop->picture[5] = gShop->tex[3]->data;
    gShop->picture[6] = gShop->tex[21]->data + 0x40;
    gShop->picture[7] = gShop->tex[21]->data;
    gShop->picture[8] = gShop->tex[31]->data;
    gShop->picture[9] = gShop->tex[1]->data;
    gShop->picture[10] = gShop->tex[1]->data;
    gShop->picture[11] = gShop->tex[1]->data;
    gShop->picture[12] = gShop->tex[16]->data;
    gShop->picture[35] = gShop->tex[18]->data;
    gShop->picture[13] = gShop->tex[17]->data;
    gShop->picture[14] = gShop->tex[23]->data;
    gShop->picture[15] = gShop->tex[17]->data + 0x40;
    gShop->picture[16] = gShop->tex[10]->data;
    gShop->picture[17] = gShop->tex[15]->data;
    gShop->picture[18] = gShop->tex[8]->data;
    gShop->picture[19] = gShop->tex[8]->data + 0x40;
    gShop->picture[20] = gShop->tex[2]->data;
    gShop->picture[21] = gShop->tex[2]->data;
    gShop->picture[22] = gShop->tex[2]->data;
    gShop->picture[23] = gShop->tex[26]->data;
    gShop->picture[24] = gShop->tex[20]->data;
    gShop->picture[26] = gShop->tex[12]->data;
    gShop->picture[27] = gShop->tex[14]->data;
    gShop->picture[29] = gShop->tex[4]->data;
    gShop->picture[30] = gShop->tex[25]->data;
    gShop->picture[31] = gShop->tex[9]->data;
    gShop->picture[32] = gShop->tex[27]->data;
    gShop->picture[33] = gShop->tex[11]->data;
    gShop->picture[34] = gShop->tex[5]->data;
    gShop->picture[25] = gShop->tex[32]->data;
    gShop->picture[36] = gShop->tex[24]->data;
    gShop->picture[37] = gShop->tex[6]->data;
    gShop->picture[38] = gShop->tex[6]->data + 0x40;
    gShop->picture[39] = gShop->tex[6]->data + 0x80;
    gShop->picture[40] = gShop->tex[28]->data;
    gShop->picture[41] = gShop->tex[29]->data;
    gShop->picture[42] = gShop->tex[30]->data;
    gShop->picture[43] = gShop->tex[19]->data;
    gShop->picture[44] = gShop->tex[7]->data;
    gShop->picture[45] = gShop->tex[18]->data;
    ScreenLine_Init(ARCHIVE_PART(gShop->archive, 46), gShop->tex[22]->data);
    gShop->unk1278 = ARCHIVE_PART(gShop->archive, 43);
    gShop->unk127C = ARCHIVE_PART(gShop->archive, 42);
    gShop->unk1280 = ARCHIVE_PART(gShop->archive, 41);
    func_0026E7F0(&gShop->anim[1], ARCHIVE_PART(gShop->archive, 1), &gShop->picture[0]);
    func_0026EAE0(&gShop->anim[1], 60);
    func_0026E7F0(&gShop->anim[0], ARCHIVE_PART(gShop->archive, 6), &gShop->picture[37]);
    func_0026EAE0(&gShop->anim[0], 60);
    func_0026E7F0(&gShop->anim[2], ARCHIVE_PART(gShop->archive, 47), &gShop->picture[43]);
    func_0026E7F0(&gShop->anim[3], ARCHIVE_PART(gShop->archive, 32), &gShop->picture[40]);
    gShop->unkA8 = ARCHIVE_PART(gShop->archive, 36);
    gShop->unkAC = ARCHIVE_PART(gShop->archive, 40);
    gShop->unk1254 = ARCHIVE_PART(gShop->archive, 39);
    {
        u32 *data = ARCHIVE_PART(gShop->archive, 37);

        gShop->itemNum = *data++;
        gShop->item = (ShopItem *)data;
    }
    func_00250BF0(ARCHIVE_PART(gShop->archive, 38));
    if (gSaveData->unk1F30[SHOP_RANK_CARD + 3].unk2 > 0) {
        gShop->rank = 3;
    } else if (gSaveData->unk1F30[SHOP_RANK_CARD + 2].unk2 > 0) {
        gShop->rank = 2;
    } else if (gSaveData->unk1F30[SHOP_RANK_CARD + 1].unk2 > 0) {
        gShop->rank = 1;
    } else if (gSaveData->unk1F30[SHOP_RANK_CARD].unk2 > 0) {
        gShop->rank = 0;
    }
    gShop->wait = 1;
}

void Shop_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < SHOP_ANIMS; i++) {
        func_0026E908(&gShop->anim[i]);
    }
    func_00250D90();
    Mem_Free(gShop->archive);
    Mem_Free(gShop->file);
    Mem_Free(gShop);
}

/* The window's sounds, and its moving pictures. */
void Shop_StepAnims(void) {
    s32 i;

    if (func_0026EB70(&gShop->anim[1]) & 0x10) {
        if (gGameWork->unk1C == 5) {
            func_00297FE0(2, 2, 0x40, 0x40, 1);
        } else {
            func_00297FE0(4, 2, 0x40, 0x40, 1);
        }
    }
    if (func_0026EB70(&gShop->anim[1]) & 0x20) {
        if (gGameWork->unk1C == 5) {
            func_00297FE0(2, 3, 0x40, 0x40, 1);
        } else {
            func_00297FE0(4, 3, 0x40, 0x40, 1);
        }
    }
    for (i = 0; i < SHOP_ANIMS; i++) {
        func_0026E9E8(&gShop->anim[i]);
    }
    func_002510E0();
}
