#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "screen/chara_edit.h"
#include "screen/item_list.h"
#include "screen/item_text.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/pad.h"

/*
 * The list of the player's items in five kinds, with their number and the share that was found so far. Of kind 0x38 it
 * opens from the character edit screen: then the first line is the item that the character has now, and one can be
 * chosen.
 */

#define KINDS 5
#define ITEMS 579
#define LIST_MOVIES 2
#define LINES 7

/* Flags of an item in the save data. */
#define SAVE_ITEM_KNOWN 1
#define SAVE_ITEM_NEW 2

#define LIST_NO_CURSOR 1 /* guess */
#define LIST_LEAVE 2

enum { STATE_LIST, STATE_TEXT };

typedef struct {
    void *file;
    u32 *archive;
    u32 *names;
    Movie movie[LIST_MOVIES]; /* 0xC */
    ScreenTex *tex; /* 0x5C */
    MoviePic *picture0[6]; /* 0x60 */
    MoviePic *picture1[13]; /* 0x78 */
    s32 flags; /* 0xAC */
    s32 cursor[KINDS]; /* 0xB0 */
    s32 kind; /* 0xC4 */
    s32 kindNum;
    s32 line; /* 0xCC: of the cursor */
    s32 time;
    s32 unkD4;
    s32 state;
    s32 percent; /* 0xDC */
    s32 textItem;
    s32 num[KINDS]; /* 0xE4 */
    s32 item[KINDS][ITEMS]; /* 0xF8 */
    s32 top[KINDS]; /* 0x2E34: first and last line on the screen */
    s32 bottom[KINDS];
    Item *info; /* 0x2E5C */
    MovieRect *fontPercent;
    MovieRect *font;
} ItemList; /* 0x2E68 */

ItemList *gItemList = NULL;

#define KIND gItemList->kind
#define IS_CHOICE (gGameWork->unk1C == SCREEN_KIND_38)
/* Lines of items; a choice has the present item in the first one. */
#define LINE_NUM (IS_CHOICE ? LINES - 1 : LINES)
/* The item in a line. */
#define ITEM_AT(line) gItemList->item[KIND][gItemList->top[KIND] + (IS_CHOICE ? (line) - 1 : (line))]
#define SAVE_ITEM(id) CharaEdit_GetSave()->unk1F30[id]
#define EDIT_SLOT CharaEdit_GetSave()->chara[gGameWork->edit.idx].item[gGameWork->edit.slot]
#define EDIT_PAD ((gGameWork->edit.flags & GAME_EDIT_PAD_2) ? 1 : 0)

extern s32 D_003876AC;

void func_00277E70(ScreenTex *tex, s32 a, s32 b);
void func_0028B090(void);
void func_0028B218(void);
void func_0028BDA0(void);
void func_00297978(void);
void func_00297FE0(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void func_002A0800(void);
s32 func_00325830(char *dst, const char *format, ...);

#define LOAD_TEX(part)                                         \
    tex = (ScreenTex *)ARCHIVE_PART(gItemList->archive, part); \
    func_00286568(&tex, (u32 *)tex, (u32 *)tex)

void ItemList_Init(s32 idx) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;
    s32 known;
    s32 num;

    gItemList = Mem_Alloc(sizeof(ItemList));
    memset(gItemList, 0, sizeof(ItemList));
    gItemList->file = ARCHIVE_PART((u32 *)D_003876AC, idx);
    gItemList->archive = func_002B24C8(gItemList->file, NULL, 0);
    LOAD_TEX(14);
    gItemList->tex = tex;
    LOAD_TEX(5);
    gItemList->picture0[2] = TEX_PICTURE(tex, 0);
    gItemList->picture0[3] = TEX_PICTURE(tex, 1);
    LOAD_TEX(6);
    gItemList->picture0[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gItemList->picture0[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gItemList->picture0[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(10);
    gItemList->picture0[1] = TEX_PICTURE(tex, 0);
    movie = &gItemList->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gItemList->archive, 4), gItemList->picture0);
    Movie_SetRate(movie, 60);
    if (IS_CHOICE) {
        LOAD_TEX(2);
        gItemList->picture1[12] = TEX_PICTURE(tex, 0);
    }
    LOAD_TEX(1);
    gItemList->picture1[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gItemList->picture1[1] = TEX_PICTURE(tex, 0);
    gItemList->picture1[2] = TEX_PICTURE(tex, 1);
    LOAD_TEX(16);
    gItemList->picture1[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(23);
    gItemList->picture1[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(18);
    if (IS_CHOICE) {
        gItemList->picture1[10] = TEX_PICTURE(tex, 0);
        gItemList->picture1[9] = NULL;
    } else {
        gItemList->picture1[10] = NULL;
        gItemList->picture1[9] = TEX_PICTURE(tex, 0);
    }
    LOAD_TEX(19);
    gItemList->picture1[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(21);
    gItemList->picture1[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(22);
    gItemList->picture1[6] = TEX_PICTURE(tex, 0);
    LOAD_TEX(20);
    gItemList->picture1[11] = TEX_PICTURE(tex, 0);
    movie = &gItemList->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gItemList->archive, 17), gItemList->picture1);
    Movie_SetRate(movie, 60);
    gItemList->font = (MovieRect *)ARCHIVE_PART(gItemList->archive, 15);
    gItemList->fontPercent = (MovieRect *)ARCHIVE_PART(gItemList->archive, 9);
    gItemList->names = ARCHIVE_PART(gItemList->archive, 11);
    gItemList->info = (Item *)(ARCHIVE_PART(gItemList->archive, 12) + 1);
    ItemText_Init(ARCHIVE_PART(gItemList->archive, 13));
    num = 0;
    known = 0;
    for (i = 0; i < ITEMS; i++) {
        if (!(gItemList->info[i].flags & 0x41)) {
            num++;
            gItemList->item[gItemList->info[i].icon][gItemList->num[gItemList->info[i].icon]] = i;
            gItemList->num[gItemList->info[i].icon]++;
            known += SAVE_ITEM(i).unk0 & SAVE_ITEM_KNOWN;
        }
    }
    gItemList->percent = (f32)known / (f32)num * 100.0f;
    for (i = 0; i < KINDS; i++) {
        gItemList->cursor[i] = 0;
        gItemList->top[i] = gItemList->cursor[i];
        gItemList->bottom[i] = gItemList->cursor[i] + LINE_NUM - 1;
    }
    if (IS_CHOICE) {
        gItemList->kindNum = 2;
        if (gGameWork->edit.flags & GAME_EDIT_RESUME) {
            KIND = gGameWork->edit.listKind;
            gItemList->cursor[KIND] = gGameWork->edit.listCursor;
            gItemList->top[KIND] = gGameWork->edit.listTop;
            gItemList->bottom[KIND] = gGameWork->edit.listBottom;
            gGameWork->edit.flags ^= GAME_EDIT_RESUME;
        }
    } else {
        gItemList->kindNum = KINDS;
    }
}

void ItemList_Term(void) {
    s32 i;

    ItemText_Term();
    for (i = 0; i < LIST_MOVIES; i++) {
        Movie_Close(&gItemList->movie[i]);
    }
    Mem_Free(gItemList->archive);
    Mem_Free(gItemList);
}

void ItemList_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;
    s32 j;

    func_00277E70(gItemList->tex, 0, 0x80);
    movie = &gItemList->movie[0];
    if (!IS_CHOICE) {
        rect.top = 0x40;
        rect.bottom = 0x80;
        rect.left = 0;
        rect.right = 0x200;
        Movie_FindClip(movie, "mc_title_text", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    {
        char icon[KINDS][64] = { "mc_item_category_icon_blue", "mc_item_category_icon_yellow",
                                 "mc_item_category_icon_purple", "mc_item_category_icon_green",
                                 "mc_item_category_icon_doragonball" };
        char name[32];
        MovieRef number[4];
        u8 digit[16];
        char plate[64];
        char text[64];
        char potara[32];
        char mark[32];

        for (i = 0; i < KINDS; i++) {
            Movie_FindClip(movie, icon[i], &ref);
            if (IS_CHOICE && i >= gItemList->kindNum) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
            rect.top = i / 4 * 64;
            rect.bottom = rect.top + 64;
            rect.left = i % 4 * 64;
            rect.right = rect.left + 64;
            Movie_SetClipRect(movie, &ref, &rect);
        }
        Movie_FindClip(movie, "mc_item_category_icon_on_cursor", &ref);
        Movie_SetClipPos(movie, &ref, KIND * 50, 0);
        rect.top = KIND / 4 * 64;
        rect.bottom = rect.top + 64;
        rect.left = KIND % 4 * 64;
        rect.right = rect.left + 64;
        Movie_FindClip(movie, "mc_item_category_icon_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        rect.top = KIND * 32;
        rect.left = 0;
        rect.right = 0x100;
        rect.bottom = rect.top + 32;
        Movie_FindClip(movie, "mc_item_category_name", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        for (i = 0; i < 4; i++) {
            func_00325830(name, "mc_collect_number%d", 4 - i);
            Movie_FindClip(movie, name, &number[i]);
        }
        if (IS_CHOICE) {
            digit[0] = DIGIT_BLANK;
            digit[1] = DIGIT_BLANK;
            digit[2] = DIGIT_BLANK;
            digit[3] = DIGIT_BLANK;
            digit[4] = DIGIT_END;
            Digits_Draw(movie, number, 0, 0, gItemList->fontPercent, digit);
        } else {
            Digits_SetZeros(digit, gItemList->percent, 3, 1);
            digit[3] = DIGIT_DASH;
            digit[4] = DIGIT_END;
            Digits_Draw(movie, number, 0, 0, gItemList->fontPercent, digit);
        }
        movie = &gItemList->movie[1];
        for (i = 0; i < LINE_NUM; i++) {
            if (gItemList->top[KIND] + i == gItemList->cursor[KIND]) {
                gItemList->line = IS_CHOICE ? i + 1 : i;
                break;
            }
        }
        Movie_FindClip(movie, "mc_cursor", &ref);
        Movie_SetClipPos(movie, &ref, 0, gItemList->line * 36);
        for (i = 0; i < 2; i++) {
            Movie_FindClip(movie, i ? "mc_button_icon_box" : "mc_button_icon_takeoff", &ref);
            Movie_SetClipPos(movie, &ref, 0, 6);
        }
        for (i = 0; i < LINES; i++) {
            func_00325830(plate, "mc_item_plate%d", i + 1);
            Movie_FindClip(movie, plate, &ref);
            if (IS_CHOICE && i == 0) {
                Movie_SetClipClut(movie, &ref, 4);
            } else if (i == gItemList->line) {
                Movie_SetClipClut(movie, &ref, 1);
            } else if (SAVE_ITEM(ITEM_AT(i)).unk0 & SAVE_ITEM_KNOWN) {
                if (IS_CHOICE && !Items_CanCarry(gItemList->item[KIND][gItemList->top[KIND] + i - 1],
                                                 gGameWork->edit.chara, gItemList->info)) {
                    Movie_SetClipClut(movie, &ref, 2);
                } else {
                    Movie_SetClipClut(movie, &ref, 0);
                }
            } else {
                Movie_SetClipClut(movie, &ref, 2);
            }
        }
        for (i = 0; i < LINES; i++) {
            s32 id;

            func_00325830(text, "mc_dummy_text_%d", i + 1);
            Movie_FindClip(movie, text, &ref);
            if (IS_CHOICE) {
                if (i == 0) {
                    if (EDIT_SLOT.id == 0) {
                        continue;
                    }
                    id = EDIT_SLOT.id - 1;
                } else {
                    id = SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i - 1]).unk0 & SAVE_ITEM_KNOWN
                             ? gItemList->item[KIND][gItemList->top[KIND] + i - 1]
                             : ITEMS;
                }
            } else {
                id = SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i]).unk0 & SAVE_ITEM_KNOWN
                         ? gItemList->item[KIND][gItemList->top[KIND] + i]
                         : ITEMS;
            }
            ScreenText_DrawFit(movie, &ref, 2, 0, gItemList->names, id + 1, 0, 0x160);
        }
        for (i = 0; i < LINES; i++) {
            s32 kind;

            func_00325830(potara, "mc_potara_%d", i + 1);
            Movie_FindClip(movie, potara, &ref);
            kind = KIND;
            if (IS_CHOICE && i == 0) {
                kind = gItemList->info[EDIT_SLOT.id - 1].icon;
            }
            if (kind == 4) {
                rect.top = (i + kind) / 4 * 64;
                rect.bottom = rect.top + 64;
                rect.left = (i + kind) % 4 * 64;
                rect.right = rect.left + 64;
            } else {
                rect.top = kind / 4 * 64;
                rect.bottom = rect.top + 64;
                rect.left = kind % 4 * 64;
                rect.right = rect.left + 64;
            }
            Movie_SetClipRect(movie, &ref, &rect);
        }
        for (i = 0; i < LINES; i++) {
            func_00325830(mark, "mc_new%d", i + 1);
            Movie_FindClip(movie, mark, &ref);
            rect.top = 0x20;
            rect.bottom = 0x40;
            rect.left = 0;
            rect.right = 0x40;
            if (IS_CHOICE) {
                if (i != 0 &&
                    (SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i - 1]).unk0 & SAVE_ITEM_KNOWN) &&
                    (SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i - 1]).unk0 & SAVE_ITEM_NEW)) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    Movie_SetClipRect(movie, &ref, &rect);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                }
            } else {
                if ((SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i]).unk0 & SAVE_ITEM_KNOWN) &&
                    (SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i]).unk0 & SAVE_ITEM_NEW)) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    Movie_SetClipRect(movie, &ref, &rect);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                }
            }
        }
        {
            char format[4][32] = { "mc_mini_numer_%d_x", "mc_mini_numer_%d_3", "mc_mini_numer_%d_2",
                                   "mc_mini_numer_%d_1" };
            char part[4][32];
            MovieRef count[4];

            for (i = 0; i < LINES; i++) {
                for (j = 0; j < 4; j++) {
                    func_00325830(part[j], format[j], i + 1);
                    Movie_FindClip(movie, part[j], &count[j]);
                }
                if (IS_CHOICE) {
                    if (i == 0) {
                        if (gItemList->info[EDIT_SLOT.id - 1].flags & ITEM_GROWS) {
                            digit[0] = DIGIT_BLANK;
                            Digits_SetZeros(&digit[1], EDIT_SLOT.exp, 3, 1);
                        } else {
                            digit[0] = DIGIT_BLANK;
                            digit[1] = DIGIT_DASH;
                            digit[2] = DIGIT_DASH;
                            digit[3] = DIGIT_DASH;
                            digit[4] = DIGIT_END;
                        }
                        Digits_Draw(movie, count, -7, 0, gItemList->font, digit);
                    } else {
                        if ((SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i - 1]).unk0 & SAVE_ITEM_KNOWN) &&
                            gItemList->info[gItemList->item[KIND][gItemList->top[KIND] + i - 1]].max != 1) {
                            digit[0] = DIGIT_TIMES;
                            Digits_SetZeros(&digit[1],
                                            SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i - 1]).unk2, 3, 1);
                            Digits_Draw(movie, count, 0, 0, gItemList->font, digit);
                        } else {
                            digit[0] = DIGIT_BLANK;
                            digit[1] = DIGIT_BLANK;
                            digit[2] = DIGIT_BLANK;
                            digit[3] = DIGIT_BLANK;
                            digit[4] = DIGIT_END;
                            Digits_Draw(movie, count, 0, 0, gItemList->font, digit);
                        }
                    }
                } else {
                    if ((SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i]).unk0 & SAVE_ITEM_KNOWN) &&
                        gItemList->info[gItemList->item[KIND][gItemList->top[KIND] + i]].max != 1) {
                        digit[0] = DIGIT_TIMES;
                        Digits_SetZeros(&digit[1], SAVE_ITEM(gItemList->item[KIND][gItemList->top[KIND] + i]).unk2, 3,
                                        1);
                        Digits_Draw(movie, count, 0, 0, gItemList->font, digit);
                    } else {
                        digit[0] = DIGIT_BLANK;
                        digit[1] = DIGIT_BLANK;
                        digit[2] = DIGIT_BLANK;
                        digit[3] = DIGIT_BLANK;
                        digit[4] = DIGIT_END;
                        Digits_Draw(movie, count, 0, 0, gItemList->font, digit);
                    }
                }
            }
        }
        if (!IS_CHOICE) {
            Movie_FindClip(movie, "mc_exp", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
        {
            f32 num = gItemList->num[KIND];
            f32 scale = (IS_CHOICE ? 6.0f : 7.0f) / num * 7.1f;
            s32 y = 227.2f / gItemList->num[KIND] * gItemList->top[KIND];

            Movie_FindClip(movie, "mc_plate_ber", &ref);
            Movie_SetClipScale(movie, &ref, 1.0f, scale);
            Movie_SetClipPos(movie, &ref, 0, y);
        }
        if (IS_CHOICE) {
            Movie_FindClip(movie, "mc_yazirusi_up", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            Movie_FindClip(movie, "mc_yazirusi_up2", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            if (gItemList->top[KIND] == 0) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        } else {
            Movie_FindClip(movie, "mc_yazirusi_up2", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            Movie_FindClip(movie, "mc_yazirusi_up", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            if (gItemList->top[KIND] == 0) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
        rect.top = 0x20;
        rect.bottom = 0x40;
        rect.left = 0;
        rect.right = 0x20;
        Movie_FindClip(movie, "mc_yazirusi_down", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        if (gItemList->bottom[KIND] == gItemList->num[KIND] - 1) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
        for (i = 0; i < LIST_MOVIES; i++) {
            Movie_Draw(&gItemList->movie[i]);
        }
    }
}

void ItemList_Update(void) {
}

void ItemList_Step(void) {
    s32 i;

    for (i = 0; i < LIST_MOVIES; i++) {
        Movie_Step(&gItemList->movie[i]);
    }
    ItemText_Step();
}

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_NO 7
#define PLAY_SE(se) func_00297FE0(0, se, 0x40, 0x40, 1)

void ItemList_Control(s32 *isItem) {
    switch (gItemList->state) {
    case STATE_LIST:
        if (gPad[EDIT_PAD].repeat & PAD_UP) {
            if (gItemList->cursor[KIND] > 0) {
                gItemList->cursor[KIND]--;
                if (gItemList->cursor[KIND] < gItemList->top[KIND]) {
                    gItemList->top[KIND]--;
                    gItemList->bottom[KIND]--;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].repeat & PAD_DOWN) {
            if (gItemList->cursor[KIND] < gItemList->num[KIND] - 1) {
                gItemList->cursor[KIND]++;
                if (gItemList->cursor[KIND] > gItemList->bottom[KIND]) {
                    gItemList->top[KIND]++;
                    gItemList->bottom[KIND]++;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].repeat & PAD_L1) {
            if (gItemList->cursor[KIND] > 0) {
                gItemList->cursor[KIND] -= LINE_NUM;
                while (gItemList->cursor[KIND] < 0) {
                    gItemList->cursor[KIND]++;
                }
                gItemList->top[KIND] -= LINE_NUM;
                gItemList->bottom[KIND] -= LINE_NUM;
                while (gItemList->top[KIND] < 0) {
                    gItemList->top[KIND]++;
                    gItemList->bottom[KIND]++;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].repeat & PAD_R1) {
            if (gItemList->cursor[KIND] < gItemList->num[KIND] - 1) {
                gItemList->cursor[KIND] += LINE_NUM;
                while (gItemList->cursor[KIND] > gItemList->num[KIND] - 1) {
                    gItemList->cursor[KIND]--;
                }
                gItemList->top[KIND] += LINE_NUM;
                gItemList->bottom[KIND] += LINE_NUM;
                while (gItemList->bottom[KIND] > gItemList->num[KIND] - 1) {
                    gItemList->top[KIND]--;
                    gItemList->bottom[KIND]--;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].repeat & PAD_L2) {
            if (gItemList->cursor[KIND] > 0) {
                gItemList->cursor[KIND] = 0;
                gItemList->top[KIND] = 0;
                gItemList->bottom[KIND] = LINE_NUM - 1;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].repeat & PAD_R2) {
            if (gItemList->cursor[KIND] < gItemList->num[KIND] - 1) {
                gItemList->cursor[KIND] = gItemList->num[KIND] - 1;
                gItemList->top[KIND] = gItemList->num[KIND] - LINE_NUM;
                gItemList->bottom[KIND] = gItemList->num[KIND] - 1;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].repeat & PAD_LEFT) {
            KIND--;
            if (KIND < 0) {
                KIND = gItemList->kindNum - 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[EDIT_PAD].repeat & PAD_RIGHT) {
            KIND++;
            if (KIND > gItemList->kindNum - 1) {
                KIND = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[EDIT_PAD].pressed & PAD_SQUARE) {
            if (SAVE_ITEM(ITEM_AT(gItemList->line)).unk0 & SAVE_ITEM_KNOWN) {
                ItemText_Open(60);
                gItemList->textItem = ITEM_AT(gItemList->line);
                gItemList->state = STATE_TEXT;
                if (SAVE_ITEM(ITEM_AT(gItemList->line)).unk0 & SAVE_ITEM_NEW) {
                    SAVE_ITEM(ITEM_AT(gItemList->line)).unk0 ^= SAVE_ITEM_NEW;
                }
                PLAY_SE(SE_OK);
            } else {
                PLAY_SE(SE_NO);
            }
        } else if ((gPad[EDIT_PAD].pressed & PAD_CROSS) && IS_CHOICE) {
            if ((SAVE_ITEM(ITEM_AT(gItemList->line)).unk0 & SAVE_ITEM_KNOWN) &&
                SAVE_ITEM(ITEM_AT(gItemList->line)).unk2 != 0) {
                if (Items_CanCarry(ITEM_AT(gItemList->line), gGameWork->edit.chara, gItemList->info)) {
                    gItemList->flags |= LIST_NO_CURSOR;
                    gItemList->flags |= LIST_LEAVE;
                    gItemList->time = 15;
                    if (SAVE_ITEM(ITEM_AT(gItemList->line)).unk0 & SAVE_ITEM_NEW) {
                        SAVE_ITEM(ITEM_AT(gItemList->line)).unk0 ^= SAVE_ITEM_NEW;
                    }
                    PLAY_SE(SE_OK);
                } else {
                    PLAY_SE(SE_NO);
                }
            } else {
                PLAY_SE(SE_NO);
            }
        } else if (gPad[EDIT_PAD].pressed & PAD_TRIANGLE) {
            ScreenFade_Out(0, 0, 0);
            *isItem = 0;
            PLAY_SE(SE_BACK);
        }
        break;
    case STATE_TEXT:
        if (gPad[EDIT_PAD].pressed & (PAD_SQUARE | PAD_TRIANGLE)) {
            ItemText_Close();
            gItemList->state = STATE_LIST;
            PLAY_SE(SE_BACK);
        }
        break;
    }
}

s32 ItemList_Run(s32 idx) {
    s32 isItem = 1;

    ItemList_Init(idx);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        func_0028B090();
        func_0028BDA0();
        func_00297978();
        ScreenFade_Update();
        ItemList_Step();
        ItemList_Draw();
        func_002A0800();
        ItemText_Draw(gItemList->textItem);
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            break;
        }
        if (gItemList->flags & LIST_LEAVE) {
            if (gItemList->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                gGameWork->edit.listKind = KIND;
                gGameWork->edit.listCursor = gItemList->cursor[KIND];
                gGameWork->edit.listTop = gItemList->top[KIND];
                gGameWork->edit.listBottom = gItemList->bottom[KIND];
            }
        } else {
            ItemList_Control(&isItem);
        }
    }
    if (isItem) {
        if (IS_CHOICE) {
            gGameWork->edit.flags |= GAME_EDIT_ITEM;
            gGameWork->edit.item = ITEM_AT(gItemList->line) + 1;
        }
    } else {
        if (IS_CHOICE) {
            gGameWork->edit.flags |= GAME_EDIT_NO_ITEM;
        }
    }
    ItemList_Term();
    func_0028B218();
    return isItem;
}
