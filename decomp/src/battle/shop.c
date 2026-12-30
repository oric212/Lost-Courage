#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "screen/item_text.h"
#include "screen/screen_line.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/pad.h"

/*
 * The shop, where items are bought and sold. An item is offered from a rank on, and the higher ranks pay less. The
 * card that gives the first rank is a present at the first visit.
 */

#define SHOP_GROUPS 4
#define SHOP_LIST_MAX 256
#define SHOP_ITEMS 579
#define SHOP_LINES 4 /* on the screen */
#define SHOP_RANKS 4
#define SHOP_TEXTURES 33
#define SHOP_ANIMS 4
#define SHOP_RANK_CARD 363 /* the first of the four items that raise the rank */

/* ShopItem.flags */
#define ITEM_HIDDEN 0x41
#define ITEM_BUY 2
#define ITEM_SELL 4

typedef struct {
    s32 flags;
    s32 id;
    s32 group;
    s32 rank;
    s32 max; /* 0x10: how many the player can have */
    s32 unk14;
    s32 price;
    s32 sellPrice;
    u8 unk20[0x10];
} ShopItem; /* 0x30 */

typedef struct {
    s32 rank;
    s32 percent;
} ShopRank;

/* ShopWork.flags */
#define SHOP_LEAVE 2
#define SHOP_HAD_CARD 4 /* guess: tested, never set here */
#define SHOP_LIST 8     /* the list is open, else the menu */
#define SHOP_SELL 0x10
#define SHOP_COUNT 0x20 /* the player chooses how many */
#define SHOP_ASK 0x40   /* yes or no */
#define SHOP_DONE 0x80  /* something was bought or sold */
#define SHOP_WIDE_TEXT 0x100 /* the text window of the list */
#define SHOP_BUTTONS 0x200 /* guess: the other line of button pictures */
#define SHOP_LIST_SELL 0x400 /* the list shows what the player can sell */

/* ShopWork.scene: a wait with something to do at its end. */
enum {
    SCENE_NONE,
    SCENE_OPEN,
    SCENE_GREET,
    SCENE_MENU = 5,
    SCENE_BACK = 10,
    SCENE_CARD = 20,
    SCENE_CARD_2,
    SCENE_CARD_3,
    SCENE_CARD_4,
    SCENE_BYE = 30,
    SCENE_BYE_2,
    SCENE_TEXT = 40,
    SCENE_TEXT_2,
    SCENE_LIST = 50,
    SCENE_ASKED = 60,
    SCENE_LEAVE = 70
};

typedef struct {
    Movie anim[SHOP_ANIMS];
    void *file; /* 0xA0 */
    u32 *archive;
    u32 *guideTexts; /* 0xA8 */
    u32 *voiceTexts;
    ScreenTex *tex[SHOP_TEXTURES]; /* 0xB0 */
    MoviePic *picture[46]; /* 0x134 */
    s32 menu; /* 0x1EC: 0: buy, 1: sell */
    s32 cursor[SHOP_GROUPS]; /* 0x1F0 */
    s32 top[SHOP_GROUPS]; /* 0x200: first line on the screen */
    s32 list[SHOP_GROUPS][SHOP_LIST_MAX]; /* 0x210 */
    s32 listNum[SHOP_GROUPS]; /* 0x1210 */
    s32 group; /* 0x1220 */
    s32 count; /* 0x1224: how many of the item */
    s32 answer; /* 0: yes, 1: no */
    s32 flags;
    s32 eye0; /* 0x1230: frames of the faces */
    s32 mouth0;
    s32 eye1;
    s32 mouth1;
    s32 eye2; /* 0x1240 */
    s32 mouth2;
    s32 text; /* 0x1248: what the guide says, negative: nothing */
    s32 itemNum; /* 0x124C */
    ShopItem *item;
    u32 *names;
    ShopRank rankTable[SHOP_RANKS]; /* 0x1258 */
    MovieRect *fontCount;
    MovieRect *fontMoney;
    MovieRect *fontMini; /* 0x1280 */
    s32 rank;
    s32 scene; /* 0: the player has control */
} ShopWork; /* 0x128C */

#define SHOP_PICTURE(i, clut) ((MoviePic *)(gShop->tex[i]->data + (clut) * 0x40))

ShopWork *gShop = NULL;

void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenVoice_Stop(void);
void ScreenEye_Update(Movie *anim, MovieRef *part, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *anim, MovieRef *part, s32 *frame, s32 first);
void ScreenMouth_Reset(Movie *anim, MovieRef *part, s32 first);
void ScreenText_DrawLines(Movie *anim, MovieRef *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
s32 Voice_GetStat(void);
void Voice_FadeOut(void);
void Bgm_FadeOut(void);
void Picture_Draw(ScreenTex *tex, s32 a, s32 b);
void VifList_Send(void);
void VifList_Reset(void);
void SpuMem_Push(void);
void SpuMem_Pop(void);
void Pad_Update(void);
void Sound_Update(void);
void Sound_LoadBank(s32 file, u32 *data);
void Sound_FreeBank(void);
void SaveData_AddItem(s32 id, s32 max, s32 num); /* gives the player an item */
void SaveData_AddZeni(s32 zeni);                 /* and money */
void Text_Draw(void);
s32 sprintf(char *dst, const char *format, ...);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void func_00298130(s32 a, s32 b);
void func_00298158(s32 a);

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_NO 7
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

/* The guide says a text. */
#define SHOP_SAY() ScreenVoice_Play(gShop->voiceTexts, 0x36CE, 0x3AE7, 0, gShop->text)

/* The player's money; compared without a sign. */
#define ZENI (u32)gSaveData->zeni
#define ZENI_MAX 9999999

#define SAVE_ITEM(id) gSaveData->unk1F30[id]
#define SAVE_ITEM_NEW 2
#define GROUP gShop->group
#define CURSOR gShop->cursor[GROUP]
#define TOP gShop->top[GROUP]
#define LIST_NUM gShop->listNum[GROUP]
#define CHOSEN gShop->list[GROUP][CURSOR]
/* What the item costs a player of this rank. */
#define PRICE(id) (gShop->item[id].price * gShop->rankTable[gShop->rank].percent / 100)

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

void Shop_Init(s32 unused) {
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
    gShop->archive = func_002B24C8(gShop->file, NULL, 0);
    if (gGameWork->unk1C == 5) {
        func_00298158(0);
    } else {
        func_00298130(0, 17);
    }
    for (i = 0; i < SHOP_TEXTURES; i++) {
        s32 parts[SHOP_TEXTURES] = { 3,  14, 13, 15, 2,  4,  5,  7,  8,  9,  10, 28, 11, 12, 16, 17, 18,
                                     19, 21, 23, 26, 29, 31, 27, 24, 20, 22, 25, 33, 34, 35, 44, 45 };

        TexFile_Fix(&gShop->tex[i], ARCHIVE_PART(gShop->archive, parts[i]), ARCHIVE_PART(gShop->archive, parts[i]));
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
    gShop->fontCount = (MovieRect *)ARCHIVE_PART(gShop->archive, 43);
    gShop->fontMoney = (MovieRect *)ARCHIVE_PART(gShop->archive, 42);
    gShop->fontMini = (MovieRect *)ARCHIVE_PART(gShop->archive, 41);
    Movie_Open(&gShop->anim[1], (u8 *)ARCHIVE_PART(gShop->archive, 1), &gShop->picture[0]);
    Movie_SetRate(&gShop->anim[1], 60);
    Movie_Open(&gShop->anim[0], (u8 *)ARCHIVE_PART(gShop->archive, 6), &gShop->picture[37]);
    Movie_SetRate(&gShop->anim[0], 60);
    Movie_Open(&gShop->anim[2], (u8 *)ARCHIVE_PART(gShop->archive, 47), &gShop->picture[43]);
    Movie_Open(&gShop->anim[3], (u8 *)ARCHIVE_PART(gShop->archive, 32), &gShop->picture[40]);
    gShop->guideTexts = ARCHIVE_PART(gShop->archive, 36);
    gShop->voiceTexts = ARCHIVE_PART(gShop->archive, 40);
    gShop->names = ARCHIVE_PART(gShop->archive, 39);
    {
        u32 *data = ARCHIVE_PART(gShop->archive, 37);

        gShop->itemNum = *data++;
        gShop->item = (ShopItem *)data;
    }
    ItemText_Init(ARCHIVE_PART(gShop->archive, 38));
    if (gSaveData->unk1F30[SHOP_RANK_CARD + 3].unk2 > 0) {
        gShop->rank = 3;
    } else if (gSaveData->unk1F30[SHOP_RANK_CARD + 2].unk2 > 0) {
        gShop->rank = 2;
    } else if (gSaveData->unk1F30[SHOP_RANK_CARD + 1].unk2 > 0) {
        gShop->rank = 1;
    } else if (gSaveData->unk1F30[SHOP_RANK_CARD].unk2 > 0) {
        gShop->rank = 0;
    }
    gShop->scene = SCENE_OPEN;
}

void Shop_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < SHOP_ANIMS; i++) {
        Movie_Close(&gShop->anim[i]);
    }
    ItemText_Term();
    Mem_Free(gShop->archive);
    Mem_Free(gShop->file);
    Mem_Free(gShop);
}

/* The window's sounds, and its moving pictures. */
void Shop_StepAnims(void) {
    s32 i;

    if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND_N(0)) {
        if (gGameWork->unk1C == 5) {
            Sound_Play(2, 2, 0x40, 0x40, 1);
        } else {
            Sound_Play(4, 2, 0x40, 0x40, 1);
        }
    }
    if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND_N(1)) {
        if (gGameWork->unk1C == 5) {
            Sound_Play(2, 3, 0x40, 0x40, 1);
        } else {
            Sound_Play(4, 3, 0x40, 0x40, 1);
        }
    }
    for (i = 0; i < SHOP_ANIMS; i++) {
        Movie_Step(&gShop->anim[i]);
    }
    ItemText_Step();
}

void Shop_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    s32 i;
    s32 j;

    Picture_Draw(gShop->tex[0], 0, 0x80);
    Movie_FindClip(&gShop->anim[1], "mc_textwindow", &ref);
    if (!(gShop->flags & SHOP_WIDE_TEXT)) {
        ScreenText_DrawLines(&gShop->anim[1], &ref, 0, 0, gShop->guideTexts, gShop->text, 0);
    } else {
        ScreenText_DrawLines(&gShop->anim[1], &ref, -0x200, 0, gShop->guideTexts, gShop->text, 1);
    }
    Movie_FindClip(&gShop->anim[1], "mc_guide_eye_ghost", &ref);
    ScreenEye_Update(&gShop->anim[1], &ref, &gShop->eye0, 1);
    Movie_FindClip(&gShop->anim[1], "mc_guide_eye_baba", &ref);
    ScreenEye_Update(&gShop->anim[1], &ref, &gShop->eye1, 1);
    Movie_FindClip(&gShop->anim[1], "mc_guide_eye_baba2", &ref);
    ScreenEye_Update(&gShop->anim[1], &ref, &gShop->eye2, 1);
    switch (gShop->text) {
    case 0:
    case 13:
        Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_ghost", &ref);
        ScreenMouth_Update(&gShop->anim[1], &ref, &gShop->mouth0, 3);
        Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_baba", &ref);
        ScreenMouth_Reset(&gShop->anim[1], &ref, 3);
        Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_baba2", &ref);
        ScreenMouth_Reset(&gShop->anim[1], &ref, 3);
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_ghost", &ref);
        ScreenMouth_Reset(&gShop->anim[1], &ref, 3);
        if (gShop->flags & SHOP_LIST) {
            Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_baba2", &ref);
            ScreenMouth_Update(&gShop->anim[1], &ref, &gShop->mouth2, 3);
        } else {
            Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_baba", &ref);
            ScreenMouth_Update(&gShop->anim[1], &ref, &gShop->mouth1, 3);
        }
        break;
    default:
        Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_ghost", &ref);
        ScreenMouth_Reset(&gShop->anim[1], &ref, 3);
        Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_baba", &ref);
        ScreenMouth_Reset(&gShop->anim[1], &ref, 3);
        Movie_FindClip(&gShop->anim[1], "mc_guide_mouth_baba2", &ref);
        ScreenMouth_Reset(&gShop->anim[1], &ref, 3);
        break;
    }
    Movie_FindClip(&gShop->anim[2], "mc_card", &ref);
    if (SAVE_ITEM(SHOP_RANK_CARD + 3).unk2 > 0) {
        rect.left = 0xC0;
        rect.top = 0;
        rect.right = 0x100;
        rect.bottom = 0x40;
        Movie_SetClipRect(&gShop->anim[2], &ref, &rect);
        Movie_ChangeClip(&gShop->anim[2], &ref, MOVIE_CLIP_SHOW);
    } else if (SAVE_ITEM(SHOP_RANK_CARD + 2).unk2 > 0) {
        rect.left = 0x80;
        rect.top = 0;
        rect.right = 0xC0;
        rect.bottom = 0x40;
        Movie_SetClipRect(&gShop->anim[2], &ref, &rect);
        Movie_ChangeClip(&gShop->anim[2], &ref, MOVIE_CLIP_SHOW);
    } else if (SAVE_ITEM(SHOP_RANK_CARD + 1).unk2 > 0) {
        rect.left = 0x40;
        rect.top = 0;
        rect.right = 0x80;
        rect.bottom = 0x40;
        Movie_SetClipRect(&gShop->anim[2], &ref, &rect);
        Movie_ChangeClip(&gShop->anim[2], &ref, MOVIE_CLIP_SHOW);
    } else if (SAVE_ITEM(SHOP_RANK_CARD).unk2 > 0) {
        rect.left = 0;
        rect.top = 0;
        rect.right = 0x40;
        rect.bottom = 0x40;
        Movie_SetClipRect(&gShop->anim[2], &ref, &rect);
        Movie_ChangeClip(&gShop->anim[2], &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_ChangeClip(&gShop->anim[2], &ref, MOVIE_CLIP_HIDE);
    }
    {
        u8 digit[8];
        char name[7][255] = { "mc_money_number_7", "mc_money_number_6", "mc_money_number_5", "mc_money_number_4",
                              "mc_money_number_3", "mc_money_number_2", "mc_money_number_1" };
        MovieRef number[7];
        s32 zeni = gSaveData->zeni;
        s32 id = CHOSEN;

        if (gShop->flags & SHOP_COUNT) {
            if (gShop->flags & SHOP_SELL) {
                zeni += gShop->count * gShop->item[id].sellPrice;
            } else {
                zeni -= gShop->count * PRICE(id);
            }
        }
        if (zeni > ZENI_MAX) {
            zeni = ZENI_MAX;
        }
        for (i = 0; i < 7; i++) {
            Movie_FindClip(&gShop->anim[2], name[i], &number[i]);
        }
        Digits_Set(digit, zeni, 7);
        digit[7] = DIGIT_END;
        Digits_Draw(&gShop->anim[2], number, 0, 0, gShop->fontMoney, digit);
    }
    {
        MovieRect rect;
        f32 alpha;

        /* The braces give the places on the stack back as in the original. */
        {
            {
                char name[2][255] = { "mc_text_off_1", "mc_text_off_2" };

                for (i = 0; i < 2; i++) {
                    rect.left = 0;
                    rect.right = 0x100;
                    rect.top = i * 32;
                    rect.bottom = rect.top + 32;
                    Movie_FindClip(&gShop->anim[1], name[i], &ref);
                    Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
                    if (gShop->menu == i) {
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_STOP);
                    }
                }
                rect.left = 0;
                rect.right = 0x100;
                rect.top = gShop->menu * 32;
                rect.bottom = rect.top + 32;
                Movie_FindClip(&gShop->anim[1], name[gShop->menu], &ref);
                alpha = Movie_GetClipAlpha(&gShop->anim[1], &ref);
                Movie_FindClip(&gShop->anim[1], "mc_text_on", &ref);
                Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
                Movie_FindClip(&gShop->anim[1], "mc_menu_text_on", &ref);
                Movie_SetClipAlpha(&gShop->anim[1], &ref, alpha);
                if (gShop->menu == 0) {
                    Movie_SetClipPos(&gShop->anim[1], &ref, 0, 0);
                } else if (gShop->menu == 1) {
                    Movie_SetClipPos(&gShop->anim[1], &ref, 15, 45);
                }
            }
        }
        rect.left = 0;
        rect.right = 0x20;
        rect.top = 0x20;
        rect.bottom = 0x40;
        Movie_FindClip(&gShop->anim[1], "mc_yazirusi_o", &ref);
        Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
        rect.left = 0;
        rect.top = 0x10;
        rect.right = 0x20;
        rect.bottom = 0x20;
        Movie_FindClip(&gShop->anim[1], "mc_number_yazirushi_down", &ref);
        Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
        {
            {
                char icon[SHOP_GROUPS][255] = { "mc_item_category_icon_blue", "mc_item_category_icon_yellow",
                                                "mc_item_category_icon_purple", "mc_item_category_icon_green" };

                for (i = 0; i < SHOP_GROUPS; i++) {
                    rect.left = i * 64;
                    rect.top = 0;
                    rect.right = rect.left + 64;
                    rect.bottom = 0x40;
                    Movie_FindClip(&gShop->anim[1], icon[i], &ref);
                    Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
                    if (GROUP == i) {
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
                    } else {
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
                    }
                }
                rect.left = GROUP * 64;
                rect.top = 0;
                rect.right = rect.left + 64;
                rect.bottom = 0x40;
                Movie_FindClip(&gShop->anim[1], icon[GROUP], &ref);
                alpha = Movie_GetClipAlpha(&gShop->anim[1], &ref);
                Movie_FindClip(&gShop->anim[1], "mc_item_category_icon_on", &ref);
                Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
                Movie_SetClipPos(&gShop->anim[1], &ref, GROUP * 50, 0);
                Movie_SetClipAlpha(&gShop->anim[1], &ref, alpha);
                rect.left = 0;
                rect.right = 0x100;
                rect.top = GROUP * 32;
                rect.bottom = rect.top + 32;
                Movie_FindClip(&gShop->anim[1], "mc_item_category_name", &ref);
                Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
            }
            {
                char text[SHOP_LINES][255] = { "mc_dummy_text_1", "mc_dummy_text_2", "mc_dummy_text_3",
                                               "mc_dummy_text_4" };
                char plate[SHOP_LINES][32] = { "mc_plate_black1", "mc_plate_black2", "mc_plate_black3",
                                               "mc_plate_black4" };

                for (i = 0; i < SHOP_LINES; i++) {
                    s32 id = gShop->list[GROUP][TOP + i];

                    Movie_FindClip(&gShop->anim[1], text[i], &ref);
                    if (id == -1) {
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
                        Movie_FindClip(&gShop->anim[1], plate[i], &ref);
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
                    } else {
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
                        ScreenText_DrawFit(&gShop->anim[1], &ref, 2, 0, gShop->names, id + 1, 0, 0x160);
                        Movie_FindClip(&gShop->anim[1], plate[i], &ref);
                        if (!(gShop->flags & SHOP_LIST_SELL) &&
                            (ZENI < PRICE(id) || SAVE_ITEM(id).unk2 >= gShop->item[id].max)) {
                            Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
                        } else {
                            Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
                        }
                    }
                }
            }
            {
                char potara[SHOP_LINES][255] = { "mc_potara_1", "mc_potara_2", "mc_potara_3", "mc_potara_4" };

                for (i = 0; i < SHOP_LINES; i++) {
                    s32 id = gShop->list[GROUP][TOP + i];

                    rect.left = gShop->item[id].group * 64;
                    rect.top = 0;
                    rect.right = rect.left + 64;
                    rect.bottom = 0x40;
                    Movie_FindClip(&gShop->anim[1], potara[i], &ref);
                    if (id == -1) {
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
                    } else {
                        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
                        Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
                    }
                }
            }
            Movie_FindClip(&gShop->anim[1], "mc_cursor", &ref);
            Movie_SetClipPos(&gShop->anim[1], &ref, 0, (CURSOR - TOP) * 36);
            if (LIST_NUM > 0) {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
            }
            Movie_FindClip(&gShop->anim[1], "mc_yazirusi_up", &ref);
            if (TOP > 0) {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
            }
            Movie_FindClip(&gShop->anim[1], "mc_yazirusi_o", &ref);
            if (TOP + SHOP_LINES >= SHOP_LIST_MAX || gShop->list[GROUP][TOP + SHOP_LINES] == -1) {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
            }
            {
                char name[6][255] = { "mc_money_number2_6", "mc_money_number2_5", "mc_money_number2_4",
                                      "mc_money_number2_3", "mc_money_number2_2", "mc_money_number2_1" };
                u8 digit[8];
                MovieRef number[6];
                s32 price = 0;
                s32 id = CHOSEN;

                if (id != -1) {
                    if (gShop->flags & SHOP_LIST_SELL) {
                        price = gShop->item[id].sellPrice;
                    } else {
                        price = PRICE(id);
                    }
                }
                for (i = 0; i < 6; i++) {
                    Movie_FindClip(&gShop->anim[1], name[i], &number[i]);
                }
                Digits_Set(digit, price, 6);
                digit[6] = DIGIT_END;
                Digits_Draw(&gShop->anim[1], number, 0, 0, gShop->fontMoney, digit);
            }
        }
    }
    {
        char name[2][255] = { "mc_yesno_plate_yes", "mc_yesno_plate_no" };

        for (i = 0; i < 2; i++) {
            Movie_FindClip(&gShop->anim[3], name[i], &ref);
            if (i == gShop->answer) {
                Movie_ChangeClip(&gShop->anim[3], &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(&gShop->anim[3], &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        MovieRect rect;
        char name[2][255] = { "mc_yesno_off_yes", "mc_yesno_off_no" };

        for (i = 0; i < 2; i++) {
            rect.left = 0;
            rect.top = i * 64;
            rect.right = 0x80;
            rect.bottom = rect.top + 64;
            Movie_FindClip(&gShop->anim[3], name[i], &ref);
            Movie_SetClipRect(&gShop->anim[3], &ref, &rect);
            if (i == gShop->answer) {
                Movie_ChangeClip(&gShop->anim[3], &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(&gShop->anim[3], &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        MovieRect rect;

        rect.left = 0;
        rect.right = 0x80;
        rect.top = gShop->answer * 64;
        rect.bottom = rect.top + 64;
        Movie_FindClip(&gShop->anim[3], "mc_yesno_on", &ref);
        Movie_SetClipRect(&gShop->anim[3], &ref, &rect);
        Movie_FindClip(&gShop->anim[3], "mc_yesno_on_cursor", &ref);
        if (gShop->flags & SHOP_ASK) {
            Movie_ChangeClip(&gShop->anim[3], &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipPos(&gShop->anim[3], &ref, 0, gShop->answer * 65);
        } else {
            Movie_ChangeClip(&gShop->anim[3], &ref, MOVIE_CLIP_HIDE);
        }
    }
    {
        u8 digit[4];
        char name[3][255] = { "mc_collect_number2", "mc_collect_number1", "mc_collect_number0" };
        MovieRef number[3];
        s32 count = gShop->count;

        memset(digit, 0, 4);

        for (i = 0; i < 3; i++) {
            Movie_FindClip(&gShop->anim[1], name[i], &number[i]);
            Movie_SetClipRect(&gShop->anim[1], &number[i], gShop->fontCount);
        }
        Digits_Set(digit, count, 3);
        digit[3] = DIGIT_END;
        Digits_Draw(&gShop->anim[1], number, 0, 0, gShop->fontCount, digit);
        for (i = 0; i < 3; i++) {
            Movie_ChangeClip(&gShop->anim[1], &number[i], MOVIE_CLIP_SHOW);
        }
    }
    if (gShop->flags & SHOP_COUNT) {
        s32 id = CHOSEN;
        s32 max;

        if (gShop->flags & SHOP_SELL) {
            max = SAVE_ITEM(id).unk2;
        } else {
            max = gShop->item[id].max - SAVE_ITEM(id).unk2;
        }
        Movie_FindClip(&gShop->anim[1], "mc_number_yazirushi_down", &ref);
        if (gShop->count < 2) {
            Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
        }
        Movie_FindClip(&gShop->anim[1], "mc_number_yazirushi_up", &ref);
        if (gShop->count >= max || (!(gShop->flags & SHOP_SELL) && (gShop->count + 1) * PRICE(id) > ZENI)) {
            Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
        }
    } else {
        Movie_FindClip(&gShop->anim[1], "mc_number_yazirushi_up", &ref);
        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
        Movie_FindClip(&gShop->anim[1], "mc_number_yazirushi_down", &ref);
        Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
    }
    if (gShop->flags & SHOP_LIST_SELL) {
        for (i = 0; i < SHOP_LINES; i++) {
            u8 digit[4];
            MovieRef number[3];
            char name[3][255];
            s32 id = gShop->list[GROUP][TOP + i];
            s32 num = SAVE_ITEM(id).unk2;

            for (j = 0; j < 3; j++) {
                sprintf(name[j], "mc_mini_numer_%d_%d", i + 1, 3 - j);
                Movie_FindClip(&gShop->anim[1], name[j], &number[j]);
                Movie_SetClipRect(&gShop->anim[1], &number[j], gShop->fontMini);
            }
            Digits_Set(digit, num, 3);
            digit[3] = DIGIT_END;
            Digits_Draw(&gShop->anim[1], number, 0, 0, gShop->fontMini, digit);
            if (id == -1) {
                for (j = 0; j < 3; j++) {
                    Movie_ChangeClip(&gShop->anim[1], &number[j], MOVIE_CLIP_HIDE);
                }
            } else {
                for (j = 0; j < 3; j++) {
                    Movie_ChangeClip(&gShop->anim[1], &number[j], MOVIE_CLIP_SHOW);
                }
            }
        }
        for (i = 0; i < SHOP_LINES; i++) {
            char name[255];
            s32 id = gShop->list[GROUP][TOP + i];

            sprintf(name, "mc_mini_numer_%d_x", i + 1);
            Movie_FindClip(&gShop->anim[1], name, &ref);
            Movie_SetClipRect(&gShop->anim[1], &ref, &gShop->fontMini[11]);
            if (id == -1) {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(&gShop->anim[1], &ref, MOVIE_CLIP_SHOW);
            }
        }
    } else {
        for (i = 0; i < SHOP_LINES; i++) {
            MovieRef number[3];
            char name[3][255];

            for (j = 0; j < 3; j++) {
                sprintf(name[j], "mc_mini_numer_%d_%d", i + 1, 3 - j);
                Movie_FindClip(&gShop->anim[1], name[j], &number[j]);
                Movie_ChangeClip(&gShop->anim[1], &number[j], MOVIE_CLIP_HIDE);
            }
            sprintf(name[0], "mc_mini_numer_%d_x", i + 1);
            Movie_FindClip(&gShop->anim[1], name[0], &number[0]);
            Movie_ChangeClip(&gShop->anim[1], &number[0], MOVIE_CLIP_HIDE);
        }
    }
    {
        s32 num;
        f32 scale;
        u32 y;

        for (i = 0; i < SHOP_LIST_MAX; i++) {
            if (gShop->list[GROUP][i] == -1) {
                break;
            }
        }
        num = i < SHOP_LINES ? SHOP_LINES : i;
        scale = 4.0f / num * 3.66f;
        y = TOP * 117.12f / num;
        Movie_FindClip(&gShop->anim[1], "mc_plate_ber", &ref);
        Movie_SetClipScale(&gShop->anim[1], &ref, 1.0f, scale);
        Movie_SetClipPos(&gShop->anim[1], &ref, 0, y);
        if (num == SHOP_LINES) {
            Movie_SetClipBright(&gShop->anim[1], &ref, 0.5f);
        } else {
            Movie_SetClipBright(&gShop->anim[1], &ref, 1.0f);
        }
    }
    {
        MovieRect rect;

        rect.left = 0;
        rect.top = gShop->flags & SHOP_BUTTONS ? 0x20 : 0;
        rect.right = 0x200;
        rect.bottom = rect.top + 0x20;
        Movie_FindClip(&gShop->anim[1], "mc_button_icon", &ref);
        Movie_SetClipRect(&gShop->anim[1], &ref, &rect);
    }
    if (gShop->flags & SHOP_COUNT) {
        gShop->picture[34] = NULL;
    } else {
        gShop->picture[34] = SHOP_PICTURE(5, 0);
    }
    for (i = 0; i < SHOP_ANIMS; i++) {
        if (i == 3) {
            continue;
        }
        if (i == 2) {
            ScreenLine_Step();
        }
        Movie_Draw(&gShop->anim[i]);
    }
}

/* The buttons: menu, list, number of items, yes or no. */
void Shop_Control(s32 *isOpen) {
    if (!Movie_TakesPad(&gShop->anim[1])) {
        return;
    }
    if (!(gShop->flags & SHOP_LIST)) {
        if (gPad[0].repeat & PAD_UP) {
            if (--gShop->menu < 0) {
                gShop->menu = 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            if (++gShop->menu >= 2) {
                gShop->menu = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            s32 i;

            if (gShop->menu == 1) {
                gShop->flags |= SHOP_SELL;
                Shop_ListSell();
            } else {
                Shop_ListBuy();
            }
            gShop->flags |= SHOP_LIST;
            for (i = 0; i < SHOP_GROUPS; i++) {
                gShop->cursor[i] = 0;
                gShop->top[i] = 0;
            }
            GROUP = 0;
            Movie_GotoLabel(&gShop->anim[1], "fr_buy_in");
            PLAY_SE(SE_OK);
            gShop->scene = SCENE_LIST;
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gShop->flags &= ~SHOP_LIST;
            Movie_GotoLabel(&gShop->anim[1], "fr_shop_out");
            Movie_GotoLabel(&gShop->anim[2], "fr_shop_out");
            PLAY_SE(SE_BACK);
            gShop->scene = SCENE_BYE;
        }
    } else if (!(gShop->flags & SHOP_COUNT)) {
        if (gPad[0].repeat & PAD_UP) {
            if (--CURSOR < 0) {
                CURSOR = 0;
                TOP = CURSOR;
                if (TOP < 0) {
                    TOP = 0;
                }
            } else {
                if (CURSOR < TOP) {
                    TOP = CURSOR;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & PAD_DOWN) {
            CURSOR++;
            if (CURSOR >= LIST_NUM) {
                CURSOR--;
            } else {
                if (CURSOR - SHOP_LINES >= TOP) {
                    TOP = CURSOR - (SHOP_LINES - 1);
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & (PAD_L1 | PAD_R1)) {
            s32 line = CURSOR - TOP;

            if (gPad[0].repeat & PAD_R1) {
                if (TOP < LIST_NUM - SHOP_LINES) {
                    TOP += SHOP_LINES;
                    if (TOP > LIST_NUM - SHOP_LINES) {
                        TOP = LIST_NUM - SHOP_LINES;
                    }
                    PLAY_SE(SE_MOVE);
                    CURSOR = TOP + line;
                } else if (TOP == LIST_NUM - SHOP_LINES) {
                    if (CURSOR != LIST_NUM - 1) {
                        PLAY_SE(SE_MOVE);
                    }
                    CURSOR = TOP + SHOP_LINES - 1;
                }
            } else if (gPad[0].repeat & PAD_L1) {
                if (TOP > 0) {
                    TOP -= SHOP_LINES;
                    if (TOP < 0) {
                        TOP = 0;
                    }
                    PLAY_SE(SE_MOVE);
                    CURSOR = TOP + line;
                } else if (TOP == 0) {
                    if (CURSOR != TOP) {
                        PLAY_SE(SE_MOVE);
                    }
                    CURSOR = TOP;
                }
            }
        } else if (gPad[0].repeat & PAD_L2) {
            if (CURSOR > 0) {
                CURSOR = 0;
                TOP = 0;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & PAD_R2) {
            if (CURSOR < LIST_NUM - 1) {
                CURSOR = LIST_NUM - 1;
                TOP = LIST_NUM - SHOP_LINES;
                if (TOP < 0) {
                    TOP = 0;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & PAD_LEFT) {
            if (--GROUP < 0) {
                GROUP = SHOP_GROUPS - 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_RIGHT) {
            if (++GROUP >= SHOP_GROUPS) {
                GROUP = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_SQUARE) {
            if (CHOSEN != -1) {
                if (SAVE_ITEM(CHOSEN).unk0 & SAVE_ITEM_NEW) {
                    SAVE_ITEM(CHOSEN).unk0 &= ~SAVE_ITEM_NEW;
                }
                ItemText_Open(60);
                gShop->scene = SCENE_TEXT;
                PLAY_SE(SE_OK);
            } else {
                PLAY_SE(SE_NO);
            }
        } else if (gPad[0].pressed & PAD_CROSS) {
            s32 id = CHOSEN;
            s32 num = SAVE_ITEM(id).unk2;
            s32 max = gShop->item[id].max;

            /* An empty list has id -1: buying then ends in the second branch, which reads in front of the items. */
#ifdef BT2_PC
            if (id < 0) {
                PLAY_SE(SE_NO);
                return;
            }
#endif
            if (!(gShop->flags & SHOP_SELL) && id >= 0) {
                if (ZENI >= PRICE(id) && num < max) {
                    gShop->flags |= SHOP_COUNT;
                    PLAY_SE(SE_OK);
                    gShop->count = 1;
                } else {
                    if (ZENI < PRICE(id)) {
                        gShop->text = 9;
                        SHOP_SAY();
                    }
                    PLAY_SE(SE_NO);
                }
            } else {
                if (SAVE_ITEM(id).unk2 > 0) {
                    gShop->flags |= SHOP_COUNT;
                    PLAY_SE(SE_OK);
                    gShop->count = 1;
                } else {
                    PLAY_SE(SE_NO);
                }
            }
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gShop->flags &= ~(SHOP_LIST | SHOP_SELL);
            Movie_GotoLabel(&gShop->anim[1], "fr_buy_out");
            PLAY_SE(SE_BACK);
            gShop->scene = SCENE_BACK;
        }
    } else {
        s32 id = CHOSEN;
        s32 max;

        if (gShop->flags & SHOP_SELL) {
            max = SAVE_ITEM(id).unk2;
        } else {
            u32 num;

            max = gShop->item[id].max - SAVE_ITEM(id).unk2;
            num = ZENI / PRICE(id);
            if (max >= num) {
                max = num;
            }
        }
        if (!(gShop->flags & SHOP_ASK)) {
            if (gPad[0].repeat & PAD_UP) {
                if (++gShop->count > max) {
                    gShop->count = max;
                } else {
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].repeat & PAD_DOWN) {
                if (--gShop->count <= 0) {
                    gShop->count = 1;
                } else {
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].repeat & PAD_RIGHT) {
                if (gShop->count != max) {
                    PLAY_SE(SE_MOVE);
                }
                gShop->count += 10;
                if (gShop->count > max) {
                    gShop->count = max;
                }
            } else if (gPad[0].repeat & PAD_LEFT) {
                if (gShop->count != 1) {
                    PLAY_SE(SE_MOVE);
                }
                gShop->count -= 10;
                if (gShop->count <= 0) {
                    gShop->count = 1;
                }
            } else if (gPad[0].pressed & PAD_CROSS) {
                if (gShop->count > 0) {
                    Movie_SetRate(&gShop->anim[3], 60);
                    Movie_Reset(&gShop->anim[3]);
                    gShop->flags |= SHOP_ASK;
                    gShop->answer = 1;
                    PLAY_SE(SE_OK);
                    if (gShop->flags & SHOP_SELL) {
                        gShop->text = 11;
                        SHOP_SAY();
                    } else {
                        gShop->text = 7;
                        SHOP_SAY();
                    }
                } else {
                    gShop->flags &= ~SHOP_COUNT;
                    PLAY_SE(SE_BACK);
                    gShop->count = 0;
                }
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gShop->flags &= ~SHOP_COUNT;
                PLAY_SE(SE_BACK);
                gShop->count = 0;
            }
        } else {
            if (gPad[0].repeat & PAD_UP) {
                if (++gShop->answer >= 2) {
                    gShop->answer = 0;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].repeat & PAD_DOWN) {
                if (--gShop->answer < 0) {
                    gShop->answer = 1;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                Movie_GotoLabel(&gShop->anim[3], "fr_out");
                gShop->flags &= ~SHOP_ASK;
                PLAY_SE(SE_BACK);
                gShop->scene = SCENE_ASKED;
            } else if (gPad[0].pressed & PAD_CROSS) {
                Movie_GotoLabel(&gShop->anim[3], "fr_out");
                gShop->flags &= ~(SHOP_COUNT | SHOP_ASK);
                if (gShop->answer == 0) {
                    if (gShop->flags & SHOP_SELL) {
                        SAVE_ITEM(id).unk2 -= gShop->count;
                        SaveData_AddZeni(gShop->count * gShop->item[id].sellPrice);
                        if (SAVE_ITEM(id).unk0 & SAVE_ITEM_NEW) {
                            SAVE_ITEM(id).unk0 &= ~SAVE_ITEM_NEW;
                        }
                        if (SAVE_ITEM(id).unk2 <= 0) {
                            CURSOR = 0;
                            TOP = 0;
                            SAVE_ITEM(id).unk2 = 0;
                        }
                        Shop_ListSell();
                    } else {
                        SaveData_AddItem(id, gShop->item[id].max, gShop->count);
                        gSaveData->zeni -= gShop->count * PRICE(id);
                    }
                    gShop->flags |= SHOP_DONE;
                    gShop->scene = SCENE_ASKED;
                    if (gGameWork->unk1C == 5) {
                        Sound_Play(2, 1, 0x40, 0x40, 1);
                    } else {
                        Sound_Play(4, 1, 0x40, 0x40, 1);
                    }
                } else {
                    PLAY_SE(SE_BACK);
                    gShop->scene = SCENE_ASKED;
                }
                gShop->count = 0;
            }
        }
    }
}

/* What happens while the player has no control. */
void Shop_StepScene(s32 *isOpen) {
    if (gShop->scene == SCENE_NONE) {
        return;
    }
    switch (gShop->scene) {
    case SCENE_OPEN:
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND) {
            gShop->text = 0;
            SHOP_SAY();
            gShop->scene++;
        }
        break;
    case SCENE_GREET:
        if ((Movie_TakesPad(&gShop->anim[1]) && (gPad[0].pressed & PAD_CROSS)) || Voice_GetStat() == 5) {
            Movie_GotoLabel(&gShop->anim[1], "fr_shop_in");
            ScreenVoice_Stop();
            gShop->text = -1;
            if (gPad[0].pressed & PAD_CROSS) {
                PLAY_SE(SE_OK);
            }
            if (!(gShop->flags & SHOP_HAD_CARD) && SAVE_ITEM(SHOP_RANK_CARD).unk2 == 0) {
                gShop->scene = SCENE_CARD;
            } else {
                gShop->scene = SCENE_MENU;
            }
            Movie_SetRate(&gShop->anim[2], 60);
        }
        break;
    case SCENE_MENU:
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_END) {
            gShop->flags |= SHOP_BUTTONS;
        }
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND) {
            gShop->text = 4;
            SHOP_SAY();
            gShop->scene = SCENE_NONE;
        }
        break;
    case SCENE_CARD:
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_END) {
            gShop->flags &= ~SHOP_BUTTONS;
        }
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND) {
            gShop->text = 1;
            SHOP_SAY();
            gShop->scene++;
        }
        break;
    case SCENE_CARD_2:
        if ((gPad[0].pressed & PAD_CROSS) && Movie_TakesPad(&gShop->anim[1])) {
            gShop->text = 2;
            SHOP_SAY();
            gShop->scene++;
            PLAY_SE(SE_OK);
        }
        break;
    case SCENE_CARD_3:
        if ((gPad[0].pressed & PAD_CROSS) && Movie_TakesPad(&gShop->anim[1])) {
            gShop->text = 3;
            SHOP_SAY();
            SaveData_AddItem(SHOP_RANK_CARD, gShop->item[SHOP_RANK_CARD].max, 1);
            PLAY_SE(SE_OK);
            gShop->scene++;
        }
        break;
    case SCENE_CARD_4:
        if (((gPad[0].pressed & PAD_CROSS) && Movie_TakesPad(&gShop->anim[1])) || Voice_GetStat() == 5) {
            if (gPad[0].pressed & PAD_CROSS) {
                PLAY_SE(SE_OK);
            }
            gShop->flags |= SHOP_BUTTONS;
            gShop->scene = SCENE_NONE;
        }
        break;
    case SCENE_BACK:
        gShop->text = -1;
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_END) {
            gShop->text = 5;
            SHOP_SAY();
            gShop->scene = SCENE_NONE;
            gShop->flags ^= SHOP_WIDE_TEXT;
            gShop->flags &= ~SHOP_DONE;
        }
        break;
    case SCENE_LIST:
        gShop->text = -1;
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_END) {
            if (gShop->flags & SHOP_SELL) {
                gShop->text = 10;
            } else {
                gShop->text = 6;
            }
            SHOP_SAY();
            gShop->scene = SCENE_NONE;
            gShop->flags ^= SHOP_WIDE_TEXT;
            if (gShop->flags & SHOP_SELL) {
                gShop->flags |= SHOP_LIST_SELL;
            } else {
                gShop->flags &= ~SHOP_LIST_SELL;
            }
        }
        break;
    case SCENE_ASKED:
        if (gShop->flags & SHOP_DONE) {
            if (gShop->flags & SHOP_SELL) {
                gShop->text = 12;
            } else {
                gShop->text = 8;
            }
        } else {
            if (gShop->flags & SHOP_SELL) {
                gShop->text = 10;
            } else {
                gShop->text = 6;
            }
        }
        SHOP_SAY();
        gShop->scene = SCENE_NONE;
        break;
    case SCENE_TEXT:
        if (gPad[0].pressed & (PAD_SQUARE | PAD_TRIANGLE)) {
            ItemText_Close();
            PLAY_SE(SE_BACK);
            gShop->scene++;
        }
        break;
    case SCENE_TEXT_2:
        gShop->scene = SCENE_NONE;
        break;
    case SCENE_BYE:
        gShop->text = -1;
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_END) {
            gShop->flags &= ~SHOP_BUTTONS;
        }
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_SOUND) {
            gShop->text = 13;
            SHOP_SAY();
            gShop->scene++;
        }
        break;
    case SCENE_BYE_2:
        if (((gPad[0].pressed & (PAD_CROSS | PAD_TRIANGLE)) && Movie_TakesPad(&gShop->anim[1])) ||
            Voice_GetStat() == 5) {
            if (gPad[0].pressed & (PAD_CROSS | PAD_TRIANGLE)) {
                ScreenVoice_Stop();
                PLAY_SE(SE_OK);
            }
            gShop->flags |= SHOP_LEAVE;
            Movie_GotoLabel(&gShop->anim[1], "fr_out");
            gShop->scene = SCENE_LEAVE;
        }
        break;
    case SCENE_LEAVE:
        if (Movie_GetFlags(&gShop->anim[1]) & MOVIE_END) {
            *isOpen = 0;
            ScreenFade_Out(0, 0, 0);
            gShop->scene = SCENE_NONE;
        }
        break;
    }
}

s32 Shop_Run(void) {
    s32 isOpen = 1;

    SpuMem_Push();
    Sound_LoadBank(0x33E8, 0);
    Shop_Init(0);
    VifList_Reset();
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        Shop_StepAnims();
        if (gShop->scene != SCENE_NONE) {
            Shop_StepScene(&isOpen);
        }
        Shop_Draw();
        Text_Draw();
        Movie_Draw(&gShop->anim[3]);
        ItemText_Draw(CHOSEN);
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            if (gShop->flags & SHOP_LEAVE) {
                Voice_FadeOut();
                if (!isOpen) {
                    Bgm_FadeOut();
                }
                continue;
            }
        }
        if (ScreenFade_IsOutOver()) {
            if (gShop->flags & SHOP_LEAVE) {
                break;
            }
        }
        if (gShop->scene == SCENE_NONE) {
            Shop_Control(&isOpen);
        }
    }
    Shop_Term();
    VifList_Reset();
    Sound_FreeBank();
    SpuMem_Pop();
    if (gGameWork->unk1C != 5) {
        func_00298158(1);
    }
    return isOpen;
}
