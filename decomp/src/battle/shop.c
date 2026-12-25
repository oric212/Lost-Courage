#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/stg_col.h"
#include "gfx/movie.h"
#include "screen/screen_line.h"
#include "sys/file.h"
#include "sys/vu0.h"
#include "common.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/movie.h"
#include "screen/screen_line.h"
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
    Movie anim[SHOP_ANIMS];
    void *file; /* 0xA0 */
    u32 *archive;
    u32 *unkA8;
    u32 *unkAC;
    ShopTex *tex[SHOP_TEXTURES]; /* 0xB0 */
    MoviePic *picture[46]; /* 0x134 */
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

#define SHOP_PICTURE(i, clut) ((MoviePic *)(gShop->tex[i]->data + (clut) * 0x40))

ShopWork *gShop = NULL;

void func_00250BF0(u32 *data);
void func_00250D90(void);
void func_002510E0(void);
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
    gShop->picture[0] = SHOP_PICTURE(13, 1);
    gShop->picture[1] = SHOP_PICTURE(13, 0);
    gShop->picture[2] = SHOP_PICTURE(3, 5);
    gShop->picture[3] = SHOP_PICTURE(3, 0);
    gShop->picture[4] = SHOP_PICTURE(3, 0);
    gShop->picture[5] = SHOP_PICTURE(3, 0);
    gShop->picture[6] = SHOP_PICTURE(21, 1);
    gShop->picture[7] = SHOP_PICTURE(21, 0);
    gShop->picture[8] = SHOP_PICTURE(31, 0);
    gShop->picture[9] = SHOP_PICTURE(1, 0);
    gShop->picture[10] = SHOP_PICTURE(1, 0);
    gShop->picture[11] = SHOP_PICTURE(1, 0);
    gShop->picture[12] = SHOP_PICTURE(16, 0);
    gShop->picture[35] = SHOP_PICTURE(18, 0);
    gShop->picture[13] = SHOP_PICTURE(17, 0);
    gShop->picture[14] = SHOP_PICTURE(23, 0);
    gShop->picture[15] = SHOP_PICTURE(17, 1);
    gShop->picture[16] = SHOP_PICTURE(10, 0);
    gShop->picture[17] = SHOP_PICTURE(15, 0);
    gShop->picture[18] = SHOP_PICTURE(8, 0);
    gShop->picture[19] = SHOP_PICTURE(8, 1);
    gShop->picture[20] = SHOP_PICTURE(2, 0);
    gShop->picture[21] = SHOP_PICTURE(2, 0);
    gShop->picture[22] = SHOP_PICTURE(2, 0);
    gShop->picture[23] = SHOP_PICTURE(26, 0);
    gShop->picture[24] = SHOP_PICTURE(20, 0);
    gShop->picture[26] = SHOP_PICTURE(12, 0);
    gShop->picture[27] = SHOP_PICTURE(14, 0);
    gShop->picture[29] = SHOP_PICTURE(4, 0);
    gShop->picture[30] = SHOP_PICTURE(25, 0);
    gShop->picture[31] = SHOP_PICTURE(9, 0);
    gShop->picture[32] = SHOP_PICTURE(27, 0);
    gShop->picture[33] = SHOP_PICTURE(11, 0);
    gShop->picture[34] = SHOP_PICTURE(5, 0);
    gShop->picture[25] = SHOP_PICTURE(32, 0);
    gShop->picture[36] = SHOP_PICTURE(24, 0);
    gShop->picture[37] = SHOP_PICTURE(6, 0);
    gShop->picture[38] = SHOP_PICTURE(6, 1);
    gShop->picture[39] = SHOP_PICTURE(6, 2);
    gShop->picture[40] = SHOP_PICTURE(28, 0);
    gShop->picture[41] = SHOP_PICTURE(29, 0);
    gShop->picture[42] = SHOP_PICTURE(30, 0);
    gShop->picture[43] = SHOP_PICTURE(19, 0);
    gShop->picture[44] = SHOP_PICTURE(7, 0);
    gShop->picture[45] = SHOP_PICTURE(18, 0);
    ScreenLine_Init(ARCHIVE_PART(gShop->archive, 46), SHOP_PICTURE(22, 0));
    gShop->unk1278 = ARCHIVE_PART(gShop->archive, 43);
    gShop->unk127C = ARCHIVE_PART(gShop->archive, 42);
    gShop->unk1280 = ARCHIVE_PART(gShop->archive, 41);
    Movie_Open(&gShop->anim[1], (u8 *)ARCHIVE_PART(gShop->archive, 1), &gShop->picture[0]);
    Movie_SetRate(&gShop->anim[1], 60);
    Movie_Open(&gShop->anim[0], (u8 *)ARCHIVE_PART(gShop->archive, 6), &gShop->picture[37]);
    Movie_SetRate(&gShop->anim[0], 60);
    Movie_Open(&gShop->anim[2], (u8 *)ARCHIVE_PART(gShop->archive, 47), &gShop->picture[43]);
    Movie_Open(&gShop->anim[3], (u8 *)ARCHIVE_PART(gShop->archive, 32), &gShop->picture[40]);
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
        Movie_Close(&gShop->anim[i]);
    }
    func_00250D90();
    Mem_Free(gShop->archive);
    Mem_Free(gShop->file);
    Mem_Free(gShop);
}

/* The window's sounds, and its moving pictures. */
void Shop_StepAnims(void) {
    s32 i;

    if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND_N(0)) {
        if (gGameWork->unk1C == 5) {
            func_00297FE0(2, 2, 0x40, 0x40, 1);
        } else {
            func_00297FE0(4, 2, 0x40, 0x40, 1);
        }
    }
    if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND_N(1)) {
        if (gGameWork->unk1C == 5) {
            func_00297FE0(2, 3, 0x40, 0x40, 1);
        } else {
            func_00297FE0(4, 3, 0x40, 0x40, 1);
        }
    }
    for (i = 0; i < SHOP_ANIMS; i++) {
        Movie_Step(&gShop->anim[i]);
    }
    func_002510E0();
}
