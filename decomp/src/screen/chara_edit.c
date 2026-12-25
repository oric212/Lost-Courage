#include "common.h"
#include "battle/battle_work.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/movie.h"
#include "screen/pass_view.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/pad.h"

/*
 * The screen where a character gets its items and the way it fights when the console controls it. It also opens for
 * one character only, from other menus: kind 0x37 without the list of characters, kind 0x29 only to look at it.
 */

#define EDIT_SLOTS 7
#define EDIT_VALUES 8
#define EDIT_VALUE_MAX 20
#define EDIT_MARKS 11 /* the values, health and ki in points, the level */
#define EDIT_MARK_LEVEL 10
#define EDIT_MOVIES 4
#define EDIT_FACES 134
#define EDIT_FILE_CHARA 0x56B

/* CharaEdit.flags */
#define EDIT_MOVED 1 /* another character was chosen */
#define EDIT_PICTURE 0x40
#define EDIT_NO_CURSOR 0x100
#define EDIT_LEAVE 0x400

/* CharaEdit.mode; from 7 on for the kind 0x29. */
enum {
    EDIT_CHARA,
    EDIT_MENU,
    EDIT_LOGIC,
    EDIT_ITEMS,
    EDIT_PASSWORD,
    EDIT_ITEM_TEXT,
    EDIT_NEW_ITEM,
    EDIT_VIEW_MENU,
    EDIT_VIEW_ITEMS,
    EDIT_VIEW_LOGIC,
    EDIT_VIEW_PASSWORD,
    EDIT_VIEW_ITEM_TEXT
};

enum { CHANGE_NONE, CHANGE_SAME, CHANGE_LESS, CHANGE_MORE };

typedef struct {
    SaveSlot slot[EDIT_SLOTS];
} EditSlots; /* 0x1C */

typedef struct {
    s32 value[EDIT_VALUES];
} EditValues; /* 0x20 */

typedef struct {
    void *file;
    u32 *archive;
    void *packed;   /* the picture of the character, as it is loaded */
    u32 *portrait;
    u32 *faces; /* 0x10: archive with a small picture of each character */
    u32 *names;
    u32 *forms;
    u32 *itemNames;
    u32 *unk20;
    Movie movie[EDIT_MOVIES]; /* 0x24 */
    ScreenTex *tex; /* 0xC4 */
    MoviePic *picture1[26]; /* 0xC8: of movie 1 */
    MoviePic *picture0[4];  /* 0x130 */
    MoviePic *picture2[13]; /* 0x140: from the fourth: the faces in this line of the list */
    MoviePic *faceOld[7];   /* 0x174 */
    MoviePic *picture3[13]; /* 0x190 */
    s32 flags; /* 0x1C4 */
    s32 column;
    s32 row;
    s32 loaded; /* 0x1D0: the character whose picture is loaded */
    s32 menu;
    s32 logic;
    s32 slot;
    s32 menuNum; /* 0x1E0 */
    s32 num;
    CharaEntry *list[2]; /* 0x1E8: of both players */
    s32 entryNum;
    CharaEntry entry[2][LIST_MAX]; /* 0x1F4 */
    s32 rows; /* 0x3214 */
    s32 slotNumBase;
    s32 slotNum[2]; /* 0x321C: now, with the new item */
    s32 loadState;
    s32 mode;
    f32 alpha; /* of the character's picture */
    s32 time; /* 0x3230 */
    s32 unk3234;
    s32 unk3238;
    s32 total;
    s32 change[EDIT_MARKS]; /* 0x3240 */
    EditValues value; /* 0x326C */
    EditValues valueNew;
    s32 markTime[EDIT_MARKS]; /* 0x32AC */
    s32 markCell[EDIT_MARKS];
    s32 ask; /* 0x3304 */
    s32 unk3308;
    s32 answer;
    s32 question;
    EditSlots newSlot; /* 0x3314 */
    s32 removed[EDIT_SLOTS]; /* 0x3330 */
    Item *item; /* 0x334C */
    ItemParam *param;
    CharaInfo *info;
    u32 *unk3358;
    MovieRect *fontLevel;
    MovieRect *font; /* 0x3360 */
} CharaEdit; /* 0x3364 */

CharaEdit *gCharaEdit = NULL;

#define EDIT_IDX (gCharaEdit->column + gCharaEdit->row * LIST_COLUMNS)
#define EDIT_IDX_ROW (gCharaEdit->row * LIST_COLUMNS + gCharaEdit->column)
#define EDIT_SIDE ((gGameWork->edit.flags & GAME_EDIT_SIDE_2) ? 1 : 0)
#define EDIT_PAD ((gGameWork->edit.flags & GAME_EDIT_PAD_2) ? 1 : 0)
#define EDIT_CHARA_INFO gCharaEdit->info[gCharaEdit->list[EDIT_SIDE][EDIT_IDX_ROW].id]
#define EDIT_SAVE_CHARA CharaEdit_GetSave()->chara[EDIT_IDX]
#define EDIT_SLOT EDIT_SAVE_CHARA.item[gCharaEdit->slot]

extern s32 D_003876AC;

s32 Voice_FadeOut(void);
void Gfx_ShowFrame(void);
void Gfx_WaitVsync(void);
void func_00277E70(ScreenTex *tex, s32 a, s32 b);
void func_0028B090(void);
void func_0028B218(void);
void func_0028BDA0(void);
void func_00297978(void);
void func_00297FE0(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void func_002A0800(void);
s32 func_00325830(char *dst, const char *format, ...);

/* The window with an item's text (0x250BF0). */
void func_00250BF0(u32 *archive);
void func_00250D90(void);
void func_00250DC0(s32 item);
void func_00251030(s32 rate);
void func_00251088(void);
void func_002510E0(void);

/* The window with a question (0x29BB88). */
void func_0029BB88(u32 *archive, u32 *text);
void func_0029BD28(void);
void func_0029C1E8(s32 a);
void func_0029C550(s32 a);
s32 func_0029C640(s32 a);
void func_0029C7C0(s32 a);
void func_0029C7D0(s32 a);
void func_0029C800(s32 question);
void func_0029C820(s32 a);
s32 func_0029C830(void);

SaveData *CharaEdit_GetSave(void) {
    if (gGameWork->save[0] != NULL && gGameWork->save[1] != NULL) {
        return gGameWork->save[EDIT_SIDE];
    }
    return gSaveData;
}

void CharaEdit_CountSlots(SaveSlot *slot, s32 which) {
    s32 num;
    s32 i;

    gCharaEdit->slotNum[which] = EDIT_CHARA_INFO.slots;
    gCharaEdit->slotNumBase = EDIT_CHARA_INFO.slots;
    num = EDIT_CHARA_INFO.slots;
    for (i = 0; i < EDIT_SLOTS; i++) {
        if (slot[i].id != 0) {
            Item *item = &gCharaEdit->item[slot[i].id - 1];

            if (item->flags & ITEM_SLOTS) {
                s32 more = gCharaEdit->param[item->param].slots;

                gCharaEdit->slotNum[which] += more;
                num += more;
            }
        }
        num--;
        if (num == 0) {
            break;
        }
    }
    if (gCharaEdit->slotNum[which] > EDIT_SLOTS) {
        gCharaEdit->slotNum[which] = EDIT_SLOTS;
    }
}

void CharaEdit_CutSlots(s32 which) {
    SaveSlot *slot;
    s32 i;

    if (which == 0) {
        slot = EDIT_SAVE_CHARA.item;
    } else {
        slot = gCharaEdit->newSlot.slot;
    }
    CharaEdit_CountSlots(slot, which);
    for (i = gCharaEdit->slotNum[which]; i < EDIT_SLOTS; i++) {
        if (slot[i].id != 0) {
            if (which == 0) {
                CharaEdit_GetSave()->unk1F30[slot[i].id - 1].unk2++;
                if (gCharaEdit->item[slot[i].id - 1].max < CharaEdit_GetSave()->unk1F30[slot[i].id - 1].unk2) {
                    CharaEdit_GetSave()->unk1F30[slot[i].id - 1].unk2 = gCharaEdit->item[slot[i].id - 1].max;
                }
            } else {
                gCharaEdit->removed[i] = slot[i].id;
            }
        }
        slot[i].id = 0;
        slot[i].exp = 0;
    }
    CharaEdit_CountSlots(slot, which);
}

void CharaEdit_RemoveItem(void) {
    if (EDIT_SLOT.id != 0) {
        CharaEdit_GetSave()->unk1F30[EDIT_SLOT.id - 1].unk2++;
        if (gCharaEdit->item[EDIT_SLOT.id - 1].max < CharaEdit_GetSave()->unk1F30[EDIT_SLOT.id - 1].unk2) {
            CharaEdit_GetSave()->unk1F30[EDIT_SLOT.id - 1].unk2 = gCharaEdit->item[EDIT_SLOT.id - 1].max;
        }
    }
    EDIT_SLOT.id = 0;
    EDIT_SLOT.exp = 0;
}

void CharaEdit_TakeNew(void) {
    s32 i;

    if (EDIT_SLOT.id != 0) {
        CharaEdit_GetSave()->unk1F30[EDIT_SLOT.id - 1].unk2++;
        if (gCharaEdit->item[EDIT_SLOT.id - 1].max < CharaEdit_GetSave()->unk1F30[EDIT_SLOT.id - 1].unk2) {
            CharaEdit_GetSave()->unk1F30[EDIT_SLOT.id - 1].unk2 = gCharaEdit->item[EDIT_SLOT.id - 1].max;
        }
    }
    CharaEdit_GetSave()->unk1F30[gGameWork->edit.item - 1].unk2--;
    *(EditSlots *)CharaEdit_GetSave()->chara[EDIT_IDX_ROW].item = gCharaEdit->newSlot;
    gCharaEdit->slotNum[0] = gCharaEdit->slotNum[1];
    gCharaEdit->value = gCharaEdit->valueNew;
    memset(gCharaEdit->change, 0, sizeof(gCharaEdit->change));
    for (i = 0; i < EDIT_SLOTS; i++) {
        if (gCharaEdit->removed[i] != 0) {
            CharaEdit_GetSave()->unk1F30[gCharaEdit->removed[i] - 1].unk2++;
            if (gCharaEdit->item[gCharaEdit->removed[i] - 1].max <
                CharaEdit_GetSave()->unk1F30[gCharaEdit->removed[i] - 1].unk2) {
                CharaEdit_GetSave()->unk1F30[gCharaEdit->removed[i] - 1].unk2 =
                    gCharaEdit->item[gCharaEdit->removed[i] - 1].max;
            }
        }
    }
    gCharaEdit->unk3234 = EDIT_CHARA_INFO.unk0;
    gCharaEdit->unk3238 = EDIT_CHARA_INFO.unk4;
}

void CharaEdit_Compare(void) {
    s32 total[2];
    s32 i;

    for (i = 0; i < EDIT_VALUES; i++) {
        if (gCharaEdit->value.value[i] < gCharaEdit->valueNew.value[i]) {
            gCharaEdit->change[i] = CHANGE_MORE;
        } else if (gCharaEdit->value.value[i] > gCharaEdit->valueNew.value[i]) {
            gCharaEdit->change[i] = CHANGE_LESS;
        } else {
            gCharaEdit->change[i] = CHANGE_SAME;
        }
    }
    total[0] = Items_SumParams(gCharaEdit->value.value);
    total[1] = Items_SumParams(gCharaEdit->valueNew.value);
    if (total[0] < total[1]) {
        gCharaEdit->change[EDIT_MARK_LEVEL] = CHANGE_MORE;
    } else if (total[0] > total[1]) {
        gCharaEdit->change[EDIT_MARK_LEVEL] = CHANGE_LESS;
    } else {
        gCharaEdit->change[EDIT_MARK_LEVEL] = CHANGE_SAME;
    }
    gCharaEdit->total = total[1];
}

void CharaEdit_SetFaces(s32 side) {
    s32 i;

    for (i = 0; i < LIST_COLUMNS; i++) {
        ScreenTex *tex = (ScreenTex *)ARCHIVE_PART(
            gCharaEdit->faces, gCharaEdit->list[side][gCharaEdit->row * LIST_COLUMNS + i].id + 1);

        gCharaEdit->faceOld[i] = gCharaEdit->picture2[3 + i];
        gCharaEdit->picture2[3 + i] = TEX_PICTURE(tex, 0);
    }
}

void CharaEdit_Load(void) {
    ScreenTex *tex;
    s32 id;

    switch (gCharaEdit->loadState) {
    case 6:
        if (gCharaEdit->flags & EDIT_MOVED) {
            gCharaEdit->flags ^= EDIT_MOVED;
        }
        gCharaEdit->loadState = 1;
        break;
    case 1:
        id = gCharaEdit->list[0][EDIT_IDX_ROW].id;
        gCharaEdit->loaded = id;
        File_QueueAdd(id + EDIT_FILE_CHARA, gCharaEdit->packed, 1);
        File_QueueStep(1);
        gCharaEdit->loadState = 2;
        break;
    case 2:
        if (File_QueueStep(0)) {
            gCharaEdit->loadState = 3;
        }
        break;
    case 3:
        func_002B24C8(gCharaEdit->packed, gCharaEdit->portrait, 0);
        tex = (ScreenTex *)gCharaEdit->portrait;
        func_00286568(&tex, (u32 *)tex, (u32 *)tex);
        gCharaEdit->picture1[4] = TEX_PICTURE(tex, 0);
        gCharaEdit->flags |= EDIT_PICTURE;
        gCharaEdit->loadState = 4;
        break;
    case 4:
        if (!(gCharaEdit->flags & EDIT_MOVED)) {
            break;
        }
        /* fallthrough */
    case 5:
        gCharaEdit->loadState = 6;
        break;
    }
}

void CharaEdit_ChangeChara(void) {
    if (gCharaEdit->flags & EDIT_PICTURE) {
        gCharaEdit->flags ^= EDIT_PICTURE;
    } else {
        gCharaEdit->loadState = 5;
    }
    gCharaEdit->flags |= EDIT_MOVED;
}

/* Works out the values of the character with its items. */
static inline void CharaEdit_SetValues(void) {
    CharaEdit_CutSlots(0);
    Items_AddParams(gCharaEdit->item, gCharaEdit->param, EDIT_SAVE_CHARA.item, gCharaEdit->value.value,
                    EDIT_VALUE_MAX);
    gCharaEdit->total = Items_SumParams(gCharaEdit->value.value);
    gCharaEdit->unk3234 = EDIT_CHARA_INFO.unk0;
    gCharaEdit->unk3238 = EDIT_CHARA_INFO.unk4;
}

#define LOAD_TEX(part)                                             \
    tex = (ScreenTex *)ARCHIVE_PART(gCharaEdit->archive, part);    \
    func_00286568(&tex, (u32 *)tex, (u32 *)tex)

void CharaEdit_Init(s32 idx) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    gCharaEdit = Mem_Alloc(sizeof(CharaEdit));
    memset(gCharaEdit, 0, sizeof(CharaEdit));
    gCharaEdit->file = ARCHIVE_PART((u32 *)D_003876AC, idx);
    gCharaEdit->archive = func_002B24C8(gCharaEdit->file, NULL, 0);
    LOAD_TEX(18);
    gCharaEdit->tex = tex;
    LOAD_TEX(16);
    gCharaEdit->picture1[2] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture1[3] = TEX_PICTURE(tex, 1);
    LOAD_TEX(12);
    gCharaEdit->picture1[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gCharaEdit->picture1[10] = TEX_PICTURE(tex, 1);
    LOAD_TEX(10);
    gCharaEdit->picture1[16] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture1[18] = TEX_PICTURE(tex, 1);
    LOAD_TEX(11);
    gCharaEdit->picture1[15] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture1[17] = TEX_PICTURE(tex, 0);
    LOAD_TEX(2);
    gCharaEdit->picture1[14] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture1[13] = TEX_PICTURE(tex, 1);
    LOAD_TEX(3);
    gCharaEdit->picture1[19] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gCharaEdit->picture1[20] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gCharaEdit->picture1[21] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture1[24] = TEX_PICTURE(tex, 1);
    LOAD_TEX(6);
    gCharaEdit->picture1[23] = TEX_PICTURE(tex, 0);
    LOAD_TEX(13);
    gCharaEdit->picture1[9] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture3[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gCharaEdit->picture1[22] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture1[25] = TEX_PICTURE(tex, 1);
    LOAD_TEX(20);
    gCharaEdit->picture1[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(19);
    gCharaEdit->picture1[0] = TEX_PICTURE(tex, 0);
    movie = &gCharaEdit->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gCharaEdit->archive, 1), gCharaEdit->picture1);
    Movie_SetRate(movie, 60);
    if ((gGameWork->edit.flags & (GAME_EDIT_ITEM | GAME_EDIT_NO_ITEM)) || gGameWork->unk1C == SCREEN_KIND_37 ||
        gGameWork->unk1C == SCREEN_KIND_29) {
        Movie_GotoLabel(&gCharaEdit->movie[1], "fr_edit_in");
    }
    LOAD_TEX(24);
    gCharaEdit->picture0[0] = TEX_PICTURE(tex, 0);
    gCharaEdit->picture0[2] = TEX_PICTURE(tex, 1);
    gCharaEdit->picture0[1] = TEX_PICTURE(tex, 2);
    gCharaEdit->picture0[3] = TEX_PICTURE(tex, 3);
    movie = &gCharaEdit->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gCharaEdit->archive, 25), gCharaEdit->picture0);
    Movie_SetRate(movie, 60);
    if (gGameWork->unk1C != SCREEN_KIND_37 && gGameWork->unk1C != SCREEN_KIND_29) {
        LOAD_TEX(45);
        gCharaEdit->picture2[2] = TEX_PICTURE(tex, 0);
        gCharaEdit->picture2[0] = TEX_PICTURE(tex, 1);
        LOAD_TEX(43);
        gCharaEdit->picture2[1] = TEX_PICTURE(tex, 0);
        LOAD_TEX(42);
        gCharaEdit->picture2[11] = TEX_PICTURE(tex, 0);
        gCharaEdit->picture2[12] = TEX_PICTURE(tex, 1);
        gCharaEdit->picture2[10] = TEX_PICTURE(tex, 2);
        movie = &gCharaEdit->movie[2];
        Movie_Open(movie, (u8 *)ARCHIVE_PART(gCharaEdit->archive, 44), gCharaEdit->picture2);
        if (!(gGameWork->edit.flags & (GAME_EDIT_ITEM | GAME_EDIT_NO_ITEM))) {
            Movie_SetRate(movie, 60);
        }
    }
    LOAD_TEX(37);
    gCharaEdit->picture3[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(32);
    if (gGameWork->unk1C == SCREEN_KIND_29) {
        gCharaEdit->picture3[10] = NULL;
        gCharaEdit->picture3[9] = TEX_PICTURE(tex, 0);
    } else {
        gCharaEdit->picture3[10] = TEX_PICTURE(tex, 0);
        gCharaEdit->picture3[9] = TEX_PICTURE(tex, 1);
    }
    LOAD_TEX(33);
    gCharaEdit->picture3[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(35);
    gCharaEdit->picture3[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(36);
    gCharaEdit->picture3[6] = TEX_PICTURE(tex, 0);
    LOAD_TEX(34);
    gCharaEdit->picture3[11] = TEX_PICTURE(tex, 0);
    movie = &gCharaEdit->movie[3];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gCharaEdit->archive, 31), gCharaEdit->picture3);
    if (gGameWork->edit.flags & GAME_EDIT_NO_ITEM) {
        Movie_SetRate(movie, 60);
    }
    if (gGameWork->unk1C != SCREEN_KIND_37 && gGameWork->unk1C != SCREEN_KIND_29) {
        gCharaEdit->faces = func_002B24C8(ARCHIVE_PART(gCharaEdit->archive, 41), NULL, 0);
        for (i = 0; i < EDIT_FACES; i++) {
            tex = (ScreenTex *)ARCHIVE_PART(gCharaEdit->faces, i + 1);
            func_00286568(&tex, (u32 *)tex, (u32 *)tex);
        }
    }
    gCharaEdit->list[0] = (CharaEntry *)(ARCHIVE_PART(gCharaEdit->archive, 21) + 1);
    gCharaEdit->num = *ARCHIVE_PART(gCharaEdit->archive, 21);
    CharaList_Build(&gCharaEdit->entryNum, gCharaEdit->entry[0], &gCharaEdit->num, &gCharaEdit->list[0]);
    gCharaEdit->num = gCharaEdit->entryNum;
    gCharaEdit->list[0] = gCharaEdit->entry[0];
    gCharaEdit->list[1] = gCharaEdit->entry[1];
    gCharaEdit->rows = gCharaEdit->num / LIST_COLUMNS;
    gCharaEdit->names = ARCHIVE_PART(gCharaEdit->archive, 22);
    gCharaEdit->forms = ARCHIVE_PART(gCharaEdit->archive, 23);
    gCharaEdit->itemNames = ARCHIVE_PART(gCharaEdit->archive, 38);
    gCharaEdit->unk20 = ARCHIVE_PART(gCharaEdit->archive, 30);
    gCharaEdit->unk3358 = ARCHIVE_PART(gCharaEdit->archive, 17);
    gCharaEdit->fontLevel = (MovieRect *)ARCHIVE_PART(gCharaEdit->archive, 5);
    gCharaEdit->font = (MovieRect *)ARCHIVE_PART(gCharaEdit->archive, 14);
    gCharaEdit->item = (Item *)(ARCHIVE_PART(gCharaEdit->archive, 27) + 1);
    gCharaEdit->param = (ItemParam *)(ARCHIVE_PART(gCharaEdit->archive, 28) + 1);
    gCharaEdit->info = gBattle->files.unk4;
    func_00250BF0(ARCHIVE_PART(gCharaEdit->archive, 29));
    if (gGameWork->unk1C != SCREEN_KIND_29) {
        func_0029BB88(ARCHIVE_PART(gCharaEdit->archive, 26), gCharaEdit->unk20);
    }
    if (gGameWork->unk1C != SCREEN_KIND_37) {
        PassView_Init(ARCHIVE_PART(gCharaEdit->archive, 39));
    }
    gCharaEdit->packed = Mem_Alloc(0x17800);
    gCharaEdit->portrait = Mem_Alloc(0x20560);
    gCharaEdit->loadState = 1;
    if (gGameWork->unk1C == SCREEN_KIND_37) {
        gCharaEdit->column = gGameWork->edit.idx % LIST_COLUMNS;
        gCharaEdit->row = gGameWork->edit.idx / LIST_COLUMNS;
        if (gGameWork->edit.flags & GAME_EDIT_LOGIC) {
            gCharaEdit->menuNum = 2;
        } else {
            gCharaEdit->menuNum = 1;
        }
    } else if (gGameWork->unk1C == SCREEN_KIND_29) {
        gCharaEdit->column = gGameWork->edit.idx % LIST_COLUMNS;
        gCharaEdit->row = gGameWork->edit.idx / LIST_COLUMNS;
        gCharaEdit->menuNum = 3;
    } else {
        if (!CharaList_IsChara(gCharaEdit->list[0], gGameWork->unk390[0])) {
            gGameWork->unk390[0] = 0;
        }
        gCharaEdit->column = gGameWork->unk390[0] % LIST_COLUMNS;
        gCharaEdit->row = gGameWork->unk390[0] / LIST_COLUMNS;
        gGameWork->unk3B8[0] = 0;
        gGameWork->unk408[0] = 0;
        gGameWork->unk430[0] = 0;
        CharaEdit_SetFaces(0);
        gCharaEdit->menuNum = 3;
    }
    CharaEdit_SetValues();
    if (gGameWork->edit.flags & (GAME_EDIT_ITEM | GAME_EDIT_NO_ITEM)) {
        gCharaEdit->slot = gGameWork->edit.slot;
        if (gGameWork->edit.flags & GAME_EDIT_ITEM) {
            memcpy(&gCharaEdit->newSlot, CharaEdit_GetSave()->chara[EDIT_IDX_ROW].item, sizeof(EditSlots));
            gCharaEdit->newSlot.slot[gCharaEdit->slot].id = gGameWork->edit.item;
            gCharaEdit->newSlot.slot[gCharaEdit->slot].exp = 0;
            CharaEdit_CutSlots(1);
            Items_AddParams(gCharaEdit->item, gCharaEdit->param, gCharaEdit->newSlot.slot,
                            gCharaEdit->valueNew.value, EDIT_VALUE_MAX);
            CharaEdit_Compare();
            gCharaEdit->mode = EDIT_NEW_ITEM;
        } else {
            gCharaEdit->mode = EDIT_ITEMS;
        }
    } else if (gGameWork->unk1C == SCREEN_KIND_37) {
        gCharaEdit->mode = EDIT_MENU;
    } else if (gGameWork->unk1C == SCREEN_KIND_29) {
        gCharaEdit->mode = EDIT_VIEW_MENU;
    }
    gGameWork->edit.flags &= ~GAME_EDIT_ITEM;
    gGameWork->edit.flags &= ~GAME_EDIT_NO_ITEM;
}

#define EDIT_SKIPS_MOVIE(i) \
    ((gGameWork->unk1C == SCREEN_KIND_37 || gGameWork->unk1C == SCREEN_KIND_29) && (i) == 2)

void CharaEdit_Term(void) {
    s32 i;

    if (gGameWork->unk1C != SCREEN_KIND_37) {
        PassView_Term();
    }
    if (gGameWork->unk1C != SCREEN_KIND_29) {
        func_0029BD28();
    }
    func_00250D90();
    for (i = 0; i < EDIT_MOVIES; i++) {
        if (EDIT_SKIPS_MOVIE(i)) {
            continue;
        }
        Movie_Close(&gCharaEdit->movie[i]);
    }
    Mem_Free(gCharaEdit->faces);
    Mem_Free(gCharaEdit->packed);
    Mem_Free(gCharaEdit->portrait);
    Mem_Free(gCharaEdit->archive);
    Mem_Free(gCharaEdit);
}

void CharaEdit_Draw(void) {
    Movie *movie;
    MovieRef ref;
    MovieRect rect;
    s32 i;
    s32 j;
    s32 id;

    func_00277E70(gCharaEdit->tex, 0, 0x80);
    movie = &gCharaEdit->movie[1];
    if (gCharaEdit->flags & EDIT_PICTURE) {
        gCharaEdit->alpha += 0.075f;
        if (gCharaEdit->alpha >= 1.0f) {
            gCharaEdit->alpha = 1.0f;
        }
    } else {
        gCharaEdit->alpha = 0.0f;
    }
    Movie_FindClip(movie, "mc_single_chara_l", &ref);
    Movie_SetClipAlpha(movie, &ref, gCharaEdit->alpha);
    if (gGameWork->unk1C != SCREEN_KIND_29) {
        id = gCharaEdit->list[EDIT_SIDE][EDIT_IDX_ROW].id;
    } else {
        id = CHARA_84;
    }
    Movie_FindClip(movie, "mc_name_text_r", &ref);
    ScreenText_DrawFit225(movie, &ref, 0, 0, gCharaEdit->names, id, 2);
    Movie_FindClip(movie, "mc_form_text_r", &ref);
    ScreenText_DrawFit212(movie, &ref, 0, 0, gCharaEdit->forms, id, 2);
    Movie_FindClip(movie, "mc_name_plate_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    rect.top = 0x20;
    rect.bottom = 0x40;
    rect.left = 0;
    rect.right = 0x100;
    Movie_FindClip(movie, "mc_parameter_text_ki", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        char name[3][64] = { "mc_edit_menu_text_off_set", "mc_edit_menu_text_off_logic",
                             "mc_edit_menu_text_off_password" };

        for (i = 0; i < 3; i++) {
            rect.top = i * 32;
            rect.bottom = i * 32 + 32;
            rect.left = 0;
            rect.right = 0x100;
            Movie_FindClip(movie, name[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (gGameWork->unk1C == SCREEN_KIND_37 && i >= gCharaEdit->menuNum) {
                Movie_SetClipBright(movie, &ref, 0.4f);
            }
            if (i == gCharaEdit->menu) {
                MovieRef cursor;

                Movie_FindClip(movie, "mc_edit_menu_text_oncursor", &cursor);
                Movie_SetClipAlpha(movie, &cursor, Movie_GetClipAlpha(movie, &ref));
            }
        }
    }
    Movie_FindClip(movie, "mc_edit_menu_text_oncursor", &ref);
    Movie_SetClipPos(movie, &ref, 0, gCharaEdit->menu * 42);
    Movie_SetClipClut(movie, &ref, 1);
    if (gCharaEdit->mode == EDIT_MENU || gCharaEdit->mode == EDIT_VIEW_MENU) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
    }
    rect.top = gCharaEdit->menu * 32;
    rect.left = 0;
    rect.right = 0x100;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_edit_menu_text_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        char name[3][64] = { "mc_dammy_logic_text_balance", "mc_dammy_logic_text_powerful",
                             "mc_dammy_logic_text_technical" };

        for (i = 0; i < 3; i++) {
            rect.top = i * 32;
            rect.bottom = i * 32 + 32;
            rect.left = 0;
            rect.right = 0x100;
            Movie_FindClip(movie, name[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (i == gCharaEdit->logic) {
                MovieRef cursor;

                Movie_FindClip(movie, "mc_logic_on", &cursor);
                Movie_SetClipAlpha(movie, &cursor, Movie_GetClipAlpha(movie, &ref));
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    Movie_FindClip(movie, "mc_logic_on", &ref);
    Movie_SetClipPos(movie, &ref, 0, gCharaEdit->logic * 36);
    rect.top = gCharaEdit->logic * 32;
    rect.left = 0;
    rect.right = 0x100;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_dammy_logic_text_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        {
            char name[EDIT_MARKS][64] = { "mc_levele_up_mark_health",       "mc_levele_up_mark_ki",
                                          "mc_levele_up_mark_attack",       "mc_levele_up_mark_def",
                                          "mc_levele_up_mark_speed",        "mc_levele_up_mark_bl1",
                                          "mc_levele_up_mark_bl2",          "mc_levele_up_mark_ub",
                                          "mc_levele_up_mark_health_point", "mc_levele_up_mark_ki_point",
                                          "mc_levele_up_mark_lv" };

            for (i = 0; i < EDIT_MARKS; i++) {
                Movie_FindClip(movie, name[i], &ref);
                if (gCharaEdit->change[i] == CHANGE_MORE) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    rect.top = 0;
                    rect.bottom = 0x20;
                    rect.left = 0;
                    rect.right = 0x20;
                    Movie_StepClipRect(movie, &ref, &gCharaEdit->markTime[i], &gCharaEdit->markCell[i], &rect, 2, 2, 3);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                }
            }
        }
        {
            char name[EDIT_MARKS][64] = { "mc_levele_down_mark_health",       "mc_levele_down_mark_ki",
                                          "mc_levele_down_mark_attack",       "mc_levele_down_mark_def",
                                          "mc_levele_down_mark_speed",        "mc_levele_down_mark_bl1",
                                          "mc_levele_down_mark_bl2",          "mc_levele_down_mark_ub",
                                          "mc_levele_down_mark_health_point", "mc_levele_down_mark_ki_point",
                                          "mc_levele_down_mark_lv" };

            for (i = 0; i < EDIT_MARKS; i++) {
                Movie_FindClip(movie, name[i], &ref);
                if (gCharaEdit->change[i] == CHANGE_LESS) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    rect.top = 0;
                    rect.bottom = 0x20;
                    rect.left = 0;
                    rect.right = 0x20;
                    Movie_StepClipRect(movie, &ref, &gCharaEdit->markTime[i], &gCharaEdit->markCell[i], &rect, 2, 2, 3);
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                }
            }
        }
    }
    {
        u8 digit[8];
        char name[32];
        MovieRef number[3];

        for (i = 0; i < 3; i++) {
            func_00325830(name, "mc_level_%d", 2 - i);
            Movie_FindClip(movie, name, &number[i]);
            if (gCharaEdit->change[EDIT_MARK_LEVEL] != CHANGE_NONE) {
                Movie_SetClipClut(movie, &number[i], gCharaEdit->change[EDIT_MARK_LEVEL] - 1);
            } else {
                Movie_SetClipClut(movie, &number[i], 0);
            }
        }
        Digits_SetZeros(digit, gCharaEdit->total, 3, 1);
        Digits_Draw(movie, number, 0, 0, gCharaEdit->fontLevel, digit);
    }
    {
        char name[EDIT_VALUES][2][64] = {
            { "mc_mini_numer_health0", "mc_mini_numer_health1" }, { "mc_mini_numer_ki0", "mc_mini_numer_ki1" },
            { "mc_mini_numer_attack0", "mc_mini_numer_attack1" }, { "mc_mini_numer_def0", "mc_mini_numer_def1" },
            { "mc_mini_numer_speed0", "mc_mini_numer_speed1" },   { "mc_mini_numer_bl1_0", "mc_mini_numer_bl1_1" },
            { "mc_mini_numer_bl2_0", "mc_mini_numer_bl2_1" },     { "mc_mini_numer_ub_0", "mc_mini_numer_ub_1" },
        };
        MovieRef number[2];
        u8 digit[8];

        for (i = 0; i < EDIT_VALUES; i++) {
            for (j = 0; j < 2; j++) {
                Movie_FindClip(movie, name[i][j], &number[j]);
            }
            Digits_SetZeros(digit, gCharaEdit->value.value[i], 2, 1);
            Digits_Draw(movie, number, 0, 0, gCharaEdit->font, digit);
        }
    }
    {
        MovieRef number[2];
        u8 digit[8];
        char name[EDIT_VALUES][2][64] = {
            { "mc_mini_numer_health2", "mc_mini_numer_health3" }, { "mc_mini_numer_ki2", "mc_mini_numer_ki3" },
            { "mc_mini_numer_attack2", "mc_mini_numer_attack3" }, { "mc_mini_numer_def2", "mc_mini_numer_def3" },
            { "mc_mini_numer_speed2", "mc_mini_numer_speed3" },   { "mc_mini_numer_bl1_2", "mc_mini_numer_bl1_3" },
            { "mc_mini_numer_bl2_2", "mc_mini_numer_bl2_3" },     { "mc_mini_numer_ub_2", "mc_mini_numer_ub_3" },
        };

        for (i = 0; i < EDIT_VALUES; i++) {
            for (j = 0; j < 2; j++) {
                Movie_FindClip(movie, name[i][j], &number[j]);
                if (gCharaEdit->change[i] != CHANGE_NONE) {
                    Movie_SetClipClut(movie, &number[j], gCharaEdit->change[i] - 1);
                } else {
                    Movie_SetClipClut(movie, &number[j], 0);
                }
            }
            if (gCharaEdit->change[i] == CHANGE_NONE) {
                digit[0] = DIGIT_BLANK;
                digit[1] = DIGIT_BLANK;
                digit[2] = DIGIT_END;
                Digits_Draw(movie, number, 0, 0, gCharaEdit->font, digit);
            } else {
                Digits_SetZeros(digit, gCharaEdit->valueNew.value[i], 2, 1);
                Digits_Draw(movie, number, 0, 0, gCharaEdit->font, digit);
            }
        }
    }
    if (gGameWork->unk1C != SCREEN_KIND_37 && gGameWork->unk1C != SCREEN_KIND_29) {
        movie = &gCharaEdit->movie[2];
        Movie_SetPos(movie, 0, 0x18);
        Movie_FindClip(movie, "mc_chara_cursor", &ref);
        Movie_SetClipPos(movie, &ref, gCharaEdit->column * 60, 0);
        if (gCharaEdit->flags & EDIT_NO_CURSOR) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
        Movie_FindClip(movie, "mc_lr_buttonanime", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        Movie_FindClip(movie, "mc_chara_select_yazirushi_anime", &ref);
        if (gCharaEdit->rows >= 2 && !(gCharaEdit->flags & EDIT_NO_CURSOR)) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
        if (gCharaEdit->rows >= 2) {
            rect.top = 0x20;
            rect.bottom = 0x40;
            rect.left = 0;
            rect.right = 0x20;
            Movie_FindClip(movie, "mc_chara_select_yazurushi_down", &ref);
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    movie = &gCharaEdit->movie[3];
    Movie_FindClip(movie, "mc_cursor", &ref);
    Movie_SetClipPos(movie, &ref, 0, gCharaEdit->slot * 36);
    for (i = 0; i < 2; i++) {
        Movie_FindClip(movie, i ? "mc_button_icon_box" : "mc_button_icon_takeoff", &ref);
        Movie_SetClipPos(movie, &ref, 0, 6);
    }
    for (i = 0; i < EDIT_SLOTS; i++) {
        char name[64];

        func_00325830(name, "mc_item_plate%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (i == gCharaEdit->slot) {
            Movie_SetClipClut(movie, &ref, 1);
        } else if (i < gCharaEdit->slotNumBase) {
            Movie_SetClipClut(movie, &ref, 0);
        } else if (i < gCharaEdit->slotNum[0]) {
            Movie_SetClipClut(movie, &ref, 3);
        } else {
            Movie_SetClipClut(movie, &ref, 2);
        }
    }
    for (i = 0; i < EDIT_SLOTS; i++) {
        char name[32];

        func_00325830(name, "mc_new%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < EDIT_SLOTS; i++) {
        char name[32];

        func_00325830(name, "mc_potara_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (EDIT_SAVE_CHARA.item[i].id != 0 && i < gCharaEdit->slotNum[0]) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            rect.top = 0;
            rect.bottom = 0x40;
            rect.left = gCharaEdit->item[EDIT_SAVE_CHARA.item[i].id - 1].icon * 64;
            rect.right = rect.left + 0x40;
            Movie_SetClipRect(movie, &ref, &rect);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    {
        char format[4][32] = { "mc_mini_numer_%d_x", "mc_mini_numer_%d_3", "mc_mini_numer_%d_2",
                               "mc_mini_numer_%d_1" };
        char name[4][32];
        MovieRef number[4];
        u8 digit[8];

        for (i = 0; i < EDIT_SLOTS; i++) {
            for (j = 0; j < 4; j++) {
                func_00325830(name[j], format[j], i + 1);
                Movie_FindClip(movie, name[j], &number[j]);
            }
            if (EDIT_SAVE_CHARA.item[i].id != 0 && i < gCharaEdit->slotNum[0]) {
                if (gCharaEdit->item[EDIT_SAVE_CHARA.item[i].id - 1].flags & ITEM_GROWS) {
                    digit[0] = DIGIT_BLANK;
                    Digits_SetZeros(&digit[1], EDIT_SAVE_CHARA.item[i].exp, 3, 1);
                    Digits_Draw(movie, number, -7, 0, gCharaEdit->font, digit);
                } else {
                    digit[0] = DIGIT_BLANK;
                    digit[1] = DIGIT_DASH;
                    digit[2] = DIGIT_DASH;
                    digit[3] = DIGIT_DASH;
                    digit[4] = DIGIT_END;
                    Digits_Draw(movie, number, -7, 0, gCharaEdit->font, digit);
                }
            } else {
                digit[0] = DIGIT_BLANK;
                digit[1] = DIGIT_DASH;
                digit[2] = DIGIT_DASH;
                digit[3] = DIGIT_DASH;
                digit[4] = DIGIT_END;
                Digits_Draw(movie, number, -7, 0, gCharaEdit->font, digit);
            }
        }
    }
    for (i = 0; i < EDIT_SLOTS; i++) {
        char name[32];

        if (EDIT_SAVE_CHARA.item[i].id != 0 && i < gCharaEdit->slotNum[0]) {
            func_00325830(name, "mc_dummy_text_%d", i + 1);
            Movie_FindClip(movie, name, &ref);
            ScreenText_DrawFit(movie, &ref, 2, 0, gCharaEdit->itemNames, EDIT_SAVE_CHARA.item[i].id, 0, 0x160);
        }
    }
    for (i = 0; i < EDIT_MOVIES; i++) {
        if (EDIT_SKIPS_MOVIE(i)) {
            continue;
        }
        Movie_Draw(&gCharaEdit->movie[i]);
    }
}

void CharaEdit_Update(void) {
    CharaEdit_SetValues();
}

void CharaEdit_Step(void) {
    s32 i;

    for (i = 0; i < EDIT_MOVIES; i++) {
        if (EDIT_SKIPS_MOVIE(i)) {
            continue;
        }
        Movie_Step(&gCharaEdit->movie[i]);
    }
    func_002510E0();
    if (gGameWork->unk1C != SCREEN_KIND_37) {
        PassView_Step();
    }
}

void CharaEdit_FadeOut(void) {
    ScreenFade_Out(0, 0, 0);
}

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_NO 7
#define SE_TURN 8
#define EDIT_SOUND(a, se) func_00297FE0(a, se, 0x40, 0x40, 1)

#define PAD_L 0x80
#define PAD_R 0x20
#define PAD_UP 0x10
#define PAD_DOWN 0x40
#define PAD_CROSS 0x4000
#define PAD_CIRCLE 0x2000
#define PAD_SQUARE 0x8000
#define PAD_TRIANGLE 0x1000

void CharaEdit_Control(s32 *isEnd) {
    if (!Movie_TakesPad(&gCharaEdit->movie[1])) {
        return;
    }
    switch (gCharaEdit->mode) {
    case EDIT_CHARA:
        if (gPad[0].repeat & PAD_L) {
            CharaEdit_ChangeChara();
            CharaList_MoveLeft(gCharaEdit->list[0], &gCharaEdit->column, gCharaEdit->row);
            CharaEdit_Update();
            EDIT_SOUND(0, SE_TURN);
        } else if (gPad[0].repeat & PAD_R) {
            CharaEdit_ChangeChara();
            CharaList_MoveRight(gCharaEdit->list[0], &gCharaEdit->column, gCharaEdit->row);
            CharaEdit_Update();
            EDIT_SOUND(0, SE_TURN);
        } else if (gPad[0].repeat & PAD_UP) {
            CharaEdit_ChangeChara();
            CharaList_MoveUp(gCharaEdit->list[0], &gCharaEdit->column, &gCharaEdit->row, gCharaEdit->rows);
            CharaEdit_SetFaces(0);
            Movie_GotoLabel(&gCharaEdit->movie[2], "fr_reel_up");
            CharaEdit_Update();
            EDIT_SOUND(1, SE_BACK);
        } else if (gPad[0].repeat & PAD_DOWN) {
            CharaEdit_ChangeChara();
            CharaList_MoveDown(gCharaEdit->list[0], &gCharaEdit->column, &gCharaEdit->row, gCharaEdit->rows);
            CharaEdit_SetFaces(0);
            Movie_GotoLabel(&gCharaEdit->movie[2], "fr_reel_down");
            CharaEdit_Update();
            EDIT_SOUND(1, SE_BACK);
        } else if (gPad[0].pressed & PAD_CROSS) {
            Movie_GotoLabel(&gCharaEdit->movie[1], "fr_edit_in");
            Movie_GotoLabel(&gCharaEdit->movie[2], "fr_out");
            gCharaEdit->mode = EDIT_MENU;
            EDIT_SOUND(0, SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            if (gCharaEdit->loadState == 4) {
                CharaEdit_FadeOut();
                *isEnd = 0;
                EDIT_SOUND(0, SE_BACK);
            }
        }
        break;
    case EDIT_MENU:
        if (gPad[EDIT_PAD].repeat & PAD_UP) {
            if (gCharaEdit->menuNum >= 2) {
                gCharaEdit->menu--;
                if (gCharaEdit->menu < 0) {
                    gCharaEdit->menu = gCharaEdit->menuNum - 1;
                }
                EDIT_SOUND(0, SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].repeat & PAD_DOWN) {
            if (gCharaEdit->menuNum >= 2) {
                gCharaEdit->menu++;
                if (gCharaEdit->menu > gCharaEdit->menuNum - 1) {
                    gCharaEdit->menu = 0;
                }
                EDIT_SOUND(0, SE_MOVE);
            }
        } else if (gPad[EDIT_PAD].pressed & PAD_CROSS) {
            switch (gCharaEdit->menu) {
            case 0:
                Movie_SetRate(&gCharaEdit->movie[3], 60);
                Movie_Reset(&gCharaEdit->movie[3]);
                gCharaEdit->slot = 0;
                gCharaEdit->mode = EDIT_ITEMS;
                break;
            case 1:
                Movie_GotoLabel(&gCharaEdit->movie[1], "fr_logic_in");
                gCharaEdit->logic = EDIT_SAVE_CHARA.unk1E;
                gCharaEdit->mode = EDIT_LOGIC;
                break;
            case 2:
                if (gGameWork->unk1C != SCREEN_KIND_37) {
                    PassView_Open();
                    PassView_SetChara(EDIT_IDX, gCharaEdit->list[0][EDIT_IDX].id);
                    gCharaEdit->mode = EDIT_PASSWORD;
                }
                break;
            }
            EDIT_SOUND(0, SE_OK);
        } else if (gPad[EDIT_PAD].pressed & PAD_TRIANGLE) {
            if (gGameWork->unk1C == SCREEN_KIND_37) {
                if (gCharaEdit->flags & EDIT_PICTURE) {
                    CharaEdit_FadeOut();
                    *isEnd = 0;
                    EDIT_SOUND(0, SE_BACK);
                }
            } else {
                Movie_GotoLabel(&gCharaEdit->movie[1], "fr_edit_out");
                Movie_SetRate(&gCharaEdit->movie[2], 60);
                Movie_Reset(&gCharaEdit->movie[2]);
                gCharaEdit->mode = EDIT_CHARA;
                EDIT_SOUND(0, SE_BACK);
            }
        }
        break;
    case EDIT_LOGIC:
        if (gPad[EDIT_PAD].repeat & PAD_UP) {
            gCharaEdit->logic--;
            if (gCharaEdit->logic < 0) {
                gCharaEdit->logic = 2;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[EDIT_PAD].repeat & PAD_DOWN) {
            gCharaEdit->logic++;
            if (gCharaEdit->logic > 2) {
                gCharaEdit->logic = 0;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[EDIT_PAD].pressed & PAD_CROSS) {
            Movie_GotoLabel(&gCharaEdit->movie[1], "fr_logic_out");
            EDIT_SAVE_CHARA.unk1E = gCharaEdit->logic;
            gCharaEdit->mode = EDIT_MENU;
            EDIT_SOUND(0, SE_OK);
        } else if (gPad[EDIT_PAD].pressed & PAD_TRIANGLE) {
            Movie_GotoLabel(&gCharaEdit->movie[1], "fr_logic_out");
            gCharaEdit->logic = EDIT_SAVE_CHARA.unk1E;
            gCharaEdit->mode = EDIT_MENU;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_ITEMS:
        if (gPad[EDIT_PAD].repeat & PAD_UP) {
            gCharaEdit->slot--;
            if (gCharaEdit->slot < 0) {
                gCharaEdit->slot = gCharaEdit->slotNum[0] - 1;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[EDIT_PAD].repeat & PAD_DOWN) {
            gCharaEdit->slot++;
            if (gCharaEdit->slot > gCharaEdit->slotNum[0] - 1) {
                gCharaEdit->slot = 0;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[EDIT_PAD].pressed & PAD_CIRCLE) {
            if (EDIT_SLOT.id != 0) {
                memcpy(&gCharaEdit->newSlot, CharaEdit_GetSave()->chara[EDIT_IDX_ROW].item, sizeof(EditSlots));
                gCharaEdit->newSlot.slot[gCharaEdit->slot].id = 0;
                gCharaEdit->newSlot.slot[gCharaEdit->slot].exp = 0;
                CharaEdit_CutSlots(1);
                if (gCharaEdit->slotNum[1] < gCharaEdit->slotNum[0]) {
                    gCharaEdit->ask = 1;
                    gCharaEdit->question = 3;
                } else if (gCharaEdit->item[EDIT_SLOT.id - 1].flags & ITEM_GROWS) {
                    gCharaEdit->ask = 1;
                    gCharaEdit->question = 1;
                } else {
                    CharaEdit_RemoveItem();
                    CharaEdit_Update();
                }
                EDIT_SOUND(0, SE_OK);
            } else {
                EDIT_SOUND(0, SE_NO);
            }
        } else if (gPad[EDIT_PAD].pressed & PAD_SQUARE) {
            if (EDIT_SLOT.id != 0) {
                func_00251030(60);
                gCharaEdit->mode = EDIT_ITEM_TEXT;
                EDIT_SOUND(0, SE_OK);
            } else {
                EDIT_SOUND(0, SE_NO);
            }
        } else if (gPad[EDIT_PAD].pressed & PAD_CROSS) {
            gCharaEdit->flags |= EDIT_NO_CURSOR;
            gCharaEdit->flags |= EDIT_LEAVE;
            gCharaEdit->time = 15;
            EDIT_SOUND(0, SE_OK);
        } else if (gPad[EDIT_PAD].pressed & PAD_TRIANGLE) {
            Movie_GotoLabel(&gCharaEdit->movie[3], "fr_out");
            gCharaEdit->mode = EDIT_MENU;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_PASSWORD:
        if (gPad[EDIT_PAD].pressed & (PAD_CROSS | PAD_TRIANGLE)) {
            PassView_Close();
            gCharaEdit->mode = EDIT_MENU;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_ITEM_TEXT:
        if (gPad[EDIT_PAD].pressed & (PAD_SQUARE | PAD_TRIANGLE)) {
            func_00251088();
            gCharaEdit->mode = EDIT_ITEMS;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_NEW_ITEM:
        if (gPad[EDIT_PAD].pressed & PAD_CROSS) {
            if (EDIT_SLOT.id != 0) {
                if (gCharaEdit->slotNum[1] < gCharaEdit->slotNum[0]) {
                    gCharaEdit->ask = 5;
                    gCharaEdit->question = 4;
                } else if (gCharaEdit->item[EDIT_SLOT.id - 1].flags & ITEM_GROWS) {
                    gCharaEdit->ask = 5;
                    gCharaEdit->question = 2;
                } else {
                    CharaEdit_TakeNew();
                    gCharaEdit->mode = EDIT_ITEMS;
                }
                Movie_SetRate(&gCharaEdit->movie[3], 60);
                Movie_Reset(&gCharaEdit->movie[3]);
            } else {
                CharaEdit_TakeNew();
                gCharaEdit->mode = EDIT_ITEMS;
                Movie_SetRate(&gCharaEdit->movie[3], 60);
                Movie_Reset(&gCharaEdit->movie[3]);
            }
            EDIT_SOUND(0, SE_OK);
        } else if (gPad[EDIT_PAD].pressed & PAD_TRIANGLE) {
            gCharaEdit->flags |= EDIT_NO_CURSOR;
            gCharaEdit->flags |= EDIT_LEAVE;
            gCharaEdit->time = 15;
            gGameWork->edit.flags |= GAME_EDIT_CANCEL;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_VIEW_MENU:
        if (gPad[0].repeat & PAD_UP) {
            gCharaEdit->menu--;
            if (gCharaEdit->menu < 0) {
                gCharaEdit->menu = gCharaEdit->menuNum - 1;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            gCharaEdit->menu++;
            if (gCharaEdit->menu > gCharaEdit->menuNum - 1) {
                gCharaEdit->menu = 0;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            switch (gCharaEdit->menu) {
            case 0:
                Movie_SetRate(&gCharaEdit->movie[3], 60);
                Movie_Reset(&gCharaEdit->movie[3]);
                gCharaEdit->slot = 0;
                gCharaEdit->mode = EDIT_VIEW_ITEMS;
                break;
            case 1:
                Movie_GotoLabel(&gCharaEdit->movie[1], "fr_logic_in");
                gCharaEdit->logic = EDIT_SAVE_CHARA.unk1E;
                gCharaEdit->mode = EDIT_VIEW_LOGIC;
                break;
            case 2:
                PassView_Open();
                PassView_SetChara(EDIT_IDX, gCharaEdit->list[0][EDIT_IDX].id);
                gCharaEdit->mode = EDIT_VIEW_PASSWORD;
                break;
            }
            EDIT_SOUND(0, SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            if (gCharaEdit->flags & EDIT_PICTURE) {
                CharaEdit_FadeOut();
                *isEnd = 0;
                EDIT_SOUND(0, SE_BACK);
            }
        }
        break;
    case EDIT_VIEW_ITEMS:
        if (gPad[0].repeat & PAD_UP) {
            gCharaEdit->slot--;
            if (gCharaEdit->slot < 0) {
                gCharaEdit->slot = gCharaEdit->slotNum[0] - 1;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            gCharaEdit->slot++;
            if (gCharaEdit->slot > gCharaEdit->slotNum[0] - 1) {
                gCharaEdit->slot = 0;
            }
            EDIT_SOUND(0, SE_MOVE);
        } else if (gPad[0].pressed & PAD_SQUARE) {
            if (EDIT_SLOT.id != 0) {
                func_00251030(60);
                gCharaEdit->mode = EDIT_VIEW_ITEM_TEXT;
                EDIT_SOUND(0, SE_OK);
            } else {
                EDIT_SOUND(0, SE_NO);
            }
        } else if (gPad[0].pressed & (PAD_CROSS | PAD_TRIANGLE)) {
            Movie_GotoLabel(&gCharaEdit->movie[3], "fr_out");
            gCharaEdit->mode = EDIT_VIEW_MENU;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_VIEW_LOGIC:
        if (gPad[0].pressed & (PAD_CROSS | PAD_TRIANGLE)) {
            Movie_GotoLabel(&gCharaEdit->movie[1], "fr_logic_out");
            gCharaEdit->mode = EDIT_VIEW_MENU;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_VIEW_PASSWORD:
        if (gPad[0].pressed & (PAD_CROSS | PAD_TRIANGLE)) {
            PassView_Close();
            gCharaEdit->mode = EDIT_VIEW_MENU;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    case EDIT_VIEW_ITEM_TEXT:
        if (gPad[0].pressed & (PAD_SQUARE | PAD_TRIANGLE)) {
            func_00251088();
            gCharaEdit->mode = EDIT_VIEW_ITEMS;
            EDIT_SOUND(0, SE_BACK);
        }
        break;
    }
}

void CharaEdit_Ask(void) {
    if (gCharaEdit->ask == 0) {
        return;
    }
    switch (gCharaEdit->ask) {
    case 1:
        func_0029C550(0);
        func_0029C820(1);
        gCharaEdit->ask = 2;
        /* fallthrough */
    case 2:
        func_0029C7C0(1);
        if (gCharaEdit->answer > 0) {
            gCharaEdit->ask = 3;
            gCharaEdit->answer = 0;
            func_0029C550(1);
        } else if (gCharaEdit->answer < 0) {
            gCharaEdit->ask = 4;
            gCharaEdit->answer = 0;
            func_0029C550(1);
        } else {
            gCharaEdit->answer = func_0029C640(0);
        }
        break;
    case 3:
        func_0029C640(0);
        if (func_0029C830()) {
            CharaEdit_RemoveItem();
            CharaEdit_Update();
            gCharaEdit->ask = 0;
        }
        break;
    case 4:
        func_0029C640(0);
        if (func_0029C830()) {
            gCharaEdit->ask = 0;
        }
        break;
    case 5:
        func_0029C550(0);
        func_0029C820(1);
        gCharaEdit->ask = 6;
        /* fallthrough */
    case 6:
        func_0029C7C0(1);
        if (gCharaEdit->answer > 0) {
            gCharaEdit->ask = 7;
            gCharaEdit->answer = 0;
            func_0029C550(1);
        } else if (gCharaEdit->answer < 0) {
            gCharaEdit->ask = 8;
            gCharaEdit->answer = 0;
            func_0029C550(1);
        } else {
            gCharaEdit->answer = func_0029C640(0);
        }
        break;
    case 7:
        func_0029C640(0);
        if (func_0029C830()) {
            CharaEdit_TakeNew();
            gCharaEdit->mode = EDIT_ITEMS;
            gCharaEdit->ask = 0;
        }
        break;
    case 8:
        func_0029C640(0);
        if (func_0029C830()) {
            gCharaEdit->flags |= EDIT_NO_CURSOR;
            gCharaEdit->flags |= EDIT_LEAVE;
            gCharaEdit->time = 15;
            gGameWork->edit.flags |= GAME_EDIT_CANCEL;
            gCharaEdit->ask = 0;
        }
        break;
    }
    func_0029C7D0(gGameWork->edit.flags & GAME_EDIT_PAD_2);
    func_0029C800(gCharaEdit->question);
    func_0029C1E8(1);
}

/* 0: the player goes back; else an item is to be chosen for the place gGameWork->edit.slot. */
s32 CharaEdit_Run(s32 idx) {
    s32 isItem = 1;

    CharaEdit_Init(idx);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        CharaEdit_Load();
        func_0028B090();
        func_0028BDA0();
        func_00297978();
        ScreenFade_Update();
        CharaEdit_Step();
        CharaEdit_Draw();
        func_002A0800();
        func_00250DC0(EDIT_SLOT.id - 1);
        if (gGameWork->unk1C != SCREEN_KIND_37) {
            PassView_Draw();
        }
        if (gGameWork->unk1C != SCREEN_KIND_29) {
            CharaEdit_Ask();
        }
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            if (gCharaEdit->loadState != 4) {
                continue;
            }
            break;
        } else if (gCharaEdit->flags & EDIT_LEAVE) {
            if (gCharaEdit->time-- == 0) {
                CharaEdit_FadeOut();
                if (gGameWork->unk1C != SCREEN_KIND_37 && gGameWork->unk1C != SCREEN_KIND_29) {
                    gGameWork->unk390[0] = EDIT_IDX;
                }
            }
        } else if (gCharaEdit->ask == 0) {
            CharaEdit_Control(&isItem);
        }
    }
    if (isItem) {
        gGameWork->edit.idx = EDIT_IDX;
        gGameWork->edit.slot = gCharaEdit->slot;
        gGameWork->edit.chara = gCharaEdit->list[EDIT_SIDE][EDIT_IDX_ROW].id;
    }
    CharaEdit_Term();
    func_0028B218();
    return isItem;
}
