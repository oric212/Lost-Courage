#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_work.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "menu/duel_single.h"
#include "menu/menu_files.h"
#include "screen/chara_edit.h"
#include "screen/item_list.h"
#include "screen/screen_list.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/mc.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

char *strcpy(char *dst, const char *src);

/*
 * The choice of one character for each side, for a duel and for the training. In a duel of two players each has a list
 * and a controller, and the second player's list comes from the memory card in the second slot.
 */

#define SIDES 2
#define ANIMS 6
#define FACES 134
#define TEAM_MAX 5 /* gGameWork has places for that many */
#define TYPES 3
#define COLORS 6
#define COLOR_COLUMNS 3
#define FILE_CHARA 0x56B
#define PACKED_SIZE 0x17800
#define PORTRAIT_SIZE 0x20560
#define OWN_CHARAS 74 /* from here on: characters that the player has set up */
#define CHARA_RANDOM 130
#define LEAVE_TIME 15
#define STEP_TRAINING 0x3F /* value of gGameWork->unk1C: called by the training */
#define CARD 1 /* the second slot */
#define CARD_PS2 2
#define CARD_TIME 120
#define PIC_FACE 3
#define PIC_FACE_OLD 13
#define SAVE_SIZE 0x4000

/* The kinds of one character, in the order of their names in the movie. */
#define TYPE_NORMAL 0
#define TYPE_CUSTOM 1
#define TYPE_EDIT 2 /* opens the character edit screen */

typedef struct {
    SaveChara chara[84];
} SaveCharas; /* 0xB28 */

typedef struct {
    SaveSkill skill[579];
} SaveSkills; /* 0x90C */

/* The whole save data; the two parts in the middle are kept over a battle. */
typedef struct {
    u8 unk0[0x1094];
    s32 unk1094[2];
    u8 unk109C[0x36C];
    SaveCharas charas; /* 0x1408 */
    SaveSkills skills; /* 0x1F30 */
    s32 zeni;
    u8 unk2840[0x17C0];
} SaveBlock; /* 0x4000 */

typedef struct {
    void *file;
    u32 *archive;
    void *packed[SIDES]; /* 8: the pictures of the characters, as they are loaded */
    u32 *portrait[SIDES]; /* 0x10 */
    u32 *faces;
    u32 *names;
    u32 *forms; /* 0x20 */
    u32 *texts;
    Movie movie[ANIMS]; /* 0x28: behind, in front, the lists of both sides, their menus */
    PictureTex *back; /* 0x118 */
    MoviePic *picture[10]; /* 0x11C: the characters are the second and the third */
    MoviePic *typePicture[6]; /* 0x144 */
    MoviePic *backPicture[4]; /* 0x15C */
    MoviePic *linePicture[SIDES][20]; /* 0x16C: from PIC_FACE the faces in this line, from PIC_FACE_OLD the last ones */
    s32 loadSide; /* 0x20C */
    s32 flags;
    s32 column[SIDES]; /* 0x214 */
    s32 row[SIDES]; /* 0x21C */
    s32 form[SIDES]; /* 0x224 */
    s32 type[SIDES]; /* 0x22C */
    s32 color[SIDES]; /* 0x234 */
    s32 lastColor[SIDES]; /* 0x23C */
    s32 chara[SIDES]; /* 0x244: whose pictures are loaded */
    s32 types[SIDES]; /* 0x24C: how many there are to choose from */
    s32 idx[SIDES]; /* 0x254: written only */
    s32 listNum; /* 0x25C */
    CharaEntry *list[SIDES]; /* 0x260 */
    s32 entryNum;
    CharaEntry entry[SIDES][LIST_MAX]; /* 0x26C */
    s32 lastForm[SIDES][FACES]; /* 0x328C: the form chosen last for each character */
    s32 rows; /* 0x36BC */
    s32 loadState;
    s32 kind; /* 0x36C4: DUEL_... */
    f32 alpha[SIDES]; /* 0x36C8 */
    s32 turn; /* 0x36D0: the side that the first controller chooses for */
    s32 time;
    s32 vs; /* 0x36D8: VS_... */
    Item *item;
    ItemParam *param;
    s32 message;
    s32 cardState; /* CARD_... */
    s32 wait;
    s32 answer; /* 0x36F0 */
    McSave save;
    SaveBlock data[SIDES]; /* 0x3B14 */
} SingleSelect; /* 0xBB14 */

/* SingleSelect.flags; those with a side stand once for each side. */
#define CHARA_CHANGED(side) (1 << (side))
#define CHARA_PICTURE(side) (0x40 << (side))
#define CHARA_BOTH_PICTURES 0xC0
#define CHARA_READY(side) (0x100 << (side))
#define CHARA_DONE(side) (0x400 << (side))
#define CHARA_BOTH_DONE 0xC00
#define CHARA_TYPE(side) (0x1000 << (side)) /* the type is being chosen */
#define CHARA_EDIT(side) (0x4000 << (side))
#define CHARA_ANY_EDIT 0xC000
#define CHARA_EDIT_LOAD 0x10000
#define CHARA_EDIT_OPEN 0x20000
#define CHARA_CUSTOM(side) (0x40000 << (side))
#define CHARA_COLOR(side) (0x100000 << (side)) /* the colour is being chosen */
#define CHARA_VS 0x400000

/* SingleSelect.kind */
enum { DUEL_COM, DUEL_PLAYERS, DUEL_WATCH };

/* SingleSelect.vs: the last part of the movie, before the screen is left. */
enum { VS_START = 1, VS_PLAY, VS_OVER };

enum { LOAD_START = 1, LOAD_WAIT, LOAD_UNPACK, LOAD_DONE, LOAD_AGAIN, LOAD_NEXT };

/* SingleSelect.cardState */
enum {
    CARD_CHECK = 1,
    CARD_NO_FILES,
    CARD_READ,
    CARD_READ_OVER,
    CARD_READ_ERROR,
    CARD_BROKEN,
    CARD_NO_CARD,
    CARD_NO_SAVE,
    CARD_CLOSE,
    CARD_CLOSING,
    CARD_ASK
};

/* The part of GameWork that this screen uses. */
typedef struct {
    u8 unk0[0x390];
    s32 idx[SIDES][TEAM_MAX]; /* the characters' places in the list */
    s32 type[SIDES][TEAM_MAX]; /* 0x3B8 */
    s32 chara[SIDES][TEAM_MAX]; /* 0x3E0 */
    s32 form[SIDES][TEAM_MAX]; /* 0x408 */
    s32 color[SIDES][TEAM_MAX]; /* 0x430 */
    s32 kind; /* 0x458 */
    u8 unk45C[0xC];
    s32 option[SIDES][2]; /* 0x468: from both players' save data */
} DuelGame;

#define DUEL_GAME ((DuelGame *)gGameWork)

typedef struct {
    u8 unk0[0x810];
    s32 level; /* guess: how strong the other side is */
    s32 unk814[SIDES];
} DuelSave;

#define DUEL_SAVE ((DuelSave *)gSaveData)

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_NO 7
#define SE_COLUMN 8
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)
#define PLAY_SE_1(se) Sound_Play(1, se, 0x40, 0x40, 1)

#define SAVE_TITLE                                                                               \
    "\x82\x63\x82\x61\x82\x79\x81\x7C\x82\x61\x82\x74\x82\x63\x82\x6E\x82\x6A\x82\x60\x82\x68\x81\x7C" \
    "\x82\x73\x82\x64\x82\x6D\x82\x6A\x82\x60\x82\x68\x82\x62\x82\x67\x82\x68\x82\x51"
#define SAVE_TITLE_BREAK 24

SingleSelect *gSingleSelect = NULL;

extern s32 D_003876AC;

s64 func_00339410(void);
void Text_Draw(void);
s32 Bgm_FadeOut(void);
s32 func_0024B6C8(u32 chara); /* how many colours the player has for a character */
s32 func_0024B7F0(s32 value);
s32 sprintf(char *dst, const char *format, ...); /* sprintf */

#define IDX(side) (gSingleSelect->column[side] + gSingleSelect->row[side] * LIST_COLUMNS)
#define ENTRY(side) gSingleSelect->list[side][IDX(side)]
#define FORM(side) gSingleSelect->form[side]
#define LAST_FORM(side) \
    gSingleSelect->lastForm[side][gSingleSelect->row[side] * LIST_COLUMNS + gSingleSelect->column[side]]
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gSingleSelect->faces, (id) + 1))

void SingleSelect_SetFaces(s32 side) {
    ScreenTex *tex;
    s32 i;

    for (i = 0; i < LIST_COLUMNS; i++) {
        tex = FACE_TEX(gSingleSelect->list[side][gSingleSelect->row[side] * LIST_COLUMNS + i].id);
        gSingleSelect->linePicture[side][PIC_FACE_OLD + i] = gSingleSelect->linePicture[side][PIC_FACE + i];
        gSingleSelect->linePicture[side][PIC_FACE + i] = TEX_PICTURE(tex, 0);
    }
}

/* The lists once more, now that the other save data is there. */
void SingleSelect_SetList(void) {
    s32 i;

    gSingleSelect->list[0] = (CharaEntry *)(ARCHIVE_PART(gSingleSelect->archive, 11) + 1);
    gSingleSelect->listNum = *ARCHIVE_PART(gSingleSelect->archive, 11);
    CharaList_Build(&gSingleSelect->entryNum, gSingleSelect->entry[0], &gSingleSelect->listNum, gSingleSelect->list);
    gSingleSelect->listNum = gSingleSelect->entryNum;
    gSingleSelect->list[0] = gSingleSelect->entry[0];
    gSingleSelect->list[1] = gSingleSelect->entry[1];
    gSingleSelect->rows = gSingleSelect->listNum / LIST_COLUMNS;
    if (gSingleSelect->listNum % LIST_COLUMNS) {
        gSingleSelect->rows++;
    }
    gSingleSelect->flags &= ~CHARA_PICTURE(0);
    gSingleSelect->flags &= ~CHARA_PICTURE(1);
    gSingleSelect->loadState = LOAD_START;
    gSingleSelect->loadSide = 0;
    gSingleSelect->flags |= CHARA_CHANGED(1);
    for (i = 0; i < SIDES; i++) {
        DUEL_GAME->idx[i][0] = i;
        DUEL_GAME->type[i][0] = 0;
        DUEL_GAME->form[i][0] = 0;
        DUEL_GAME->color[i][0] = 0;
        gSingleSelect->column[i] = DUEL_GAME->idx[i][0] % LIST_COLUMNS;
        gSingleSelect->row[i] = DUEL_GAME->idx[i][0] / LIST_COLUMNS;
        gSingleSelect->type[i] = DUEL_GAME->type[i][0];
        gSingleSelect->form[i] = DUEL_GAME->form[i][0];
        gSingleSelect->color[i] = DUEL_GAME->color[i][0];
        gSingleSelect->lastColor[i] = DUEL_GAME->color[i][0];
        LAST_FORM(i) = gSingleSelect->form[i];
        SingleSelect_SetFaces(i);
    }
}

void SingleSelect_Load(void) {
    ScreenTex *tex;

    switch (gSingleSelect->loadState) {
        case LOAD_AGAIN:
            if (gSingleSelect->flags & CHARA_CHANGED(gSingleSelect->loadSide ^ 1)) {
                gSingleSelect->loadSide ^= 1;
            }
            gSingleSelect->loadState = LOAD_NEXT;
            break;
        case LOAD_NEXT:
            if (gSingleSelect->flags & CHARA_CHANGED(gSingleSelect->loadSide)) {
                gSingleSelect->flags ^= CHARA_CHANGED(gSingleSelect->loadSide);
            }
            gSingleSelect->loadState = LOAD_START;
            break;
        case LOAD_START:
            gSingleSelect->chara[gSingleSelect->loadSide] = ENTRY(gSingleSelect->loadSide).id;
            File_QueueAdd(gSingleSelect->chara[gSingleSelect->loadSide] + FILE_CHARA,
                          gSingleSelect->packed[gSingleSelect->loadSide], 1);
            File_QueueStep(1);
            gSingleSelect->loadState = LOAD_WAIT;
            break;
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                gSingleSelect->loadState = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK:
            func_002B24C8(gSingleSelect->packed[gSingleSelect->loadSide],
                          gSingleSelect->portrait[gSingleSelect->loadSide], 0);
            tex = (ScreenTex *)gSingleSelect->portrait[gSingleSelect->loadSide];
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            if (gSingleSelect->loadSide == 0) {
                gSingleSelect->picture[1] = TEX_PICTURE(tex, 0);
            } else {
                gSingleSelect->picture[2] = TEX_PICTURE(tex, 0);
            }
            gSingleSelect->flags |= CHARA_PICTURE(gSingleSelect->loadSide);
            if (gSingleSelect->flags & CHARA_CHANGED(gSingleSelect->loadSide ^ 1)) {
                gSingleSelect->loadSide ^= 1;
                gSingleSelect->loadState = LOAD_NEXT;
            } else {
                gSingleSelect->loadState = LOAD_DONE;
            }
            break;
        case LOAD_DONE:
            if (gSingleSelect->flags & CHARA_CHANGED(0)) {
                gSingleSelect->loadSide = 0;
                gSingleSelect->loadState = LOAD_NEXT;
            } else if (gSingleSelect->flags & CHARA_CHANGED(1)) {
                gSingleSelect->loadSide = 1;
                gSingleSelect->loadState = LOAD_NEXT;
            }
            break;
    }
}

void SingleSelect_Change(s32 side) {
    if (gSingleSelect->flags & CHARA_PICTURE(side)) {
        gSingleSelect->flags ^= CHARA_PICTURE(side);
    } else if (gSingleSelect->loadSide == side) {
        gSingleSelect->loadState = LOAD_AGAIN;
    }
    gSingleSelect->flags |= CHARA_CHANGED(side);
}

void SingleSelect_SetForm(s32 side) {
    ScreenTex *tex;

    ENTRY(side).id = ENTRY(side).list[FORM(side)];
    tex = FACE_TEX(ENTRY(side).id);
    gSingleSelect->linePicture[side][PIC_FACE + gSingleSelect->column[side]] = TEX_PICTURE(tex, 0);
}

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gSingleSelect->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void SingleSelect_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    gSingleSelect = Mem_Alloc(sizeof(SingleSelect));
    memset(gSingleSelect, 0, sizeof(SingleSelect));
    if (gGameWork->unk1C == STEP_TRAINING) {
        DUEL_GAME->kind = DUEL_COM;
    }
    gSingleSelect->kind = DUEL_GAME->kind;
    if (gGameWork->unk1C == STEP_TRAINING) {
        gSingleSelect->file = ARCHIVE_PART(gTrainingFile, part);
    } else {
        gSingleSelect->file = ARCHIVE_PART(gDuelFile, part);
    }
    gSingleSelect->archive = func_002B24C8(gSingleSelect->file, NULL, 0);
    gSingleSelect->back = (PictureTex *)ARCHIVE_PART(gSingleSelect->archive, 3);
    TexFile_Fix((ScreenTex **)&gSingleSelect->back, (u32 *)gSingleSelect->back, (u32 *)gSingleSelect->back);
    LOAD_TEX(10);
    gSingleSelect->picture[8] = TEX_PICTURE(tex, 0);
    gSingleSelect->picture[9] = TEX_PICTURE(tex, 1);
    LOAD_TEX(4);
    gSingleSelect->picture[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gSingleSelect->picture[3] = TEX_PICTURE(tex, 0);
    movie = &gSingleSelect->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gSingleSelect->archive, 2), gSingleSelect->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(5);
    gSingleSelect->typePicture[0] = TEX_PICTURE(tex, 0);
    gSingleSelect->typePicture[1] = TEX_PICTURE(tex, 1);
    gSingleSelect->typePicture[2] = TEX_PICTURE(tex, 2);
    LOAD_TEX(30);
    gSingleSelect->typePicture[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(29);
    gSingleSelect->typePicture[4] = TEX_PICTURE(tex, 0);
    gSingleSelect->typePicture[5] = TEX_PICTURE(tex, 1);
    movie = &gSingleSelect->movie[4];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gSingleSelect->archive, 8), gSingleSelect->typePicture);
    Movie_SetRate(movie, 60);
    movie = &gSingleSelect->movie[5];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gSingleSelect->archive, 9), gSingleSelect->typePicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(15);
    gSingleSelect->backPicture[0] = TEX_PICTURE(tex, 0);
    gSingleSelect->backPicture[2] = TEX_PICTURE(tex, 1);
    gSingleSelect->backPicture[1] = TEX_PICTURE(tex, 2);
    gSingleSelect->backPicture[3] = TEX_PICTURE(tex, 3);
    movie = &gSingleSelect->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gSingleSelect->archive, 16), gSingleSelect->backPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(20);
    gSingleSelect->linePicture[0][2] = TEX_PICTURE(tex, 0);
    gSingleSelect->linePicture[0][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(22);
    gSingleSelect->linePicture[1][2] = TEX_PICTURE(tex, 0);
    gSingleSelect->linePicture[1][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    gSingleSelect->linePicture[0][1] = TEX_PICTURE(tex, 0);
    gSingleSelect->linePicture[1][1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(17);
    gSingleSelect->linePicture[0][11] = TEX_PICTURE(tex, 0);
    gSingleSelect->linePicture[0][12] = TEX_PICTURE(tex, 1);
    gSingleSelect->linePicture[0][10] = TEX_PICTURE(tex, 2);
    gSingleSelect->linePicture[1][11] = TEX_PICTURE(tex, 0);
    gSingleSelect->linePicture[1][12] = TEX_PICTURE(tex, 1);
    gSingleSelect->linePicture[1][10] = TEX_PICTURE(tex, 2);
    movie = &gSingleSelect->movie[2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gSingleSelect->archive, 19), gSingleSelect->linePicture[0]);
    Movie_SetRate(movie, 60);
    movie = &gSingleSelect->movie[3];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gSingleSelect->archive, 21), gSingleSelect->linePicture[1]);
    Movie_SetRate(movie, 60);
    gSingleSelect->texts = ARCHIVE_PART(gSingleSelect->archive, 28);
    YesNo_Init(ARCHIVE_PART(gSingleSelect->archive, 27), gSingleSelect->texts);
    gSingleSelect->message = -1;
    strcpy(gSingleSelect->save.title, SAVE_TITLE);
    gSingleSelect->save.titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gSingleSelect->save, "DBZT2", -1, -1, 1);
    gSingleSelect->data[0] = *(SaveBlock *)gSaveData;
    gSingleSelect->data[1] = *(SaveBlock *)gSaveData;
    if (gSingleSelect->kind == DUEL_PLAYERS) {
        if (gGameWork->flags & 0x1000) {
            Mc_GetInfoWait(CARD);
            if (gMcPort[CARD].type != CARD_PS2) {
                Mc_ResetStep();
                gSingleSelect->cardState = 0;
                gGameWork->save[0] = (SaveData *)&gSingleSelect->data[0];
                gGameWork->save[1] = (SaveData *)&gSingleSelect->data[1];
            } else if (gMcPort[CARD].result != 0 && gMcPort[CARD].result != -1) {
                Mc_ResetStep();
                gSingleSelect->cardState = 0;
                gGameWork->save[0] = (SaveData *)&gSingleSelect->data[0];
                gGameWork->save[1] = (SaveData *)&gSingleSelect->data[1];
            } else {
                gSingleSelect->cardState = CARD_CHECK;
                YesNo_Move(0);
                YesNo_SetChoice(1);
                YesNo_SetSmall(1);
                YesNo_SetTitle(1);
                Mc_ResetStep();
                gSingleSelect->wait = CARD_TIME;
            }
        } else if (gGameWork->flags & 0x2000) {
            gSingleSelect->data[1].charas = *(SaveCharas *)gGameWork->unk4D0;
            gSingleSelect->data[1].skills = *(SaveSkills *)gGameWork->unk4D4;
            gGameWork->save[0] = (SaveData *)&gSingleSelect->data[0];
            gGameWork->save[1] = (SaveData *)&gSingleSelect->data[1];
        } else {
            gGameWork->save[0] = (SaveData *)&gSingleSelect->data[0];
            gGameWork->save[1] = (SaveData *)&gSingleSelect->data[1];
        }
        gGameWork->flags &= ~0x1000;
    } else {
        gGameWork->save[0] = NULL;
        gGameWork->save[1] = NULL;
    }
    gSingleSelect->faces = func_002B24C8(ARCHIVE_PART(gSingleSelect->archive, 1), NULL, 0);
    for (i = 0; i < FACES; i++) {
        tex = FACE_TEX(i);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gSingleSelect->list[0] = (CharaEntry *)(ARCHIVE_PART(gSingleSelect->archive, 11) + 1);
    gSingleSelect->listNum = *ARCHIVE_PART(gSingleSelect->archive, 11);
    CharaList_Build(&gSingleSelect->entryNum, gSingleSelect->entry[0], &gSingleSelect->listNum, gSingleSelect->list);
    gSingleSelect->listNum = gSingleSelect->entryNum;
    gSingleSelect->list[0] = gSingleSelect->entry[0];
    gSingleSelect->list[1] = gSingleSelect->entry[1];
    gSingleSelect->rows = gSingleSelect->listNum / LIST_COLUMNS;
    if (gSingleSelect->listNum % LIST_COLUMNS) {
        gSingleSelect->rows++;
    }
    gSingleSelect->names = ARCHIVE_PART(gSingleSelect->archive, 13);
    gSingleSelect->forms = ARCHIVE_PART(gSingleSelect->archive, 14);
    gSingleSelect->item = (Item *)(ARCHIVE_PART(gSingleSelect->archive, 26) + 1);
    gSingleSelect->param = (ItemParam *)(ARCHIVE_PART(gSingleSelect->archive, 25) + 1);
    gSingleSelect->packed[0] = Mem_Alloc(PACKED_SIZE);
    gSingleSelect->packed[1] = Mem_Alloc(PACKED_SIZE);
    gSingleSelect->portrait[0] = Mem_Alloc(PORTRAIT_SIZE);
    gSingleSelect->portrait[1] = Mem_Alloc(PORTRAIT_SIZE);
    gSingleSelect->loadState = LOAD_START;
    gSingleSelect->flags |= CHARA_CHANGED(1);
    for (i = 0; i < SIDES; i++) {
        if (!CharaList_IsChara(gSingleSelect->list[i], DUEL_GAME->idx[i][0])) {
            DUEL_GAME->idx[i][0] = i;
            DUEL_GAME->type[i][0] = 0;
            DUEL_GAME->form[i][0] = 0;
            DUEL_GAME->color[i][0] = 0;
        }
    }
    gSingleSelect->column[0] = DUEL_GAME->idx[0][0] % LIST_COLUMNS;
    gSingleSelect->column[1] = DUEL_GAME->idx[1][0] % LIST_COLUMNS;
    gSingleSelect->row[0] = DUEL_GAME->idx[0][0] / LIST_COLUMNS;
    gSingleSelect->row[1] = DUEL_GAME->idx[1][0] / LIST_COLUMNS;
    gSingleSelect->type[0] = DUEL_GAME->type[0][0];
    gSingleSelect->type[1] = DUEL_GAME->type[1][0];
    gSingleSelect->form[0] = DUEL_GAME->form[0][0];
    gSingleSelect->form[1] = DUEL_GAME->form[1][0];
    gSingleSelect->color[0] = DUEL_GAME->color[0][0];
    gSingleSelect->color[1] = DUEL_GAME->color[1][0];
    gSingleSelect->lastColor[0] = DUEL_GAME->color[0][0];
    gSingleSelect->lastColor[1] = DUEL_GAME->color[1][0];
    gSingleSelect->lastForm[0][IDX(0)] = gSingleSelect->form[0];
    gSingleSelect->lastForm[1][IDX(1)] = gSingleSelect->form[1];
    SingleSelect_SetFaces(0);
    SingleSelect_SetFaces(1);
    SingleSelect_SetForm(0);
    SingleSelect_SetForm(1);
}

void SingleSelect_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gSingleSelect->movie[i]);
    }
    Mem_Free(gSingleSelect->faces);
    Mem_Free(gSingleSelect->packed[0]);
    Mem_Free(gSingleSelect->packed[1]);
    Mem_Free(gSingleSelect->portrait[0]);
    Mem_Free(gSingleSelect->portrait[1]);
    Mem_Free(gSingleSelect->archive);
    Mem_Free(gSingleSelect);
}

/* What has the pad: the list, the window with the types, or nothing any more. */
enum { FOCUS_LIST, FOCUS_TYPE, FOCUS_NONE };

void SingleSelect_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;
    s32 j;

    Picture_Draw(gSingleSelect->back, 0, 0x80);
    movie = &gSingleSelect->movie[1];
    for (i = 0; i < SIDES; i++) {
        if (gSingleSelect->flags & CHARA_PICTURE(i)) {
            gSingleSelect->alpha[i] += 0.075f;
            if (gSingleSelect->alpha[i] >= 1.0f) {
                gSingleSelect->alpha[i] = 1.0f;
            }
        } else {
            gSingleSelect->alpha[i] = 0.0f;
        }
        Movie_FindClip(movie, i == 0 ? "mc_single_chara_l" : "mc_single_chara_r", &ref);
        Movie_SetClipAlpha(movie, &ref, gSingleSelect->alpha[i]);
    }
    for (i = 0; i < SIDES; i++) {
        s32 id;

        id = ENTRY(i).id;
        if (IDX(i) >= OWN_CHARAS) {
            id = CHARA_84;
        }
        Movie_FindClip(movie, i ? "mc_name_text_l" : "mc_name_text_r", &ref);
        ScreenText_DrawFit225(movie, &ref, 0, 0, gSingleSelect->names, id, i ? 0 : 2);
        Movie_FindClip(movie, i ? "mc_form_text_l" : "mc_form_text_r", &ref);
        ScreenText_DrawFit212(movie, &ref, 0, 0, gSingleSelect->forms, id, i ? 0 : 2);
    }
    Movie_FindClip(movie, "mc_name_plate_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    {
        MovieRect rects[TYPES] = { { 0, 0, 256, 32 }, { 0, 32, 256, 64 }, { 0, 64, 256, 92 } };
        char names[TYPES][0xFF] = { "mc_type_text_normal", "mc_type_text_custom", "mc_type_text_evoz" };
        MovieRef chosen;

        for (i = 0; i < SIDES; i++) {
            movie = &gSingleSelect->movie[4 + i];
            Movie_SetPos(movie, 0, 166);
            Movie_FindClip(movie, "mc_type_text_onanime", &chosen);
            Movie_SetClipPos(movie, &chosen, 0, gSingleSelect->type[i] * 22);
            Movie_FindClip(movie, names[gSingleSelect->type[i]], &ref);
            Movie_SetClipAlpha(movie, &chosen, Movie_GetClipAlpha(movie, &ref));
            Movie_FindClip(movie, "type_text_on", &ref);
            Movie_SetClipRect(movie, &ref, &rects[gSingleSelect->type[i]]);
            if (i == 0) {
                Movie_FindClip(movie, "mc_type_plate_turn", &ref);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
            }
            for (j = 0; j < TYPES; j++) {
                Movie_FindClip(movie, names[j], &ref);
                Movie_SetClipRect(movie, &ref, &rects[j]);
                if (ENTRY(i).id == CHARA_RANDOM) {
                    if (j == TYPE_EDIT) {
                        Movie_SetClipBright(movie, &ref, 0.4f);
                    }
                } else {
                    if (j == TYPE_EDIT) {
                        Movie_SetClipBright(movie, &ref, 1.0f);
                    }
                }
            }
        }
    }
    {
        MovieRect rects[COLORS] = {
            { 0, 0, 32, 32 },  { 32, 0, 64, 32 },  { 64, 0, 96, 32 },
            { 0, 32, 32, 64 }, { 32, 32, 64, 64 }, { 64, 32, 96, 64 },
        };
        s32 pos[2];
        char name[0x80];
        MovieRef color;

        for (i = 0; i < SIDES; i++) {
            pos[0] = func_0024B6C8(gSingleSelect->chara[i]) < 3 ? 25 : 0;
            pos[1] = func_0024B6C8(gSingleSelect->chara[i]) < 4 ? 14 : 0;
            movie = &gSingleSelect->movie[4 + i];
            Movie_FindClip(movie, "mc_select_color_on", &color);
            Movie_SetClipPos(movie, &color, pos[0] + gSingleSelect->color[i] % COLOR_COLUMNS * 50,
                             pos[1] + gSingleSelect->color[i] / COLOR_COLUMNS * 28);
            Movie_SetClipRect(movie, &color, &rects[gSingleSelect->color[i]]);
            for (j = 0; j < COLORS; j++) {
                sprintf(name, "mc_select_color_off_%d", j + 1);
                Movie_FindClip(movie, name, &color);
                Movie_SetClipRect(movie, &color, &rects[j]);
                Movie_SetClipPos(movie, &color, pos[0], pos[1]);
                if (j < func_0024B6C8(gSingleSelect->chara[i])) {
                    Movie_ChangeClip(movie, &color, MOVIE_CLIP_SHOW);
                } else {
                    Movie_ChangeClip(movie, &color, MOVIE_CLIP_HIDE);
                }
                if (j == gSingleSelect->color[i]) {
                    f32 alpha = Movie_GetClipAlpha(movie, &color);

                    Movie_FindClip(movie, "mc_select_color_on", &color);
                    Movie_SetClipAlpha(movie, &color, alpha);
                }
            }
        }
    }
    for (i = 0; i < SIDES; i++) {
        s32 focus[SIDES] = { 0 };
        MovieRect plate;
        MovieRect button;
        s32 n;

        movie = &gSingleSelect->movie[2 + i];
        Movie_SetPos(movie, 0, i ? 0x168 : 0x18);
        if (gSingleSelect->flags & CHARA_TYPE(i)) {
            focus[i] = FOCUS_TYPE;
        }
        if (gSingleSelect->flags & CHARA_READY(i)) {
            focus[i] = FOCUS_NONE;
        }
        if (gSingleSelect->kind != DUEL_PLAYERS) {
            if (!(gSingleSelect->flags & CHARA_READY(0))) {
                focus[1] = FOCUS_NONE;
            }
        }
        n = 0;
        switch (gSingleSelect->kind) {
            case DUEL_COM:
                n = i ? 2 : 0;
                break;
            case DUEL_PLAYERS:
                n = i ? 1 : 0;
                break;
            case DUEL_WATCH:
                n = 2;
                break;
        }
        plate.top = n / 2 * 32;
        plate.bottom = plate.top + 32;
        plate.left = n % 2 * 64;
        plate.right = plate.left + 64;
        Movie_FindClip(movie, "mc_chara_plate_text", &ref);
        Movie_SetClipRect(movie, &ref, &plate);
        Movie_FindClip(movie, "mc_chara_cursor", &ref);
        Movie_SetClipPos(movie, &ref, gSingleSelect->column[i] * 60, 0);
        if (focus[i] == FOCUS_TYPE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
        } else if (focus[i] == FOCUS_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY | MOVIE_CLIP_SHOW);
        }
        button.top = 0;
        button.bottom = 32;
        button.left = 32;
        button.right = 64;
        Movie_FindClip(movie, "mc_r_button", &ref);
        Movie_SetClipRect(movie, &ref, &button);
        Movie_FindClip(movie, "mc_lr_buttonanime", &ref);
        Movie_SetClipPos(movie, &ref, gSingleSelect->column[i] * 60, 0);
        if (focus[i] == FOCUS_TYPE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
        } else if (focus[i] == FOCUS_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            if (ENTRY(i).num) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
        }
        Movie_FindClip(movie, "mc_chara_select_yazirushi_anime", &ref);
        if (gSingleSelect->rows > 1) {
            if (focus[i] == FOCUS_TYPE) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
            } else if (focus[i] == FOCUS_NONE) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY | MOVIE_CLIP_SHOW);
            }
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
        if (gSingleSelect->rows > 1) {
            MovieRect down = { 0, 32, 32, 64 };

            Movie_FindClip(movie, "mc_chara_select_yazurushi_down", &ref);
            Movie_SetClipRect(movie, &ref, &down);
        }
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gSingleSelect->movie[i]);
    }
}

void func_00407AC0(void) {
}

void SingleSelect_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gSingleSelect->movie[i]);
    }
    switch (gSingleSelect->vs) {
        case VS_START:
            Movie_GotoLabel(&gSingleSelect->movie[1], "fr_vs");
            gSingleSelect->vs++;
            /* fallthrough */
        case VS_PLAY:
            if (Movie_GetFlags(&gSingleSelect->movie[1]) & MOVIE_END) {
                gSingleSelect->vs++;
            }
            break;
        case VS_OVER:
            gSingleSelect->vs = 0;
            break;
    }
}

/* Goes back. */
void SingleSelect_Leave(void) {
    ScreenFade_Out(0, 0, 0);
}

#define SIDE (i + gSingleSelect->turn)
#define COLOR gSingleSelect->color[SIDE]
#define TYPE gSingleSelect->type[SIDE]
#define HAS_FLAG(FLAG) (gSingleSelect->flags & FLAG(SIDE))
#define CLEAR_FLAG(FLAG)                    \
    if (HAS_FLAG(FLAG)) {                   \
        gSingleSelect->flags ^= FLAG(SIDE); \
    }

/* This side is chosen. */
#define END_SIDE()                             \
    gSingleSelect->flags |= CHARA_READY(SIDE); \
    gSingleSelect->flags |= CHARA_DONE(SIDE)

#define NEXT_SIDE()                            \
    if (gSingleSelect->kind != DUEL_PLAYERS) { \
        gSingleSelect->turn = 1;               \
    }

#define COLOR_NUM() func_0024B6C8(gSingleSelect->chara[SIDE])

/* The colour chosen last, if this character has it. */
#define SET_COLOR()                         \
    COLOR = gSingleSelect->lastColor[SIDE]; \
    if (COLOR >= COLOR_NUM()) {             \
        COLOR = COLOR_NUM() - 1;            \
    }

void SingleSelect_Control(s32 *isOn) {
    s32 players = 0;
    s32 i;

    if (!Movie_TakesPad(&gSingleSelect->movie[1])) {
        return;
    }
    switch (gSingleSelect->kind) {
        case DUEL_COM:
        case DUEL_WATCH:
            players = 1;
            break;
        case DUEL_PLAYERS:
            players = 2;
            break;
    }
    for (i = 0; i < players; i++) {
        if ((gPad[i].repeat & PAD_LEFT) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    s32 column = COLOR % COLOR_COLUMNS - 1;

                    if (column < 0) {
                        column = COLOR_COLUMNS - 1;
                    }
                    COLOR = COLOR - COLOR % COLOR_COLUMNS + column;
                    if (COLOR >= COLOR_NUM()) {
                        COLOR = COLOR_NUM() - 1;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else {
                SingleSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveLeft(gSingleSelect->list[SIDE], &gSingleSelect->column[SIDE], gSingleSelect->row[SIDE]);
                FORM(SIDE) = LAST_FORM(SIDE);
                PLAY_SE(SE_COLUMN);
            }
        } else if ((gPad[i].repeat & PAD_RIGHT) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    COLOR = COLOR - COLOR % COLOR_COLUMNS + (COLOR % COLOR_COLUMNS + 1) % COLOR_COLUMNS;
                    if (COLOR >= COLOR_NUM()) {
                        COLOR = COLOR - COLOR % COLOR_COLUMNS;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else {
                SingleSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveRight(gSingleSelect->list[SIDE], &gSingleSelect->column[SIDE], gSingleSelect->row[SIDE]);
                FORM(SIDE) = LAST_FORM(SIDE);
                PLAY_SE(SE_COLUMN);
            }
        } else if ((gPad[i].repeat & PAD_UP) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    COLOR -= COLOR_COLUMNS;
                    if (COLOR < 0) {
                        COLOR += COLORS;
                        while (COLOR >= COLOR_NUM()) {
                            COLOR -= COLOR_COLUMNS;
                        }
                    }
                    if (COLOR_NUM() > COLOR_COLUMNS) {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    TYPE--;
                    if (TYPE < 0) {
                        TYPE = gSingleSelect->types[SIDE] - 1;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (gSingleSelect->rows > 1) {
                SingleSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveUp(gSingleSelect->list[SIDE], &gSingleSelect->column[SIDE], &gSingleSelect->row[SIDE],
                                 gSingleSelect->rows);
                FORM(SIDE) = LAST_FORM(SIDE);
                SingleSelect_SetFaces(SIDE);
                Movie_GotoLabel(&gSingleSelect->movie[2 + SIDE], "fr_reel_up");
                PLAY_SE_1(2);
            }
        } else if ((gPad[i].repeat & PAD_DOWN) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    COLOR += COLOR_COLUMNS;
                    if (COLOR >= COLOR_NUM()) {
                        COLOR %= COLOR_COLUMNS;
                    }
                    if (COLOR_NUM() > COLOR_COLUMNS) {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    TYPE++;
                    if (TYPE > gSingleSelect->types[SIDE] - 1) {
                        TYPE = 0;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (gSingleSelect->rows > 1) {
                SingleSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveDown(gSingleSelect->list[SIDE], &gSingleSelect->column[SIDE], &gSingleSelect->row[SIDE],
                                   gSingleSelect->rows);
                FORM(SIDE) = LAST_FORM(SIDE);
                SingleSelect_SetFaces(SIDE);
                Movie_GotoLabel(&gSingleSelect->movie[2 + SIDE], "fr_reel_down");
                PLAY_SE_1(2);
            }
        } else if ((gPad[i].repeat & PAD_L1) && !HAS_FLAG(CHARA_READY)) {
            if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
                SingleSelect_Change(SIDE);
                FORM(SIDE)--;
                if (FORM(SIDE) < 0) {
                    FORM(SIDE) = ENTRY(SIDE).num - 1;
                }
                LAST_FORM(SIDE) = FORM(SIDE);
                SingleSelect_SetForm(SIDE);
                PLAY_SE(SE_MOVE);
            }
        } else if ((gPad[i].repeat & PAD_R1) && !HAS_FLAG(CHARA_READY)) {
            if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
                SingleSelect_Change(SIDE);
                FORM(SIDE)++;
                if (FORM(SIDE) > ENTRY(SIDE).num - 1) {
                    FORM(SIDE) = 0;
                }
                LAST_FORM(SIDE) = FORM(SIDE);
                SingleSelect_SetForm(SIDE);
                PLAY_SE(SE_MOVE);
            }
        } else if ((gPad[i].pressed & PAD_CROSS) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    PLAY_SE(SE_OK);
                    END_SIDE();
                    gSingleSelect->flags ^= CHARA_TYPE(SIDE);
                    gSingleSelect->flags ^= CHARA_COLOR(SIDE);
                    gSingleSelect->time = LEAVE_TIME;
                    Movie_GotoLabel(&gSingleSelect->movie[4 + SIDE], "fr_color_select_out");
                    Movie_GotoLabel(&gSingleSelect->movie[2 + SIDE], "fr_out");
                    gSingleSelect->lastColor[SIDE] = COLOR;
                    NEXT_SIDE();
                } else {
                    switch (TYPE) {
                        case TYPE_CUSTOM:
                            gSingleSelect->flags |= CHARA_CUSTOM(SIDE);
                            /* fallthrough */
                        case TYPE_NORMAL:
                            PLAY_SE(SE_OK);
                            if (ENTRY(SIDE).id == CHARA_RANDOM) {
                                END_SIDE();
                                CLEAR_FLAG(CHARA_TYPE);
                                CLEAR_FLAG(CHARA_COLOR);
                                gSingleSelect->time = LEAVE_TIME;
                                Movie_GotoLabel(&gSingleSelect->movie[4 + SIDE], "fr_type_out");
                                Movie_GotoLabel(&gSingleSelect->movie[2 + SIDE], "fr_out");
                                NEXT_SIDE();
                            } else {
                                gSingleSelect->flags |= CHARA_COLOR(SIDE);
                                Movie_GotoLabel(&gSingleSelect->movie[4 + SIDE], "fr_color_select");
                                SET_COLOR();
                            }
                            break;
                        case TYPE_EDIT:
                            if (ENTRY(SIDE).id == CHARA_RANDOM) {
                                PLAY_SE(SE_NO);
                            } else if (!(gSingleSelect->flags & CHARA_ANY_EDIT)) {
                                gSingleSelect->flags |= CHARA_EDIT(SIDE);
                                PLAY_SE(SE_OK);
                            }
                            break;
                    }
                }
            } else {
                gSingleSelect->flags |= CHARA_TYPE(SIDE);
                gSingleSelect->idx[SIDE] = IDX(SIDE);
                if (IDX(SIDE) >= OWN_CHARAS) {
                    gSingleSelect->flags |= CHARA_CUSTOM(SIDE);
                    gSingleSelect->flags |= CHARA_TYPE(SIDE);
                    gSingleSelect->flags |= CHARA_COLOR(SIDE);
                    Movie_GotoLabel(&gSingleSelect->movie[4 + SIDE], "fr_color_select_in");
                    SET_COLOR();
                    PLAY_SE(SE_OK);
                } else {
                    if (ENTRY(SIDE).id == CHARA_RANDOM) {
                        gSingleSelect->types[SIDE] = 2;
                        if (TYPE == TYPE_EDIT) {
                            TYPE = TYPE_NORMAL;
                        }
                    } else {
                        gSingleSelect->types[SIDE] = TYPES;
                    }
                    Movie_GotoLabel(&gSingleSelect->movie[4 + SIDE], "fr_type_in");
                    PLAY_SE_1(0);
                }
            }
        } else if (gPad[i].pressed & PAD_TRIANGLE) {
            if (HAS_FLAG(CHARA_TYPE)) {
                gSingleSelect->flags ^= CHARA_TYPE(SIDE);
                if (HAS_FLAG(CHARA_COLOR)) {
                    Movie_GotoLabel(&gSingleSelect->movie[4 + SIDE], "fr_color_select_out");
                } else {
                    Movie_GotoLabel(&gSingleSelect->movie[4 + SIDE], "fr_type_out");
                }
                CLEAR_FLAG(CHARA_COLOR);
                CLEAR_FLAG(CHARA_CUSTOM);
                CLEAR_FLAG(CHARA_READY);
                CLEAR_FLAG(CHARA_DONE);
                PLAY_SE(SE_BACK);
            } else {
                if (gSingleSelect->kind != DUEL_PLAYERS) {
                    gSingleSelect->turn = 0;
                }
                if (HAS_FLAG(CHARA_DONE)) {
                    Movie_Reset(&gSingleSelect->movie[2 + SIDE]);
                    CLEAR_FLAG(CHARA_COLOR);
                    CLEAR_FLAG(CHARA_TYPE);
                    CLEAR_FLAG(CHARA_CUSTOM);
                    CLEAR_FLAG(CHARA_READY);
                    CLEAR_FLAG(CHARA_DONE);
                    PLAY_SE(SE_BACK);
                } else if ((gSingleSelect->flags & CHARA_BOTH_PICTURES) == CHARA_BOTH_PICTURES) {
                    SingleSelect_Leave();
                    *isOn = 0;
                    PLAY_SE(SE_BACK);
                }
            }
        }
    }
}

#define EDIT_SIDE (gGameWork->edit.flags & GAME_EDIT_SIDE_2 ? 1 : 0)

/* Goes to the character edit screen and back. */
void SingleSelect_Edit(void) {
    s32 isEditing = 1;
    s32 kind;

    if (!(gSingleSelect->flags & CHARA_EDIT_LOAD)) {
        gSingleSelect->flags |= CHARA_EDIT_LOAD;
        File_LoadStep(gGameWork->fileBase + 0xE, 0, 1);
        ScreenFade_Out(0, 0, 0);
    } else if (!(gSingleSelect->flags & CHARA_EDIT_OPEN)) {
        D_003876AC = (s32)File_LoadStep(0, 0, 0);
        if (D_003876AC != 0) {
            gSingleSelect->flags |= CHARA_EDIT_OPEN;
            if (gSingleSelect->flags & CHARA_EDIT(0)) {
                if (gSingleSelect->kind == DUEL_WATCH) {
                    gGameWork->edit.flags |= GAME_EDIT_LOGIC;
                }
            } else if (gSingleSelect->flags & CHARA_EDIT(1)) {
                if (gSingleSelect->kind == DUEL_PLAYERS) {
                    gGameWork->edit.flags |= GAME_EDIT_PAD_2;
                    gGameWork->edit.flags |= GAME_EDIT_SIDE_2;
                } else {
                    gGameWork->edit.flags |= GAME_EDIT_LOGIC;
                    gGameWork->edit.flags |= GAME_EDIT_SIDE_2;
                }
            }
            gGameWork->edit.idx = IDX(EDIT_SIDE);
            kind = gGameWork->unk1C;
            gGameWork->unk1C = SCREEN_KIND_37;
            isEditing = 1;
            YesNo_Term();
            while (isEditing) {
                switch (gGameWork->unk1C) {
                    case SCREEN_KIND_37:
                        if (CharaEdit_Run(1)) {
                            gGameWork->unk1C = SCREEN_KIND_38;
                        } else {
                            isEditing = 0;
                        }
                        break;
                    case SCREEN_KIND_38:
                        ItemList_Run(2);
                        gGameWork->unk1C = SCREEN_KIND_37;
                        break;
                }
            }
            gGameWork->unk1C = kind;
            if (gSingleSelect->flags & CHARA_EDIT(0)) {
                gSingleSelect->flags ^= CHARA_EDIT(0);
            } else if (gSingleSelect->flags & CHARA_EDIT(1)) {
                gSingleSelect->flags ^= CHARA_EDIT(1);
            }
            gSingleSelect->flags &= ~CHARA_EDIT_LOAD;
            gSingleSelect->flags &= ~CHARA_EDIT_OPEN;
            gGameWork->edit.flags &= ~GAME_EDIT_PAD_2;
            gGameWork->edit.flags &= ~GAME_EDIT_SIDE_2;
            gGameWork->edit.flags &= ~GAME_EDIT_LOGIC;
            ScreenFade_In(0, 0, 0);
            Mem_Free((void *)D_003876AC);
            D_003876AC = 0;
            YesNo_Init(ARCHIVE_PART(gSingleSelect->archive, 27), gSingleSelect->texts);
        }
    }
}

#define SET_CARD(state)              \
    gSingleSelect->cardState = (state); \
    gSingleSelect->wait = CARD_TIME

/* Reads the save data of the card in the second slot. */
void SingleSelect_StepCard(void) {
    if (gSingleSelect->cardState == 0) {
        return;
    }
    switch (gSingleSelect->cardState) {
        case CARD_CHECK:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 0x22;
            YesNo_Control(0);
            if (--gSingleSelect->wait >= 0) {
                if (Mc_GetInfo(CARD) && gSingleSelect->wait <= 0) {
                    if (gMcPort[CARD].type != CARD_PS2) {
                        SET_CARD(CARD_NO_CARD);
                    } else if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_NO_CARD);
                    }
                }
            } else if (!Mc_CheckFiles(CARD, &gSingleSelect->save)) {
                if (gMcPort[CARD].type != CARD_PS2) {
                    SET_CARD(CARD_NO_CARD);
                } else if (Mc_IsError(gMcPort[CARD].result)) {
                    SET_CARD(CARD_NO_CARD);
                } else if (gMcPort[CARD].result < 0) {
                    gSingleSelect->cardState = CARD_NO_FILES;
                }
            } else {
                gSingleSelect->wait = CARD_TIME;
                gSingleSelect->cardState = CARD_READ;
            }
            break;
        case CARD_NO_FILES:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 0x22;
            if (!Mc_FindSave(CARD, 1)) {
                if (Mc_IsError(gMcPort[CARD].result)) {
                    SET_CARD(CARD_NO_CARD);
                }
            } else if (gMcPort[CARD].result == 1) {
                SET_CARD(CARD_BROKEN);
            } else {
                SET_CARD(CARD_NO_SAVE);
            }
            break;
        case CARD_READ:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 8;
            if (--gSingleSelect->wait >= 0) {
                if (Mc_GetInfo(CARD)) {
                    if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_READ_ERROR);
                    }
                }
            } else if (!Mc_Read(CARD, &gSingleSelect->data[1], SAVE_SIZE, &gSingleSelect->save)) {
                if (gMcPort[CARD].result < 0) {
                    SET_CARD(CARD_READ_ERROR);
                }
            } else if (gMcPort[CARD].flags & MC_SIZE_WRONG) {
                SET_CARD(CARD_BROKEN);
            } else if (Mc_Checksum((u32 *)&gSingleSelect->data[1], SAVE_SIZE, 0)) {
                SET_CARD(CARD_BROKEN);
            } else {
                gGameWork->save[0] = (SaveData *)&gSingleSelect->data[0];
                gGameWork->save[1] = (SaveData *)&gSingleSelect->data[1];
                gGameWork->flags |= 0x2000;
                SET_CARD(CARD_READ_OVER);
            }
            break;
        case CARD_READ_OVER:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 10;
            if (--gSingleSelect->wait < 0) {
                SingleSelect_SetList();
                gSingleSelect->cardState = CARD_CLOSE;
            }
            break;
        case CARD_READ_ERROR:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 9;
            if (--gSingleSelect->wait < 0) {
                gSingleSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_BROKEN:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 0x19;
            if (--gSingleSelect->wait < 0) {
                gSingleSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_CARD:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 5;
            if (--gSingleSelect->wait < 0) {
                gSingleSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_SAVE:
            YesNo_SetQuestion(0);
            gSingleSelect->message = 7;
            if (--gSingleSelect->wait < 0) {
                gSingleSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            gSingleSelect->cardState = CARD_CLOSING;
            break;
        case CARD_CLOSING:
            YesNo_SetQuestion(0);
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gSingleSelect->cardState = 0;
                Mc_ResetStep();
            }
            break;
        case CARD_ASK:
            YesNo_SetQuestion(1);
            gSingleSelect->message = 0x30;
            if (gSingleSelect->answer > 0) {
                gSingleSelect->cardState = CARD_CLOSE;
                gSingleSelect->answer = 0;
            } else if (gSingleSelect->answer < 0) {
                if (--gSingleSelect->wait < 0) {
                    SET_CARD(CARD_CHECK);
                    gSingleSelect->answer = 0;
                    Mc_ResetStep();
                }
            } else {
                gSingleSelect->answer = YesNo_Control(0);
                gSingleSelect->wait = 12;
            }
            break;
    }
    YesNo_SetMessage(gSingleSelect->message);
    YesNo_Draw(1);
}

s32 SingleSelect_Run(s32 part) {
    s32 isOn = 1;
    s32 i;
    s32 j;

    SingleSelect_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        SingleSelect_Load();
        VifList_Send();
        Pad_UpdateSlow();
        Sound_Update();
        ScreenFade_Update();
        SingleSelect_Step();
        SingleSelect_Draw();
        Text_Draw();
        SingleSelect_StepCard();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (gSingleSelect->flags & CHARA_ANY_EDIT) {
            if (gSingleSelect->loadState == LOAD_DONE) {
                SingleSelect_Edit();
            }
        } else if (ScreenFade_IsOut()) {
            if (isOn || gGameWork->unk1C == STEP_TRAINING) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            if (gSingleSelect->loadState != LOAD_DONE) {
                continue;
            }
            goto end;
        } else if ((gSingleSelect->flags & CHARA_BOTH_DONE) == CHARA_BOTH_DONE) {
            if (!(gSingleSelect->flags & CHARA_VS)) {
                gSingleSelect->flags |= CHARA_VS;
                gSingleSelect->vs = VS_START;
            }
            if (gSingleSelect->vs == 0) {
                if (gSingleSelect->time-- == 0) {
                    SingleSelect_Leave();
                    for (j = 0; j < SIDES; j++) {
                        if (gSingleSelect->chara[j] == CHARA_RANDOM) {
                            s32 idx;

                            srand((s32)func_00339410());
                            while (1) {
                                idx = rand() % gSingleSelect->listNum;
                                if (gSingleSelect->list[j][idx].id < CHARA_RANDOM) {
                                    gSingleSelect->chara[j] = gSingleSelect->list[j][idx].id;
                                    break;
                                }
                            }
                            if (gSingleSelect->list[j][idx].num) {
                                gSingleSelect->chara[j] =
                                    gSingleSelect->list[j][idx].list[rand() % gSingleSelect->list[j][idx].num];
                            }
                            gSingleSelect->color[j] = rand() % func_0024B6C8(gSingleSelect->chara[j]);
                        }
                    }
                    DUEL_GAME->idx[0][0] = IDX(0);
                    DUEL_GAME->idx[1][0] = IDX(1);
                    DUEL_GAME->type[0][0] = gSingleSelect->type[0];
                    DUEL_GAME->type[1][0] = gSingleSelect->type[1];
                    DUEL_GAME->color[0][0] = gSingleSelect->color[0];
                    DUEL_GAME->color[1][0] = gSingleSelect->color[1];
                    DUEL_GAME->chara[0][0] = gSingleSelect->chara[0];
                    DUEL_GAME->chara[1][0] = gSingleSelect->chara[1];
                    DUEL_GAME->form[0][0] = gSingleSelect->form[0];
                    DUEL_GAME->form[1][0] = gSingleSelect->form[1];
                }
            }
        } else if (gSingleSelect->cardState == 0) {
            SingleSelect_Control(&isOn);
        }
    }
end:
    if (isOn) {
        CharaInfo *info = gBattle->files.unk4;
        s32 chara[SIDES];

        Battle_ClearSetup();
        gBattle->flags = 0;
        if (gSingleSelect->kind == DUEL_PLAYERS) {
            gBattle->flags |= BATTLE_FLAG_SPLIT;
        }
        for (i = 0; i < SIDES; i++) {
            chara[i] = gSingleSelect->chara[i] * 9 + gSingleSelect->color[i];
        }
        switch (gSingleSelect->kind) {
            case DUEL_COM:
                Battle_SetSide(0, 1, 0, 0);
                Battle_SetSide(1, 1, 1, 0);
                break;
            case DUEL_PLAYERS:
                Battle_SetSide(0, 1, 0, 0);
                Battle_SetSide(1, 1, 0, 0);
                DUEL_GAME->option[0][0] = gSingleSelect->data[0].unk1094[0];
                DUEL_GAME->option[1][0] = gSingleSelect->data[1].unk1094[0];
                DUEL_GAME->option[0][1] = gSingleSelect->data[0].unk1094[1];
                DUEL_GAME->option[1][1] = gSingleSelect->data[1].unk1094[1];
                break;
            case DUEL_WATCH:
                Battle_SetSide(0, 1, 1, 0);
                Battle_SetSide(1, 1, 1, 0);
                break;
        }
        for (i = 0; i < SIDES; i++) {
            s32 value[8];
            u64 flags;
            s32 health;
            s32 logic;
            s32 k;

            if (gSingleSelect->flags & CHARA_CUSTOM(i)) {
                if (gGameWork->save[0] && gGameWork->save[1]) {
                    SaveData *save = gGameWork->save[i];

                    flags = Items_AddParams(gSingleSelect->item, gSingleSelect->param, save->chara[IDX(i)].item, value,
                                            20);
                    logic = save->chara[IDX(i)].unk1E;
                } else {
                    flags = Items_AddParams(gSingleSelect->item, gSingleSelect->param, gSaveData->chara[IDX(i)].item,
                                            value, 20);
                    logic = gSaveData->chara[IDX(i)].unk1E;
                }
                health = info[gSingleSelect->chara[i]].unk0 + func_0024B7F0(value[0]);
            } else {
                flags = 0;
                for (k = 0; k < 8; k++) {
                    value[k] = 1;
                }
                logic = 0;
                health = info[gSingleSelect->chara[i]].unk0;
            }
            Battle_SetMember(&Battle_GetSide(i)->member[0], chara[i], 0, DUEL_SAVE->level, logic,
                             DUEL_SAVE->unk814[i] ^ 1, value[0], value[1], value[2], value[3], value[4], value[5],
                             value[6], value[7], flags, health, health, info[gSingleSelect->chara[i]].unk4);
        }
    } else {
        gBattle->flags = 0;
    }
    if (gSingleSelect->kind == DUEL_PLAYERS) {
        *(SaveBlock *)gSaveData = gSingleSelect->data[0];
        *(SaveCharas *)gGameWork->unk4D0 = gSingleSelect->data[1].charas;
        *(SaveSkills *)gGameWork->unk4D4 = gSingleSelect->data[1].skills;
        gGameWork->save[0] = NULL;
        gGameWork->save[1] = NULL;
    }
    SingleSelect_Term();
    VifList_Reset();
    return isOn;
}
