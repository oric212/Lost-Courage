#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "menu/edit_menu.h"
#include "menu/item_fusion.h"
#include "screen/chara_edit.h"
#include "screen/item_list.h"
#include "screen/item_text.h"
#include "screen/screen_list.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/spu_mem.h"
#include "sys/vif_list.h"

/*
 * The fusion of items: two items that fit together become a third one, which costs a Potara. The list shows only the
 * items that can be fused with some other. Behind it stands the mode that this screen belongs to.
 */

#define KINDS 4
#define ITEMS 579
#define LINES 4
#define PARTS 2 /* items for one fusion */
#define FUSION_MOVIES 2
#define FUSION_TEXTURES 26

#define ITEM_NONE -1
#define ITEM_POTARA 265
#define ITEM_UNSEEN 0x41 /* Item.flags: not in any list */

typedef struct {
    s32 id; /* or ITEM_NONE */
    s32 flags;
    s32 num;
} FusionItem; /* 0xC */

typedef struct {
    s32 part[PARTS];
    s32 result;
} FusionRecipe; /* 0xC */

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    s32 infoNum; /* 0x10 */
    Item *info;
    u32 *names;
    Movie movie[FUSION_MOVIES];      /* 0x1C: screen, question */
    ScreenTex *tex[FUSION_TEXTURES]; /* 0x6C */
    MoviePic *picture[29];           /* 0xD4 */
    MoviePic *pictureAsk[3];         /* 0x148 */
    s32 flags;                       /* 0x154 */
    s32 kind;                        /* 0x158 */
    s32 cursor[KINDS];               /* 0x15C */
    s32 top[KINDS];                  /* 0x16C: the first line on the screen */
    FusionItem item[KINDS][ITEMS];   /* 0x17C */
    s32 num[KINDS];                  /* 0x6E0C */
    FusionRecipe *recipe;            /* 0x6E1C */
    s32 recipeNum;
    s32 part[PARTS]; /* 0x6E24: the chosen items */
    s32 result;
    s32 answer; /* 0x6E30: 0 yes, 1 no */
    s32 mouth;
    s32 text; /* what the guide says */
    s32 isGreeted;
    s32 time; /* 0x6E40 */
    MovieRect *fontSmall;
    MovieRect *font;
} ItemFusion; /* 0x6E4C */

/* ItemFusion.flags */
#define FUSION_LEAVE 2
#define FUSION_ASK 4      /* whether to fuse */
#define FUSION_RUNS 8
#define FUSION_SHOWN 0x10 /* the new item was seen */
#define FUSION_INFO 0x20  /* the window about an item is open */
#define FUSION_SAYS 0x40  /* a message of the guide */
#define FUSION_NO_BUTTONS 0x80 /* another picture of the buttons */

/* Texts of the guide. */
#define TEXT_NONE -1
#define TEXT_GREETING 0x10
#define TEXT_ASK 0x11
#define TEXT_START 0x12
#define TEXT_EFFECT 0x13
#define TEXT_RESULT 0x15
#define TEXT_CANCELED 0x16
#define TEXT_NO_FIT 0x17
#define TEXT_NO_FIT_2 0x18
#define TEXT_NO_POTARA 0x19

/* In SaveSkill.unk0 */
#define SAVE_ITEM_KNOWN 1
#define SAVE_ITEM_NEW 2

/* The text for an item that is not known. */
#define NAME_UNKNOWN (ITEMS + 1)

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_NO 7
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

ItemFusion *gItemFusion = NULL;

extern s32 gFileLoadStep;

void Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
void Text_Draw(void);
s32 sprintf(char *dst, const char *format, ...); /* sprintf */
void SaveData_AddItem(s32 id, s32 max, s32 num);

#define KIND gItemFusion->kind
#define CURSOR gItemFusion->cursor[KIND]
#define TOP gItemFusion->top[KIND]
#define NUM gItemFusion->num[KIND]
#define CHOSEN gItemFusion->item[KIND][CURSOR]
#define LINE_ITEM(line) gItemFusion->item[KIND][TOP + (line)]
#define SAVE_ITEM(id) gSaveData->unk1F30[id]

/* The chosen item is not new any more. */
#define SEE_CHOSEN()                                 \
    if (SAVE_ITEM(CHOSEN.id).unk0 & SAVE_ITEM_NEW) { \
        SAVE_ITEM(CHOSEN.id).unk0 &= ~SAVE_ITEM_NEW; \
    }

#define SAY() ScreenVoice_Play(gItemFusion->voiceTexts, 0x36B2, 0x3ACB, 0, gItemFusion->text)

static inline u16 SaveItem_HasFlag(s32 id, s32 flag) {
    return SAVE_ITEM(id).unk0 & flag;
}

#define IS_KNOWN(id) SaveItem_HasFlag(id, SAVE_ITEM_KNOWN)

/* Lists the items that some fusion needs, without those that are chosen already. */
#ifdef NON_MATCHING
/* The original also saves $s6, which it never uses, and so has a bigger frame; everything else is the same. A test in
   the second loop with equal arms, whose variable is not set anywhere, saves it too (`if (x) { num++; } else { num++; }`),
   but $s3 to $s6 and $t6 to $t8 change places then: the test belongs to some other statement, or is used less. */
void ItemFusion_BuildList(void) {
    s32 i;
    s32 j;

    memset(gItemFusion->item, 0, sizeof(gItemFusion->item));
    for (i = 0; i < KINDS; i++) {
        for (j = 0; j < ITEMS; j++) {
            gItemFusion->item[i][j].id = ITEM_NONE;
        }
    }
    memset(gItemFusion->num, 0, sizeof(gItemFusion->num));
    for (i = 0; i < ITEMS; i++) {
        s32 kind = gItemFusion->info[i].icon;

        if (gItemFusion->info[i].flags & ITEM_UNSEEN) {
            continue;
        }
        for (j = 0; j < gItemFusion->recipeNum; j++) {
            if (gItemFusion->recipe[j].part[0] == i || gItemFusion->recipe[j].part[1] == i) {
                break;
            }
        }
        if (j == gItemFusion->recipeNum) {
            continue;
        }
        if (kind == 4) {
            continue;
        }
        if (kind < KINDS && gItemFusion->num[kind] < ITEMS) {
            gItemFusion->item[kind][gItemFusion->num[kind]].id = i;
            gItemFusion->item[kind][gItemFusion->num[kind]].flags = SAVE_ITEM(i).unk0;
            gItemFusion->item[kind][gItemFusion->num[kind]].num = SAVE_ITEM(i).unk2;
            for (j = 0; j < PARTS; j++) {
                if (i == gItemFusion->part[j]) {
                    gItemFusion->item[kind][gItemFusion->num[kind]].num--;
                    if (gItemFusion->item[kind][gItemFusion->num[kind]].num < 0) {
                        gItemFusion->item[kind][gItemFusion->num[kind]].num = 0;
                    }
                }
            }
            gItemFusion->num[kind]++;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/menu/item_fusion", ItemFusion_BuildList);
#endif

/* Reads the numbers of the items again and takes away the chosen ones. */
void ItemFusion_CountItems(void) {
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < KINDS; i++) {
        for (j = 0; j < gItemFusion->num[i]; j++) {
            gItemFusion->item[i][j].num = SAVE_ITEM(gItemFusion->item[i][j].id).unk2;
            for (k = 0; k < PARTS; k++) {
                if (gItemFusion->item[i][j].id == gItemFusion->part[k]) {
                    gItemFusion->item[i][j].num--;
                    if (gItemFusion->item[i][j].num < 0) {
                        gItemFusion->item[i][j].num = 0;
                    }
                }
            }
        }
    }
}

s32 ItemFusion_FindResult(s32 a, s32 b) {
    FusionRecipe *recipe;
    s32 num;
    s32 i;
    s32 ret;

    num = gItemFusion->recipeNum;
    if (num < 0 || (recipe = gItemFusion->recipe) == NULL) {
        return -1;
    }
    for (i = 0; i < gItemFusion->recipeNum; i++, recipe++) {
        if ((recipe->part[0] == a && recipe->part[1] == b) || (recipe->part[0] == b && recipe->part[1] == a)) {
            s32 id = gItemFusion->recipe[i].result;

            ret = -1;
            if (SAVE_ITEM(id).unk2 < gItemFusion->info[id].max) {
                return id;
            }
            goto end;
        }
    }
    return -1;
end:
    return ret;
}

#define TEX(i, clut) TEX_PICTURE(gItemFusion->tex[i], clut)

void ItemFusion_Init(s32 part) {
    s32 i;

    gItemFusion = Mem_Alloc(sizeof(ItemFusion));
    memset(gItemFusion, 0, sizeof(ItemFusion));
    gItemFusion->file = ARCHIVE_PART((u32 *)gFileLoadStep, part);
    gItemFusion->archive = func_002B24C8(gItemFusion->file, NULL, 0);
    for (i = 0; i < FUSION_TEXTURES; i++) {
        s32 parts[FUSION_TEXTURES] = { 1,  3,  4,  5,  6,  7,  8,  9,  10, 11, 34, 13, 14,
                                       12, 15, 16, 17, 18, 19, 20, 21, 22, 24, 25, 26, 36 };

        TexFile_Fix(&gItemFusion->tex[i], ARCHIVE_PART(gItemFusion->archive, parts[i]),
                    ARCHIVE_PART(gItemFusion->archive, parts[i]));
    }
    gItemFusion->picture[0] = TEX(15, 0);
    gItemFusion->picture[1] = TEX(12, 0);
    gItemFusion->picture[2] = TEX(21, 0);
    gItemFusion->picture[3] = TEX(10, 0);
    gItemFusion->picture[4] = TEX(10, 1);
    gItemFusion->picture[5] = TEX(18, 0);
    gItemFusion->picture[6] = TEX(14, 0);
    gItemFusion->picture[7] = TEX(13, 0);
    gItemFusion->picture[8] = TEX(1, 0);
    gItemFusion->picture[9] = TEX(6, 0);
    gItemFusion->picture[11] = TEX(17, 0);
    gItemFusion->picture[12] = TEX(2, 0);
    gItemFusion->picture[13] = TEX(11, 0);
    gItemFusion->picture[14] = TEX(5, 0);
    gItemFusion->picture[15] = TEX(4, 0);
    gItemFusion->picture[16] = TEX(7, 0);
    gItemFusion->picture[17] = TEX(20, 1);
    gItemFusion->picture[18] = TEX(20, 0);
    gItemFusion->picture[19] = TEX(8, 0);
    gItemFusion->picture[20] = TEX(8, 0);
    gItemFusion->picture[21] = TEX(4, 1);
    gItemFusion->picture[22] = TEX(3, 0);
    gItemFusion->picture[23] = TEX(16, 0);
    gItemFusion->picture[24] = TEX(9, 0);
    gItemFusion->picture[25] = TEX(19, 0);
    gItemFusion->picture[26] = TEX(8, 3);
    gItemFusion->picture[27] = TEX(25, 0);
    gItemFusion->pictureAsk[0] = TEX(22, 0);
    gItemFusion->pictureAsk[1] = TEX(23, 0);
    gItemFusion->pictureAsk[2] = TEX(24, 0);
    Movie_Open(&gItemFusion->movie[0], (u8 *)ARCHIVE_PART(gItemFusion->archive, 35), gItemFusion->picture);
    Movie_SetRate(&gItemFusion->movie[0], 60);
    Movie_Open(&gItemFusion->movie[1], (u8 *)ARCHIVE_PART(gItemFusion->archive, 23), gItemFusion->pictureAsk);
    gItemFusion->texts = ARCHIVE_PART(gItemFusion->archive, 27);
    gItemFusion->names = ARCHIVE_PART(gItemFusion->archive, 32);
    gItemFusion->voiceTexts = ARCHIVE_PART(gItemFusion->archive, 2);
    {
        u32 *table = ARCHIVE_PART(gItemFusion->archive, 33);
        u32 *table2;

        gItemFusion->infoNum = *table++;
        gItemFusion->info = (Item *)table;
        table2 = ARCHIVE_PART(gItemFusion->archive, 31);
        gItemFusion->recipeNum = *table2++;
        gItemFusion->recipe = (FusionRecipe *)table2;
    }
    gItemFusion->fontSmall = (MovieRect *)ARCHIVE_PART(gItemFusion->archive, 29);
    gItemFusion->font = (MovieRect *)ARCHIVE_PART(gItemFusion->archive, 28);
    ItemText_Init(ARCHIVE_PART(gItemFusion->archive, 30));
    for (i = 0; i < PARTS; i++) {
        gItemFusion->part[i] = ITEM_NONE;
    }
    ItemFusion_BuildList();
    gItemFusion->text = TEXT_GREETING;
}

void ItemFusion_Term(void) {
    s32 i;

    for (i = 0; i < FUSION_MOVIES; i++) {
        Movie_Close(&gItemFusion->movie[i]);
    }
    ItemText_Term();
    Mem_Free(gItemFusion->archive);
    Mem_Free(gItemFusion);
}

void ItemFusion_Step(void) {
    s32 i;

    if (Movie_GetFlags(&gItemFusion->movie[0]) & MOVIE_SOUND) {
        if (gItemFusion->flags & FUSION_RUNS) {
            if (gItemFusion->text == TEXT_START) {
                gItemFusion->text = TEXT_EFFECT;
                SAY();
            } else {
                gItemFusion->text = TEXT_RESULT;
                SAY();
            }
        } else {
            gItemFusion->text = TEXT_GREETING;
            SAY();
        }
    }
    if (Movie_GetFlags(&gItemFusion->movie[0]) & MOVIE_END) {
        gItemFusion->text = TEXT_NONE;
        gItemFusion->flags &= ~FUSION_NO_BUTTONS;
    }
    if (Movie_GetFlags(&gItemFusion->movie[0]) & MOVIE_SOUND_N(0)) {
        Sound_Play(2, 1, 0x40, 0x40, 1);
    }
    for (i = 0; i < FUSION_MOVIES; i++) {
        Movie_Step(&gItemFusion->movie[i]);
    }
    ItemText_Step();
}

void ItemFusion_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    u8 digit[16];
    MovieRef number[4];
    char name[256];
    Movie *movie;
    s32 i;
    s32 j;

    Picture_Draw((PictureTex *)gItemFusion->tex[0], 0, 0x80);
    movie = &gItemFusion->movie[0];
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gItemFusion->texts, gItemFusion->text, 2);
    Movie_FindClip(movie, "mc_Guide_mouth", &ref);
    ScreenMouth_Update(movie, &ref, &gItemFusion->mouth, 1);
    for (i = 0; i < 4; i++) {
        sprintf(name, "mc_collect_number%d", 4 - i);
        Movie_FindClip(movie, name, &number[i]);
        Movie_SetClipRect(movie, &number[i], gItemFusion->font);
    }
    Digits_Set(digit, SAVE_ITEM(ITEM_POTARA).unk2, 4);
    digit[4] = DIGIT_END;
    digit[0] = DIGIT_DASH;
    Digits_Draw(movie, number, 0, 0, gItemFusion->font, digit);
    for (i = 0; i < 4; i++) {
        Movie_ChangeClip(movie, &number[i], MOVIE_CLIP_SHOW);
    }

    {
        s32 item = gItemFusion->part[0];

        Movie_FindClip(movie, "mc_dummy_text_1", &ref);
        if (item == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            if (IS_KNOWN(item)) {
                ScreenText_DrawFit(movie, &ref, 2, 0, gItemFusion->names, item + 1, 0, 0x160);
            } else {
                ScreenText_Draw(movie, &ref, 2, 0, gItemFusion->names, NAME_UNKNOWN, 0);
            }
        }
        Movie_FindClip(movie, "mc_potara_1", &ref);
        if (item == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.left = gItemFusion->info[item].icon * 64;
            rect.right = rect.left + 64;
            rect.top = 0;
            rect.bottom = 64;
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipRect(movie, &ref, &rect);
        }
        rect.left = gItemFusion->info[item].icon * 128;
        rect.right = rect.left + 128;
        rect.top = 0;
        rect.bottom = 128;
        Movie_FindClip(movie, "mc_potara_1_big", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }

    {
        s32 item = gItemFusion->part[1];

        Movie_FindClip(movie, "mc_dummy_text_2", &ref);
        if (item == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            if (IS_KNOWN(item)) {
                ScreenText_DrawFit(movie, &ref, 2, 0, gItemFusion->names, item + 1, 0, 0x160);
            } else {
                ScreenText_Draw(movie, &ref, 2, 0, gItemFusion->names, NAME_UNKNOWN, 0);
            }
        }
        Movie_FindClip(movie, "mc_potara_2", &ref);
        if (item == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.left = gItemFusion->info[item].icon * 64;
            rect.right = rect.left + 64;
            rect.top = 0;
            rect.bottom = 64;
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipRect(movie, &ref, &rect);
        }
        rect.left = gItemFusion->info[item].icon * 128;
        rect.right = rect.left + 128;
        rect.top = 0;
        rect.bottom = 128;
        Movie_FindClip(movie, "mc_potara_2_big", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }

    {
        f32 alpha = 1.0f;
        char icon[KINDS][0xFF] = { "mc_item_category_icon_blue", "mc_item_category_icon_yellow",
                                   "mc_item_category_icon_purple", "mc_item_category_icon_green" };

        for (i = 0; i < KINDS; i++) {
            Movie_FindClip(movie, icon[i], &ref);
            if (KIND == i) {
                alpha = Movie_GetClipAlpha(movie, &ref);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                rect.left = i * 64;
                rect.right = rect.left + 64;
                rect.top = 0;
                rect.bottom = 64;
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
        rect.left = KIND * 64;
        rect.right = rect.left + 64;
        rect.top = 0;
        rect.bottom = 64;
        Movie_FindClip(movie, "mc_item_category_icon_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_SetClipPos(movie, &ref, KIND * 50, 0);
        Movie_SetClipAlpha(movie, &ref, alpha);
        rect.left = 0;
        rect.top = KIND * 32;
        rect.right = 256;
        rect.bottom = rect.top + 32;
        Movie_FindClip(movie, "mc_item_category_name", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }

    for (i = 0; i < LINES; i++) {
        char icon[256];
        char text[256];
        char times[256];
        char plate[256];
        char mark[256];
        u8 count[16];
        char part[3][0xFF];
        MovieRef partRef[3];
        s32 num;
        s32 item;

        item = LINE_ITEM(i).id;
        sprintf(icon, "mc_potara_%d", i + 4);
        Movie_FindClip(movie, icon, &ref);
        if (LINE_ITEM(i).id == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.left = gItemFusion->info[item].icon * 64;
            rect.right = rect.left + 64;
            rect.top = 0;
            rect.bottom = 64;
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipRect(movie, &ref, &rect);
        }
        sprintf(text, "mc_dummy_text_%d", i + 4);
        Movie_FindClip(movie, text, &ref);
        if (LINE_ITEM(i).id == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            if (IS_KNOWN(item)) {
                ScreenText_DrawFit(movie, &ref, 2, 0, gItemFusion->names, item + 1, 0, 0x160);
            } else {
                ScreenText_Draw(movie, &ref, 2, 0, gItemFusion->names, NAME_UNKNOWN, 0);
            }
        }
        sprintf(times, "mc_mini_numer_%d_x", i + 4);
        Movie_FindClip(movie, times, &ref);
        if (LINE_ITEM(i).id == ITEM_NONE || gItemFusion->info[LINE_ITEM(i).id].max < 2 ||
            !IS_KNOWN(item)) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.left = 48;
            rect.top = 32;
            rect.right = 64;
            rect.bottom = 64;
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
        num = LINE_ITEM(i).num;
        for (j = 0; j < 3; j++) {
            sprintf(part[j], "mc_mini_numer_%d_%d", i + 4, 3 - j);
            Movie_FindClip(movie, part[j], &partRef[j]);
        }
        Digits_Set(count, num, 3);
        count[3] = DIGIT_END;
        for (j = 0; j < 3; j++) {
            Movie_SetClipRect(movie, &partRef[j], gItemFusion->fontSmall);
        }
        Digits_Draw(movie, partRef, 0, 0, gItemFusion->fontSmall, count);
        if (LINE_ITEM(i).id == ITEM_NONE || gItemFusion->info[LINE_ITEM(i).id].max < 2 ||
            !IS_KNOWN(item)) {
            for (j = 0; j < 3; j++) {
                Movie_ChangeClip(movie, &partRef[j], MOVIE_CLIP_HIDE);
            }
        } else {
            for (j = 0; j < 3; j++) {
                Movie_ChangeClip(movie, &partRef[j], MOVIE_CLIP_SHOW);
            }
        }
        sprintf(plate, "mc_item_plate%d", i + 4);
        Movie_FindClip(movie, plate, &ref);
        if (CURSOR - TOP == i) {
            Movie_SetClipClut(movie, &ref, 1);
        } else if (IS_KNOWN(item)) {
            Movie_SetClipClut(movie, &ref, 0);
        } else {
            Movie_SetClipClut(movie, &ref, 2);
        }
        sprintf(mark, "mc_new%d", i + 4);
        Movie_FindClip(movie, mark, &ref);
        if (LINE_ITEM(i).id != ITEM_NONE && (SAVE_ITEM(LINE_ITEM(i).id).unk0 & SAVE_ITEM_NEW)) {
            rect.left = 0;
            rect.top = 32;
            rect.right = 64;
            rect.bottom = 64;
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }

    Movie_FindClip(movie, "mc_cursor", &ref);
    Movie_SetClipPos(movie, &ref, 0, (CURSOR - TOP) * 36);
    rect.left = 0;
    rect.top = 32;
    rect.right = 32;
    rect.bottom = 64;
    Movie_FindClip(movie, "mc_yazirusi_down", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (TOP + LINES >= NUM) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    Movie_FindClip(movie, "mc_yazirusi_up", &ref);
    if (TOP <= 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    {
        s32 num = NUM < LINES ? LINES : NUM;
        f32 pos = TOP * 144.0f / num;
        f32 scale = 4.0f / num * 4.5f;
        s32 y = (u32)pos;

        Movie_FindClip(&gItemFusion->movie[0], "mc_plate_ber", &ref);
        Movie_SetClipScale(&gItemFusion->movie[0], &ref, 1.0f, scale);
        Movie_SetClipPos(&gItemFusion->movie[0], &ref, 0, y);
    }

    {
        s32 item = gItemFusion->result;

        Movie_FindClip(movie, "mc_item_name", &ref);
        if (item == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            ScreenText_DrawFit(movie, &ref, 2, 0, gItemFusion->names, item + 1, 1, 0x160);
        }
        Movie_FindClip(movie, "mc_potara_3", &ref);
        if (item == ITEM_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.left = gItemFusion->info[item].icon * 128;
            rect.right = rect.left + 128;
            rect.top = 0;
            rect.bottom = 128;
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    Movie_FindClip(movie, "mc_light1", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_ADD);
    rect.left = 0;
    rect.top = gItemFusion->flags & FUSION_NO_BUTTONS ? 0 : 32;
    rect.right = 512;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_button_icon", &ref);
    Movie_SetClipRect(movie, &ref, &rect);

    movie = &gItemFusion->movie[1];
    {
        char plate[2][0xFF] = { "mc_yesno_plate_yes", "mc_yesno_plate_no" };

        for (i = 0; i < 2; i++) {
            Movie_FindClip(movie, plate[i], &ref);
            if (i == gItemFusion->answer) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
        {
            char off[2][0xFF] = { "mc_yesno_off_yes", "mc_yesno_off_no" };

            for (i = 0; i < 2; i++) {
                rect.top = i * 64;
                rect.bottom = rect.top + 64;
                rect.left = 0;
                rect.right = 128;
                Movie_FindClip(movie, off[i], &ref);
                Movie_SetClipRect(movie, &ref, &rect);
                if (i == gItemFusion->answer) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                }
            }
        }
    }
    rect.left = 0;
    rect.right = 128;
    rect.top = gItemFusion->answer * 64;
    rect.bottom = rect.top + 64;
    Movie_FindClip(movie, "mc_yesno_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_yesno_on_cursor", &ref);
    if ((gItemFusion->flags & FUSION_ASK) && !(gItemFusion->flags & FUSION_RUNS)) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_SetClipPos(movie, &ref, 0, gItemFusion->answer * 48);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < FUSION_MOVIES; i++) {
        Movie_Draw(&gItemFusion->movie[i]);
    }
}

void ItemFusion_Say(void) {
    SAY();
}

void ItemFusion_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gItemFusion->movie[0])) {
        return;
    }
    if (gItemFusion->flags & FUSION_INFO) {
        if (gPad[0].pressed & (PAD_TRIANGLE | PAD_SQUARE)) {
            ItemText_Close();
            gItemFusion->flags &= ~FUSION_INFO;
            PLAY_SE(SE_BACK);
        }
    } else if (gItemFusion->flags & FUSION_SAYS) {
        gItemFusion->flags &= ~FUSION_NO_BUTTONS;
        if ((gPad[0].pressed & PAD_CROSS) || Voice_GetStat() == 5) {
            if (gItemFusion->text == TEXT_NO_FIT) {
                gItemFusion->text = TEXT_NO_FIT_2;
                SAY();
            } else {
                gItemFusion->part[1] = ITEM_NONE;
                ItemFusion_CountItems();
                gItemFusion->flags &= ~FUSION_SAYS;
                Movie_GotoLabel(&gItemFusion->movie[0], "fr_fusion_inf_out");
            }
            if (gPad[0].pressed & PAD_CROSS) {
                PLAY_SE(SE_OK);
            }
        }
    } else if (!(gItemFusion->flags & FUSION_ASK)) {
        if (gPad[0].repeat & (PAD_UP | PAD_DOWN)) {
            if (gPad[0].repeat & PAD_UP) {
                if (--CURSOR < 0) {
                    CURSOR = 0;
                } else {
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].repeat & PAD_DOWN) {
                if (++CURSOR >= NUM) {
                    CURSOR = NUM - 1;
                } else {
                    PLAY_SE(SE_MOVE);
                }
                if (CURSOR < 0) {
                    CURSOR = 0;
                }
            }
            if (CURSOR >= TOP + LINES) {
                TOP = CURSOR - (LINES - 1);
            } else if (CURSOR < TOP) {
                TOP = CURSOR;
            }
        } else if (gPad[0].repeat & (PAD_L1 | PAD_R1)) {
            s32 line = CURSOR - TOP;

            if (gPad[0].repeat & PAD_R1) {
                if (TOP < NUM - LINES) {
                    TOP += LINES;
                    if (TOP > NUM - LINES) {
                        TOP = NUM - LINES;
                    }
                    PLAY_SE(SE_MOVE);
                    CURSOR = TOP + line;
                } else if (TOP == NUM - LINES) {
                    if (CURSOR != NUM - 1) {
                        PLAY_SE(SE_MOVE);
                    }
                    CURSOR = TOP + LINES - 1;
                }
            } else if (gPad[0].repeat & PAD_L1) {
                if (TOP > 0) {
                    TOP -= LINES;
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
        } else if (gPad[0].repeat & PAD_R2) {
            if (CURSOR < NUM - 1) {
                CURSOR = NUM - 1;
                TOP = NUM - LINES;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & PAD_L2) {
            if (CURSOR > 0) {
                CURSOR = 0;
                TOP = 0;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & (PAD_LEFT | PAD_RIGHT)) {
            if (gPad[0].repeat & PAD_LEFT) {
                if (--KIND < 0) {
                    KIND = KINDS - 1;
                }
            } else if (gPad[0].repeat & PAD_RIGHT) {
                if (++KIND >= KINDS) {
                    KIND = 0;
                }
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_SQUARE) {
            if (CHOSEN.id != ITEM_NONE && IS_KNOWN(CHOSEN.id)) {
                SEE_CHOSEN();
                ItemText_Open(60);
                gItemFusion->flags |= FUSION_INFO;
                PLAY_SE(SE_OK);
            }
        } else if (gPad[0].pressed & PAD_CROSS) {
            if (CHOSEN.id != ITEM_NONE) {
                if (CHOSEN.num > 0) {
                    if (gItemFusion->part[0] == ITEM_NONE) {
                        gItemFusion->part[0] = CHOSEN.id;
                        ItemFusion_CountItems();
                        PLAY_SE(SE_OK);
                        SEE_CHOSEN();
                    } else if (ItemFusion_FindResult(gItemFusion->part[0], CHOSEN.id) >= 0) {
                        if (SAVE_ITEM(ITEM_POTARA).unk2 <= 0) {
                            gItemFusion->part[1] = CHOSEN.id;
                            gItemFusion->text = TEXT_NO_POTARA;
                            ItemFusion_Say();
                            PLAY_SE(SE_BACK);
                            Movie_GotoLabel(&gItemFusion->movie[0], "fr_fusion_inf");
                            gItemFusion->flags |= FUSION_SAYS;
                            SEE_CHOSEN();
                        } else {
                            gItemFusion->part[1] = CHOSEN.id;
                            gItemFusion->flags |= FUSION_ASK;
                            gItemFusion->text = TEXT_ASK;
                            ItemFusion_Say();
                            Movie_GotoLabel(&gItemFusion->movie[0], "fr_fusion_inf");
                            Movie_SetRate(&gItemFusion->movie[1], 60);
                            Movie_Reset(&gItemFusion->movie[1]);
                            gItemFusion->answer = 1;
                            PLAY_SE(SE_OK);
                            gItemFusion->flags |= FUSION_NO_BUTTONS;
                            SEE_CHOSEN();
                        }
                    } else {
                        gItemFusion->part[1] = CHOSEN.id;
                        gItemFusion->text = TEXT_NO_FIT;
                        ItemFusion_Say();
                        PLAY_SE(SE_BACK);
                        Movie_GotoLabel(&gItemFusion->movie[0], "fr_fusion_inf");
                        gItemFusion->flags |= FUSION_SAYS;
                        SEE_CHOSEN();
                    }
                } else {
                    PLAY_SE(SE_NO);
                }
            }
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            if (gItemFusion->part[0] == ITEM_NONE) {
                *isOn = 0;
                gItemFusion->flags = FUSION_LEAVE;
            } else {
                gItemFusion->part[0] = ITEM_NONE;
                ItemFusion_CountItems();
            }
            PLAY_SE(SE_BACK);
        }
    } else if (!(gItemFusion->flags & FUSION_RUNS)) {
        if (gPad[0].repeat & PAD_UP) {
            if (--gItemFusion->answer < 0) {
                gItemFusion->answer = 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            if (++gItemFusion->answer >= 2) {
                gItemFusion->answer = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if ((gPad[0].pressed & PAD_CROSS) && gItemFusion->answer == 0) {
            gItemFusion->text = TEXT_START;
            SAY();
            Movie_GotoLabel(&gItemFusion->movie[1], "fr_out");
            gItemFusion->result = ItemFusion_FindResult(gItemFusion->part[0], gItemFusion->part[1]);
            SAVE_ITEM(ITEM_POTARA).unk2--;
            gItemFusion->flags |= FUSION_RUNS;
            gItemFusion->flags &= ~FUSION_NO_BUTTONS;
            PLAY_SE(SE_OK);
        } else if ((gPad[0].pressed & PAD_TRIANGLE) ||
                   ((gPad[0].pressed & PAD_CROSS) && gItemFusion->answer == 1)) {
            gItemFusion->flags &= ~FUSION_ASK;
            gItemFusion->text = TEXT_CANCELED;
            gItemFusion->flags |= FUSION_SAYS;
            ItemFusion_Say();
            Movie_GotoLabel(&gItemFusion->movie[1], "fr_out");
            PLAY_SE(SE_BACK);
        }
    } else if (!(gItemFusion->flags & FUSION_SHOWN)) {
        if (gItemFusion->text == TEXT_START) {
            if (Voice_GetStat() == 5 || (gPad[0].pressed & PAD_CROSS)) {
                Movie_GotoLabel(&gItemFusion->movie[0], "fr_fusion_effect");
                if (gPad[0].pressed & PAD_CROSS) {
                    PLAY_SE(SE_OK);
                }
            }
        } else if (gPad[0].pressed & PAD_CROSS) {
            gItemFusion->flags |= FUSION_SHOWN;
            if (gItemFusion->result != ITEM_NONE) {
                SaveData_AddItem(gItemFusion->result, gItemFusion->info[gItemFusion->result].max, 1);
            }
            if (gItemFusion->info[gItemFusion->part[0]].max >= 2) {
                SAVE_ITEM(gItemFusion->part[0]).unk2--;
            }
            if (SAVE_ITEM(gItemFusion->part[0]).unk2 < 0) {
                SAVE_ITEM(gItemFusion->part[0]).unk2 = 0;
            }
            if (gItemFusion->info[gItemFusion->part[1]].max >= 2) {
                SAVE_ITEM(gItemFusion->part[1]).unk2--;
            }
            if (SAVE_ITEM(gItemFusion->part[1]).unk2 < 0) {
                SAVE_ITEM(gItemFusion->part[1]).unk2 = 0;
            }
            PLAY_SE(SE_OK);
        }
    } else {
        gItemFusion->flags &= ~(FUSION_ASK | FUSION_RUNS | FUSION_SHOWN);
        gItemFusion->result = ITEM_NONE;
        gItemFusion->part[0] = ITEM_NONE;
        gItemFusion->part[1] = ITEM_NONE;
        ItemFusion_CountItems();
        Movie_GotoLabel(&gItemFusion->movie[0], "fr_effect_return");
    }
}

s32 ItemFusion_Run(s32 part) {
    s32 isOn = 1;

    ItemFusion_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        ItemFusion_Step();
        ItemFusion_Draw();
        Text_Draw();
        ItemText_Draw(CHOSEN.id);
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && gItemFusion->text == TEXT_GREETING && !gItemFusion->isGreeted &&
            Movie_TakesPad(&gItemFusion->movie[0])) {
            gItemFusion->isGreeted = 1;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gItemFusion->flags & FUSION_LEAVE) {
            if (gItemFusion->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            ItemFusion_Control(&isOn);
        }
    }
    ItemFusion_Term();
    VifList_Reset();
    return isOn;
}

/* Values of game's unk1C. */
#define EDIT_KIND_MENU 0x35
#define EDIT_KIND_CHARA 0x36
#define EDIT_KIND_ITEM 0x38 /* choose one for the character */
#define EDIT_KIND_ITEMS 0x39
#define EDIT_KIND_FUSION 0x3A

s32 EditMode_Run(void) {
    s32 isDone = 0;
    s32 ret = 1;

    if (gFileLoadStep == 0) {
        File_LoadStep(gGameWork->fileBase + 9, 0, 1);
        while ((gFileLoadStep = File_LoadStep(0, 0, 0)) == 0) {
        }
    }
    func_00298158(0);
    Bgm_Play(0x3E2B);
    SpuMem_Push();
    Sound_LoadBank(0x33D0, 0);
    do {
        switch (gGameWork->unk1C) {
            case EDIT_KIND_MENU:
                if (!EditMenu_Run(1)) {
                    gGameWork->unk1C = 4;
                    ret = 0;
                    isDone = 1;
                }
                break;
            case EDIT_KIND_CHARA:
                if (CharaEdit_Run(2)) {
                    gGameWork->unk1C = EDIT_KIND_ITEM;
                } else {
                    gGameWork->unk1C = EDIT_KIND_MENU;
                }
                break;
            case EDIT_KIND_ITEM:
                ItemList_Run(3);
                gGameWork->unk1C = EDIT_KIND_CHARA;
                break;
            case EDIT_KIND_ITEMS:
                ItemList_Run(3);
                gGameWork->unk1C = EDIT_KIND_MENU;
                break;
            case EDIT_KIND_FUSION:
                ItemFusion_Run(4);
                gGameWork->unk1C = EDIT_KIND_MENU;
                break;
        }
    } while (!isDone);
    Adx_StopAll();
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free((void *)gFileLoadStep);
    gFileLoadStep = 0;
    return ret;
}
