#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_work.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "menu/duel_chara.h"
#include "menu/menu_files.h"
#include "menu/pass_screen.h"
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

/*
 * The choice of the characters for a duel, up to five for each side. In a duel of two players each has a list and a
 * controller, and the second player's list comes from the memory card in the second slot.
 */

#define SIDES 2
#define TEAM_MAX 5
#define ANIMS 6
#define FACES 134
#define TYPES 3
#define COLORS 6
#define COLOR_COLUMNS 3
#define FILE_CHARA 0x56B
#define PACKED_SIZE 0x17800
#define PORTRAIT_SIZE 0x20560
#define OWN_CHARAS 74 /* from here on: characters that the player has set up */
#define CHARA_RANDOM 130
#define LEAVE_TIME 15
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
    MoviePic *picture[22]; /* 0x11C: from the 10th and the 15th: the teams, from right to left */
    MoviePic *typePicture[6]; /* 0x174 */
    MoviePic *backPicture[4]; /* 0x18C */
    MoviePic *linePicture[SIDES][20]; /* 0x19C: from PIC_FACE the faces in this line of the list, from PIC_FACE_OLD the last ones */
    s32 loadSide; /* 0x23C */
    s32 flags;
    s32 column[SIDES][TEAM_MAX]; /* 0x244 */
    s32 row[SIDES][TEAM_MAX]; /* 0x26C */
    s32 form[SIDES][TEAM_MAX]; /* 0x294 */
    s32 type[SIDES]; /* 0x2BC */
    s32 color[SIDES]; /* 0x2C4 */
    s32 types[SIDES]; /* 0x2CC: how many there are to choose from */
    s32 colors[SIDES]; /* 0x2D4 */
    s32 num[SIDES]; /* 0x2DC: characters in the team */
    s32 chara[SIDES][TEAM_MAX]; /* 0x2E4 */
    s32 charaType[SIDES][TEAM_MAX]; /* 0x30C */
    s32 charaColor[SIDES][TEAM_MAX]; /* 0x334 */
    s32 listNum; /* 0x35C */
    CharaEntry *list[SIDES]; /* 0x360 */
    s32 entryNum;
    CharaEntry entry[SIDES][LIST_MAX]; /* 0x36C */
    s32 lastForm[SIDES][FACES]; /* 0x338C: the form chosen last for each character */
    s32 rows; /* 0x37BC */
    s32 vs; /* 0x37C0: VS_... */
    s32 loadState;
    s32 kind; /* 0x37C8: DUEL_... */
    s32 turn; /* the side that the first controller chooses for */
    s32 time; /* 0x37D0 */
    f32 alpha[SIDES];
    Item *item; /* 0x37DC */
    ItemParam *param;
    s32 message;
    s32 cardState; /* CARD_... */
    s32 wait;
    s32 answer; /* 0x37F0 */
    McSave save;
    SaveBlock data[SIDES]; /* 0x3C14 */
} DuelChara; /* 0xBC14 */

/* DuelChara.flags; those with a side stand once for each side. */
#define CHARA_CHANGED(side) (1 << (side))
#define CHARA_PICTURE(side) (0x40 << (side))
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

/* DuelChara.kind */
enum { DUEL_COM, DUEL_PLAYERS, DUEL_WATCH };

/* DuelChara.vs: the last part of the movie, before the screen is left. */
enum { VS_START = 1, VS_PLAY, VS_OVER };

enum { LOAD_START = 1, LOAD_WAIT, LOAD_UNPACK, LOAD_DONE, LOAD_AGAIN, LOAD_NEXT };

/* DuelChara.cardState */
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
    u8 unk3E0[0x28];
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

DuelChara *gDuelChara = NULL;

extern s32 D_003876AC;

s64 func_00339410(void);
void Text_Draw(void);
s32 Bgm_FadeOut(void);
s32 func_0024B6C8(u32 chara);              /* how many colours the player has for a character */
s32 func_0024B730(s32 chara, s32 other); /* whether both cannot be in one team (guess) */
s32 func_0024B7F0(s32 value);
s32 sprintf(char *dst, const char *format, ...); /* sprintf */

/* The member that is being chosen; once the team is complete, its last one. */
#define SLOT(side) (gDuelChara->flags & CHARA_DONE(side) ? gDuelChara->num[side] - 1 : gDuelChara->num[side])
#define COLUMN(side) gDuelChara->column[side][SLOT(side)]
#define ROW(side) gDuelChara->row[side][SLOT(side)]
#define FORM(side) gDuelChara->form[side][SLOT(side)]
#define IDX(side) (COLUMN(side) + ROW(side) * LIST_COLUMNS)
#define ENTRY(side) gDuelChara->list[side][IDX(side)]
#define LAST_FORM(side) gDuelChara->lastForm[side][ROW(side) * LIST_COLUMNS + COLUMN(side)]
/* The character that is shown for a side. */
#define GET_CHARA(id, side)                         \
    if (gDuelChara->flags & CHARA_DONE(side)) {     \
        id = gDuelChara->chara[side][SLOT(side)];   \
    } else {                                        \
        id = ENTRY(side).id;                        \
    }
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gDuelChara->faces, (id) + 1))

void DuelChara_SetFaces(s32 side) {
    ScreenTex *tex;
    s32 i;

    for (i = 0; i < LIST_COLUMNS; i++) {
        tex = FACE_TEX(gDuelChara->list[side][gDuelChara->row[side][gDuelChara->num[side]] * LIST_COLUMNS + i].id);
        gDuelChara->linePicture[side][PIC_FACE_OLD + i] = gDuelChara->linePicture[side][PIC_FACE + i];
        gDuelChara->linePicture[side][PIC_FACE + i] = TEX_PICTURE(tex, 0);
    }
}

void DuelChara_SetTeam(s32 side) {
    ScreenTex *tex;
    s32 last = side == 0 ? 14 : 19;
    s32 i;

    for (i = 0; i < TEAM_MAX; i++) {
        gDuelChara->picture[last - i] = NULL;
    }
    for (i = 0; i < gDuelChara->num[side]; i++) {
        tex = FACE_TEX(gDuelChara->chara[side][i]);
        gDuelChara->picture[last - i] = TEX_PICTURE(tex, 0);
    }
}

/* The lists once more, now that the other save data is there. */
void DuelChara_SetList(void) {
    s32 i;
    s32 j;

    gDuelChara->list[0] = (CharaEntry *)(ARCHIVE_PART(gDuelChara->archive, 11) + 1);
    gDuelChara->listNum = *ARCHIVE_PART(gDuelChara->archive, 11);
    CharaList_Build(&gDuelChara->entryNum, gDuelChara->entry[0], &gDuelChara->listNum, gDuelChara->list);
    gDuelChara->listNum = gDuelChara->entryNum;
    gDuelChara->list[0] = gDuelChara->entry[0];
    gDuelChara->list[1] = gDuelChara->entry[1];
    gDuelChara->rows = gDuelChara->listNum / LIST_COLUMNS;
    if (gDuelChara->listNum % LIST_COLUMNS) {
        gDuelChara->rows++;
    }
    gDuelChara->flags &= ~CHARA_PICTURE(0);
    gDuelChara->flags &= ~CHARA_PICTURE(1);
    gDuelChara->loadState = LOAD_START;
    gDuelChara->loadSide = 0;
    gDuelChara->flags |= CHARA_CHANGED(1);
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < TEAM_MAX; j++) {
            DUEL_GAME->idx[i][j] = i;
            DUEL_GAME->type[i][j] = 0;
            DUEL_GAME->form[i][j] = 0;
            DUEL_GAME->color[i][j] = 0;
            gDuelChara->column[i][j] = DUEL_GAME->idx[i][0] % LIST_COLUMNS;
            gDuelChara->row[i][j] = DUEL_GAME->idx[i][0] / LIST_COLUMNS;
            gDuelChara->form[i][j] = DUEL_GAME->form[i][0];
            gDuelChara->charaType[i][j] = DUEL_GAME->type[i][0];
            gDuelChara->charaColor[i][j] = DUEL_GAME->color[i][0];
            LAST_FORM(i) = gDuelChara->form[i][0];
            gDuelChara->color[i] = 0;
            gDuelChara->type[i] = 0;
        }
        DuelChara_SetFaces(i);
    }
}

void DuelChara_Load(void) {
    ScreenTex *tex;
    s32 id;

    switch (gDuelChara->loadState) {
        case LOAD_AGAIN:
            if (gDuelChara->flags & CHARA_CHANGED(gDuelChara->loadSide ^ 1)) {
                gDuelChara->loadSide ^= 1;
            }
            gDuelChara->loadState = LOAD_NEXT;
            break;
        case LOAD_NEXT:
            if (gDuelChara->flags & CHARA_CHANGED(gDuelChara->loadSide)) {
                gDuelChara->flags ^= CHARA_CHANGED(gDuelChara->loadSide);
            }
            gDuelChara->loadState = LOAD_START;
            break;
        case LOAD_START:
            GET_CHARA(id, gDuelChara->loadSide);
            File_QueueAdd(id + FILE_CHARA, gDuelChara->packed[gDuelChara->loadSide], 1);
            File_QueueStep(1);
            gDuelChara->loadState = LOAD_WAIT;
            break;
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                gDuelChara->loadState = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK:
            func_002B24C8(gDuelChara->packed[gDuelChara->loadSide], gDuelChara->portrait[gDuelChara->loadSide], 0);
            tex = (ScreenTex *)gDuelChara->portrait[gDuelChara->loadSide];
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            if (gDuelChara->loadSide == 0) {
                gDuelChara->picture[2] = TEX_PICTURE(tex, 0);
            } else {
                gDuelChara->picture[3] = TEX_PICTURE(tex, 0);
            }
            gDuelChara->flags |= CHARA_PICTURE(gDuelChara->loadSide);
            if (gDuelChara->flags & CHARA_CHANGED(gDuelChara->loadSide ^ 1)) {
                gDuelChara->loadSide ^= 1;
                gDuelChara->loadState = LOAD_NEXT;
            } else {
                gDuelChara->loadState = LOAD_DONE;
            }
            break;
        case LOAD_DONE:
            if (gDuelChara->flags & CHARA_CHANGED(0)) {
                gDuelChara->loadSide = 0;
                gDuelChara->loadState = LOAD_NEXT;
            } else if (gDuelChara->flags & CHARA_CHANGED(1)) {
                gDuelChara->loadSide = 1;
                gDuelChara->loadState = LOAD_NEXT;
            }
            break;
    }
}

void DuelChara_Change(s32 side) {
    if (gDuelChara->flags & CHARA_PICTURE(side)) {
        gDuelChara->flags ^= CHARA_PICTURE(side);
    } else if (gDuelChara->loadSide == side) {
        gDuelChara->loadState = LOAD_AGAIN;
    }
    gDuelChara->flags |= CHARA_CHANGED(side);
}

void DuelChara_SetForm(s32 side) {
    ScreenTex *tex;

    ENTRY(side).id = ENTRY(side).list[FORM(side)];
    tex = FACE_TEX(ENTRY(side).id);
    gDuelChara->linePicture[side][PIC_FACE + gDuelChara->column[side][gDuelChara->num[side]]] = TEX_PICTURE(tex, 0);
    LAST_FORM(side) = FORM(side);
}

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gDuelChara->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void DuelChara_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;
    s32 j;

    gDuelChara = Mem_Alloc(sizeof(DuelChara));
    memset(gDuelChara, 0, sizeof(DuelChara));
    gDuelChara->file = ARCHIVE_PART(gDuelFile, part);
    gDuelChara->archive = func_002B24C8(gDuelChara->file, NULL, 0);
    gDuelChara->kind = DUEL_GAME->kind;
    LOAD_TEX(3);
    gDuelChara->back = (PictureTex *)tex;
    LOAD_TEX(10);
    gDuelChara->picture[20] = TEX_PICTURE(tex, 0);
    gDuelChara->picture[21] = TEX_PICTURE(tex, 1);
    LOAD_TEX(4);
    gDuelChara->picture[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gDuelChara->picture[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(24);
    gDuelChara->picture[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(32);
    gDuelChara->picture[0] = TEX_PICTURE(tex, 0);
    movie = &gDuelChara->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gDuelChara->archive, 31), gDuelChara->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(5);
    gDuelChara->typePicture[0] = TEX_PICTURE(tex, 0);
    gDuelChara->typePicture[1] = TEX_PICTURE(tex, 1);
    gDuelChara->typePicture[2] = TEX_PICTURE(tex, 2);
    LOAD_TEX(30);
    gDuelChara->typePicture[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(29);
    gDuelChara->typePicture[4] = TEX_PICTURE(tex, 0);
    gDuelChara->typePicture[5] = TEX_PICTURE(tex, 1);
    movie = &gDuelChara->movie[4];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gDuelChara->archive, 8), gDuelChara->typePicture);
    Movie_SetRate(movie, 60);
    movie = &gDuelChara->movie[5];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gDuelChara->archive, 9), gDuelChara->typePicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(15);
    gDuelChara->backPicture[0] = TEX_PICTURE(tex, 0);
    gDuelChara->backPicture[2] = TEX_PICTURE(tex, 1);
    gDuelChara->backPicture[1] = TEX_PICTURE(tex, 2);
    gDuelChara->backPicture[3] = TEX_PICTURE(tex, 3);
    movie = &gDuelChara->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gDuelChara->archive, 16), gDuelChara->backPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(20);
    gDuelChara->linePicture[0][2] = TEX_PICTURE(tex, 0);
    gDuelChara->linePicture[0][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(22);
    gDuelChara->linePicture[1][2] = TEX_PICTURE(tex, 0);
    gDuelChara->linePicture[1][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    gDuelChara->linePicture[0][1] = TEX_PICTURE(tex, 0);
    gDuelChara->linePicture[1][1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(17);
    gDuelChara->linePicture[0][11] = TEX_PICTURE(tex, 0);
    gDuelChara->linePicture[0][12] = TEX_PICTURE(tex, 1);
    gDuelChara->linePicture[0][10] = TEX_PICTURE(tex, 2);
    gDuelChara->linePicture[1][11] = TEX_PICTURE(tex, 0);
    gDuelChara->linePicture[1][12] = TEX_PICTURE(tex, 1);
    gDuelChara->linePicture[1][10] = TEX_PICTURE(tex, 2);
    movie = &gDuelChara->movie[2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gDuelChara->archive, 19), gDuelChara->linePicture[0]);
    Movie_SetRate(movie, 60);
    movie = &gDuelChara->movie[3];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gDuelChara->archive, 21), gDuelChara->linePicture[1]);
    Movie_SetRate(movie, 60);
    gDuelChara->texts = ARCHIVE_PART(gDuelChara->archive, 28);
    YesNo_Init(ARCHIVE_PART(gDuelChara->archive, 27), gDuelChara->texts);
    gDuelChara->message = -1;
    strcpy(gDuelChara->save.title, SAVE_TITLE);
    gDuelChara->save.titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gDuelChara->save, "DBZT2", -1, -1, 1);
    gDuelChara->data[0] = *(SaveBlock *)gSaveData;
    gDuelChara->data[1] = *(SaveBlock *)gSaveData;
    if (gDuelChara->kind == DUEL_PLAYERS) {
        if (gGameWork->flags & 0x1000) {
            Mc_GetInfoWait(CARD);
            if (gMcPort[CARD].type != CARD_PS2) {
                Mc_ResetStep();
                gDuelChara->cardState = 0;
                gGameWork->save[0] = (SaveData *)&gDuelChara->data[0];
                gGameWork->save[1] = (SaveData *)&gDuelChara->data[1];
            } else if (gMcPort[CARD].result != 0 && gMcPort[CARD].result != -1) {
                Mc_ResetStep();
                gDuelChara->cardState = 0;
                gGameWork->save[0] = (SaveData *)&gDuelChara->data[0];
                gGameWork->save[1] = (SaveData *)&gDuelChara->data[1];
            } else {
                gDuelChara->cardState = CARD_CHECK;
                YesNo_Move(0);
                YesNo_SetChoice(1);
                YesNo_SetSmall(1);
                YesNo_SetTitle(1);
                Mc_ResetStep();
                gDuelChara->wait = CARD_TIME;
            }
        } else if (gGameWork->flags & 0x2000) {
            gDuelChara->data[1].charas = *(SaveCharas *)gGameWork->unk4D0;
            gDuelChara->data[1].skills = *(SaveSkills *)gGameWork->unk4D4;
            gGameWork->save[0] = (SaveData *)&gDuelChara->data[0];
            gGameWork->save[1] = (SaveData *)&gDuelChara->data[1];
        } else {
            gGameWork->save[0] = (SaveData *)&gDuelChara->data[0];
            gGameWork->save[1] = (SaveData *)&gDuelChara->data[1];
        }
        gGameWork->flags &= ~0x1000;
    } else {
        gGameWork->save[0] = NULL;
        gGameWork->save[1] = NULL;
    }
    gDuelChara->faces = func_002B24C8(ARCHIVE_PART(gDuelChara->archive, 1), NULL, 0);
    for (i = 0; i < FACES; i++) {
        tex = FACE_TEX(i);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gDuelChara->list[0] = (CharaEntry *)(ARCHIVE_PART(gDuelChara->archive, 11) + 1);
    gDuelChara->listNum = *ARCHIVE_PART(gDuelChara->archive, 11);
    CharaList_Build(&gDuelChara->entryNum, gDuelChara->entry[0], &gDuelChara->listNum, gDuelChara->list);
    gDuelChara->listNum = gDuelChara->entryNum;
    gDuelChara->list[0] = gDuelChara->entry[0];
    gDuelChara->list[1] = gDuelChara->entry[1];
    gDuelChara->rows = gDuelChara->listNum / LIST_COLUMNS;
    if (gDuelChara->listNum % LIST_COLUMNS) {
        gDuelChara->rows++;
    }
    gDuelChara->names = ARCHIVE_PART(gDuelChara->archive, 13);
    gDuelChara->forms = ARCHIVE_PART(gDuelChara->archive, 14);
    gDuelChara->item = (Item *)(ARCHIVE_PART(gDuelChara->archive, 26) + 1);
    gDuelChara->param = (ItemParam *)(ARCHIVE_PART(gDuelChara->archive, 25) + 1);
    gDuelChara->packed[0] = Mem_Alloc(PACKED_SIZE);
    gDuelChara->packed[1] = Mem_Alloc(PACKED_SIZE);
    gDuelChara->portrait[0] = Mem_Alloc(PORTRAIT_SIZE);
    gDuelChara->portrait[1] = Mem_Alloc(PORTRAIT_SIZE);
    gDuelChara->loadState = LOAD_START;
    gDuelChara->flags |= CHARA_CHANGED(1);
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < TEAM_MAX; j++) {
            if (!CharaList_IsChara(gDuelChara->list[i], DUEL_GAME->idx[i][j])) {
                DUEL_GAME->idx[i][j] = i;
                DUEL_GAME->type[i][j] = 0;
                DUEL_GAME->color[i][j] = 0;
                DUEL_GAME->form[i][j] = 0;
            }
        }
    }
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < TEAM_MAX; j++) {
            gDuelChara->column[i][j] = DUEL_GAME->idx[i][j] % LIST_COLUMNS;
            gDuelChara->row[i][j] = DUEL_GAME->idx[i][j] / LIST_COLUMNS;
            gDuelChara->charaType[i][j] = DUEL_GAME->type[i][j];
            gDuelChara->charaColor[i][j] = DUEL_GAME->color[i][j];
            gDuelChara->form[i][j] = DUEL_GAME->form[i][j];
            gDuelChara->lastForm[i][gDuelChara->row[i][j] * LIST_COLUMNS + gDuelChara->column[i][j]] =
                gDuelChara->form[i][j];
        }
        gDuelChara->type[i] = 0;
        gDuelChara->color[i] = 0;
        DuelChara_SetFaces(i);
    }
    for (i = 0; i < SIDES; i++) {
        for (j = TEAM_MAX - 1; j >= 0; j--) {
            gDuelChara->list[i][gDuelChara->column[i][j] + gDuelChara->row[i][j] * LIST_COLUMNS].id =
                gDuelChara->list[i][gDuelChara->column[i][j] + gDuelChara->row[i][j] * LIST_COLUMNS]
                    .list[gDuelChara->form[i][j]];
        }
        DuelChara_SetFaces(i);
    }
}

void DuelChara_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gDuelChara->movie[i]);
    }
    Mem_Free(gDuelChara->faces);
    Mem_Free(gDuelChara->packed[0]);
    Mem_Free(gDuelChara->packed[1]);
    Mem_Free(gDuelChara->portrait[0]);
    Mem_Free(gDuelChara->portrait[1]);
    Mem_Free(gDuelChara->archive);
    Mem_Free(gDuelChara);
}

/* What has the pad: the list, the window with the types, or nothing any more. */
enum { FOCUS_LIST, FOCUS_TYPE, FOCUS_NONE };

void DuelChara_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;
    s32 j;

    Picture_Draw(gDuelChara->back, 0, 0x80);
    movie = &gDuelChara->movie[1];
    for (i = 0; i < SIDES; i++) {
        if (gDuelChara->flags & CHARA_PICTURE(i)) {
            gDuelChara->alpha[i] += 0.075f;
            if (gDuelChara->alpha[i] >= 1.0f) {
                gDuelChara->alpha[i] = 1.0f;
            }
        } else {
            gDuelChara->alpha[i] = 0.0f;
        }
        Movie_FindClip(movie, i == 0 ? "mc_single_chara_l" : "mc_single_chara_r", &ref);
        Movie_SetClipAlpha(movie, &ref, gDuelChara->alpha[i]);
    }
    for (i = 0; i < SIDES; i++) {
        s32 id;

        GET_CHARA(id, i);
        if (IDX(i) >= OWN_CHARAS) {
            id = CHARA_84;
        }
        Movie_FindClip(movie, i ? "mc_name_text_l" : "mc_name_text_r", &ref);
        ScreenText_DrawFit225(movie, &ref, 0, 0, gDuelChara->names, id, i ? 0 : 2);
        Movie_FindClip(movie, i ? "mc_form_text_l" : "mc_form_text_r", &ref);
        ScreenText_DrawFit212(movie, &ref, 0, 0, gDuelChara->forms, id, i ? 0 : 2);
    }
    Movie_FindClip(movie, "mc_name_plate_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    {
        char name[32];
        MovieRect rect;

        for (i = 0; i < SIDES; i++) {
            for (j = 0; j < TEAM_MAX; j++) {
                sprintf(name, i ? "mc_free_chara_plate_green%d" : "mc_free_chara_plate_red%d", j + 1);
                Movie_FindClip(movie, name, &ref);
                if (j == TEAM_MAX - 1) {
                    rect.top = 160;
                    rect.bottom = 240;
                    rect.left = i * 64;
                    rect.right = i * 64 + 64;
                } else {
                    rect.top = i * 80;
                    rect.bottom = i * 80 + 80;
                    rect.left = j * 64;
                    rect.right = j * 64 + 64;
                }
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
    }
    {
        MovieRect rects[TYPES] = { { 0, 0, 256, 32 }, { 0, 32, 256, 64 }, { 0, 64, 256, 92 } };
        char names[TYPES][0xFF] = { "mc_type_text_normal", "mc_type_text_custom", "mc_type_text_evoz" };
        MovieRef chosen;

        for (i = 0; i < SIDES; i++) {
            movie = &gDuelChara->movie[4 + i];
            Movie_SetPos(movie, 0, 166);
            Movie_FindClip(movie, "mc_type_text_onanime", &chosen);
            Movie_SetClipPos(movie, &chosen, 0, gDuelChara->type[i] * 22);
            Movie_FindClip(movie, names[gDuelChara->type[i]], &ref);
            Movie_SetClipAlpha(movie, &chosen, Movie_GetClipAlpha(movie, &ref));
            Movie_FindClip(movie, "type_text_on", &ref);
            Movie_SetClipRect(movie, &ref, &rects[gDuelChara->type[i]]);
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
            movie = &gDuelChara->movie[4 + i];
            pos[0] = gDuelChara->colors[i] < 3 ? 25 : 0;
            pos[1] = gDuelChara->colors[i] < 4 ? 14 : 0;
            Movie_FindClip(movie, "mc_select_color_on", &color);
            Movie_SetClipPos(movie, &color, pos[0] + gDuelChara->color[i] % COLOR_COLUMNS * 50,
                             pos[1] + gDuelChara->color[i] / COLOR_COLUMNS * 28);
            Movie_SetClipRect(movie, &color, &rects[gDuelChara->color[i]]);
            for (j = 0; j < COLORS; j++) {
                sprintf(name, "mc_select_color_off_%d", j + 1);
                Movie_FindClip(movie, name, &color);
                Movie_SetClipRect(movie, &color, &rects[j]);
                Movie_SetClipPos(movie, &color, pos[0], pos[1]);
                if (j < gDuelChara->colors[i]) {
                    Movie_ChangeClip(movie, &color, MOVIE_CLIP_SHOW);
                } else {
                    Movie_ChangeClip(movie, &color, MOVIE_CLIP_HIDE);
                }
                if (j == gDuelChara->color[i]) {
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

        movie = &gDuelChara->movie[2 + i];
        Movie_SetPos(movie, 0, i ? 0x16C : 0x18);
        if (gDuelChara->flags & CHARA_TYPE(i)) {
            focus[i] = FOCUS_TYPE;
        }
        if (gDuelChara->flags & CHARA_READY(i)) {
            focus[i] = FOCUS_NONE;
        }
        if (gDuelChara->kind != DUEL_PLAYERS) {
            if (!(gDuelChara->flags & CHARA_READY(0))) {
                focus[1] = FOCUS_NONE;
            }
        }
        n = 0;
        switch (gDuelChara->kind) {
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
        Movie_SetClipPos(movie, &ref, gDuelChara->column[i][gDuelChara->num[i]] * 60, 0);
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
        Movie_SetClipPos(movie, &ref, gDuelChara->column[i][gDuelChara->num[i]] * 60, 0);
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
        if (gDuelChara->rows > 1) {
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
        if (gDuelChara->rows > 1) {
            MovieRect down = { 0, 32, 32, 64 };

            Movie_FindClip(movie, "mc_chara_select_yazurushi_down", &ref);
            Movie_SetClipRect(movie, &ref, &down);
        }
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gDuelChara->movie[i]);
    }
}

void DuelChara_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gDuelChara->movie[i]);
    }
    switch (gDuelChara->vs) {
        case VS_START:
            Movie_GotoLabel(&gDuelChara->movie[1], "fr_vs");
            gDuelChara->vs++;
            /* fallthrough */
        case VS_PLAY:
            if (Movie_GetFlags(&gDuelChara->movie[1]) & MOVIE_END) {
                gDuelChara->vs++;
            }
            break;
        case VS_OVER:
            gDuelChara->vs = 0;
            break;
    }
}

#define SIDE (i + gDuelChara->turn)
#define COLOR gDuelChara->color[SIDE]
#define TYPE gDuelChara->type[SIDE]
#define NUM gDuelChara->num[SIDE]
#define HAS_FLAG(FLAG) (gDuelChara->flags & FLAG(SIDE))
#define CLEAR_FLAG(FLAG)                 \
    if (HAS_FLAG(FLAG)) {                \
        gDuelChara->flags ^= FLAG(SIDE); \
    }

/* The team is complete. */
#define END_TEAM()                                                  \
    Movie_GotoLabel(&gDuelChara->movie[2 + SIDE], "fr_out");        \
    gDuelChara->flags |= CHARA_READY(SIDE);                         \
    gDuelChara->flags |= CHARA_DONE(SIDE);                          \
    gDuelChara->time = LEAVE_TIME

#define NEXT_SIDE()                         \
    if (gDuelChara->kind != DUEL_PLAYERS) { \
        gDuelChara->turn = 1;               \
    }

#define NEXT_MEMBER()               \
    NUM++;                          \
    DuelChara_SetTeam(SIDE);        \
    if (NUM == TEAM_MAX) {          \
        END_TEAM();                 \
        NEXT_SIDE();                \
    } else {                        \
        DuelChara_SetForm(SIDE);    \
        DuelChara_Change(SIDE);     \
        DuelChara_SetFaces(SIDE);   \
    }

/* The colour chosen last, if this character has it. */
#define SET_COLOR()                                         \
    gDuelChara->colors[SIDE] = func_0024B6C8(ENTRY(SIDE).id); \
    COLOR = gDuelChara->charaColor[SIDE][NUM];              \
    if (COLOR >= gDuelChara->colors[SIDE]) {                \
        COLOR = gDuelChara->colors[SIDE] - 1;               \
    }

/* A complete team is taken back. */
#define REOPEN_TEAM()                                \
    Movie_Reset(&gDuelChara->movie[2 + SIDE]);       \
    if (NUM == TEAM_MAX) {                           \
        NUM = TEAM_MAX - 1;                          \
        DuelChara_SetTeam(SIDE);                     \
    } else {                                         \
        DuelChara_Change(SIDE);                      \
    }                                                \
    CLEAR_FLAG(CHARA_COLOR);                         \
    CLEAR_FLAG(CHARA_TYPE);                          \
    CLEAR_FLAG(CHARA_CUSTOM);                        \
    CLEAR_FLAG(CHARA_READY);                         \
    CLEAR_FLAG(CHARA_DONE)

void DuelChara_Control(s32 *isOn) {
    s32 players = 0;
    s32 i;
    s32 j;
    s32 column;

    if (!Movie_TakesPad(&gDuelChara->movie[1])) {
        return;
    }
    switch (gDuelChara->kind) {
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
                    column = COLOR % COLOR_COLUMNS - 1;
                    if (column < 0) {
                        column = COLOR_COLUMNS - 1;
                    }
                    COLOR = COLOR - COLOR % COLOR_COLUMNS + column;
                    if (COLOR >= gDuelChara->colors[SIDE]) {
                        COLOR = gDuelChara->colors[SIDE] - 1;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else {
                DuelChara_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveLeft(gDuelChara->list[SIDE], &gDuelChara->column[SIDE][NUM], ROW(SIDE));
                FORM(SIDE) = LAST_FORM(SIDE);
                PLAY_SE(SE_COLUMN);
            }
        } else if ((gPad[i].repeat & PAD_RIGHT) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    column = COLOR % COLOR_COLUMNS + 1;
                    COLOR = COLOR - COLOR % COLOR_COLUMNS + column % COLOR_COLUMNS;
                    if (COLOR >= gDuelChara->colors[SIDE]) {
                        COLOR = COLOR - COLOR % COLOR_COLUMNS;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else {
                DuelChara_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveRight(gDuelChara->list[SIDE], &gDuelChara->column[SIDE][NUM], ROW(SIDE));
                FORM(SIDE) = LAST_FORM(SIDE);
                PLAY_SE(SE_COLUMN);
            }
        } else if ((gPad[i].repeat & PAD_UP) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    COLOR -= COLOR_COLUMNS;
                    if (COLOR < 0) {
                        COLOR += COLORS;
                        while (COLOR >= gDuelChara->colors[SIDE]) {
                            COLOR -= COLOR_COLUMNS;
                        }
                    }
                    if (gDuelChara->colors[SIDE] > COLOR_COLUMNS) {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    TYPE--;
                    if (TYPE < 0) {
                        TYPE = gDuelChara->types[SIDE] - 1;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (gDuelChara->rows > 1) {
                DuelChara_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveUp(gDuelChara->list[SIDE], &gDuelChara->column[SIDE][NUM], &ROW(SIDE), gDuelChara->rows);
                FORM(SIDE) = LAST_FORM(SIDE);
                DuelChara_SetFaces(SIDE);
                Movie_GotoLabel(&gDuelChara->movie[2 + SIDE], "fr_reel_up");
                PLAY_SE_1(2);
            }
        } else if ((gPad[i].repeat & PAD_DOWN) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    COLOR += COLOR_COLUMNS;
                    if (COLOR >= gDuelChara->colors[SIDE]) {
                        COLOR %= COLOR_COLUMNS;
                    }
                    if (gDuelChara->colors[SIDE] > COLOR_COLUMNS) {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    TYPE++;
                    if (TYPE > gDuelChara->types[SIDE] - 1) {
                        TYPE = 0;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (gDuelChara->rows > 1) {
                DuelChara_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveDown(gDuelChara->list[SIDE], &gDuelChara->column[SIDE][NUM], &ROW(SIDE),
                                   gDuelChara->rows);
                FORM(SIDE) = LAST_FORM(SIDE);
                DuelChara_SetFaces(SIDE);
                Movie_GotoLabel(&gDuelChara->movie[2 + SIDE], "fr_reel_down");
                PLAY_SE_1(2);
            }
        } else if ((gPad[i].repeat & PAD_L1) && !HAS_FLAG(CHARA_READY)) {
            if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
                DuelChara_Change(SIDE);
                FORM(SIDE)--;
                if (FORM(SIDE) < 0) {
                    FORM(SIDE) = ENTRY(SIDE).num - 1;
                }
                LAST_FORM(SIDE) = FORM(SIDE);
                DuelChara_SetForm(SIDE);
                PLAY_SE(SE_MOVE);
            }
        } else if ((gPad[i].repeat & PAD_R1) && !HAS_FLAG(CHARA_READY)) {
            if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
                DuelChara_Change(SIDE);
                FORM(SIDE)++;
                if (FORM(SIDE) > ENTRY(SIDE).num - 1) {
                    FORM(SIDE) = 0;
                }
                LAST_FORM(SIDE) = FORM(SIDE);
                DuelChara_SetForm(SIDE);
                PLAY_SE(SE_MOVE);
            }
        } else if ((gPad[i].pressed & PAD_SQUARE) && !HAS_FLAG(CHARA_READY)) {
            if (!HAS_FLAG(CHARA_TYPE)) {
                if (NUM != 0) {
                    END_TEAM();
                    DuelChara_Change(SIDE);
                    NEXT_SIDE();
                    PLAY_SE(SE_OK);
                } else {
                    PLAY_SE(SE_NO);
                }
            }
        } else if ((gPad[i].pressed & PAD_CROSS) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    PLAY_SE(SE_OK);
                    CLEAR_FLAG(CHARA_TYPE);
                    CLEAR_FLAG(CHARA_COLOR);
                    Movie_GotoLabel(&gDuelChara->movie[4 + SIDE], "fr_color_select_out");
                    gDuelChara->chara[SIDE][NUM] = ENTRY(SIDE).id;
                    gDuelChara->charaType[SIDE][NUM] = TYPE;
                    gDuelChara->charaColor[SIDE][NUM] = COLOR;
                    NEXT_MEMBER();
                } else {
                    switch (TYPE) {
                        case TYPE_CUSTOM:
                            gDuelChara->flags |= CHARA_CUSTOM(SIDE);
                            /* fallthrough */
                        case TYPE_NORMAL:
                            PLAY_SE(SE_OK);
                            if (ENTRY(SIDE).id == CHARA_RANDOM) {
                                s32 id;
                                s32 idx;
                                s32 isBad;

                                /* Somebody by chance. */
                                CLEAR_FLAG(CHARA_TYPE);
                                CLEAR_FLAG(CHARA_COLOR);
                                Movie_GotoLabel(&gDuelChara->movie[4 + SIDE], "fr_type_out");
                                srand((s32)func_00339410());
                                do {
                                    isBad = 0;
                                    while (1) {
                                        idx = rand() % gDuelChara->listNum;
                                        if (gDuelChara->list[SIDE][idx].id < CHARA_RANDOM) {
                                            id = gDuelChara->list[SIDE][idx].id;
                                            break;
                                        }
                                    }
                                    if (gDuelChara->list[SIDE][idx].num) {
                                        j = rand() % gDuelChara->list[SIDE][idx].num;
                                        id = gDuelChara->list[SIDE][idx].list[j];
                                    }
                                    for (j = 0; j < NUM; j++) {
                                        if (func_0024B730(id, gDuelChara->chara[SIDE][j])) {
                                            isBad = 1;
                                        }
                                    }
                                } while (isBad);
                                gDuelChara->chara[SIDE][NUM] = id;
                                gDuelChara->charaType[SIDE][NUM] = TYPE;
                                gDuelChara->charaColor[SIDE][NUM] = rand() % func_0024B6C8(id);
                                NEXT_MEMBER();
                            } else {
                                gDuelChara->flags |= CHARA_COLOR(SIDE);
                                Movie_GotoLabel(&gDuelChara->movie[4 + SIDE], "fr_color_select");
                                SET_COLOR();
                            }
                            break;
                        case TYPE_EDIT:
                            if (ENTRY(SIDE).id == CHARA_RANDOM) {
                                PLAY_SE(SE_NO);
                            } else if (!(gDuelChara->flags & CHARA_ANY_EDIT)) {
                                gDuelChara->flags |= CHARA_EDIT(SIDE);
                                PLAY_SE(SE_OK);
                            }
                            break;
                    }
                }
            } else {
                s32 isBad = 0;

                if (ENTRY(SIDE).id != CHARA_RANDOM) {
                    for (j = 0; j < NUM; j++) {
                        if (func_0024B730(ENTRY(SIDE).id, gDuelChara->chara[SIDE][j])) {
                            isBad = 1;
                        }
                    }
                }
                if (isBad) {
                    PLAY_SE(SE_NO);
                } else {
                    gDuelChara->flags |= CHARA_TYPE(SIDE);
                    TYPE = gDuelChara->charaType[SIDE][NUM];
                    if (IDX(SIDE) >= OWN_CHARAS) {
                        gDuelChara->flags |= CHARA_CUSTOM(SIDE);
                        gDuelChara->flags |= CHARA_TYPE(SIDE);
                        gDuelChara->flags |= CHARA_COLOR(SIDE);
                        TYPE = TYPE_CUSTOM;
                        Movie_GotoLabel(&gDuelChara->movie[4 + SIDE], "fr_color_select_in");
                        SET_COLOR();
                        PLAY_SE(SE_OK);
                    } else {
                        if (ENTRY(SIDE).id == CHARA_RANDOM) {
                            gDuelChara->types[SIDE] = 2;
                            if (TYPE == TYPE_EDIT) {
                                TYPE = TYPE_NORMAL;
                            }
                        } else {
                            gDuelChara->types[SIDE] = TYPES;
                        }
                        Movie_GotoLabel(&gDuelChara->movie[4 + SIDE], "fr_type_in");
                        PLAY_SE_1(0);
                    }
                }
            }
        } else if (gPad[i].pressed & PAD_TRIANGLE) {
            if (HAS_FLAG(CHARA_TYPE)) {
                gDuelChara->flags ^= CHARA_TYPE(SIDE);
                if (HAS_FLAG(CHARA_COLOR)) {
                    Movie_GotoLabel(&gDuelChara->movie[4 + SIDE], "fr_color_select_out");
                } else {
                    Movie_GotoLabel(&gDuelChara->movie[4 + SIDE], "fr_type_out");
                }
                CLEAR_FLAG(CHARA_COLOR);
                CLEAR_FLAG(CHARA_CUSTOM);
                PLAY_SE(SE_BACK);
            } else if (HAS_FLAG(CHARA_DONE)) {
                REOPEN_TEAM();
                PLAY_SE(SE_BACK);
            } else if (NUM != 0) {
                NUM--;
                DuelChara_SetForm(SIDE);
                DuelChara_Change(SIDE);
                DuelChara_SetFaces(SIDE);
                DuelChara_SetTeam(SIDE);
                PLAY_SE(SE_BACK);
            } else {
                if (gDuelChara->kind != DUEL_PLAYERS) {
                    gDuelChara->turn = 0;
                }
                if (HAS_FLAG(CHARA_DONE)) {
                    REOPEN_TEAM();
                } else if (gDuelChara->loadState == LOAD_DONE) {
                    ScreenFade_Out(0, 0, 0);
                    *isOn = 0;
                }
                PLAY_SE(SE_BACK);
            }
        }
    }
}

#define EDIT_SIDE (gGameWork->edit.flags & GAME_EDIT_SIDE_2 ? 1 : 0)

/* Goes to the character edit screen and back. */
void DuelChara_Edit(void) {
    s32 isEditing = 1;
    s32 kind;

    if (!(gDuelChara->flags & CHARA_EDIT_LOAD)) {
        gDuelChara->flags |= CHARA_EDIT_LOAD;
        File_LoadStep(gGameWork->fileBase + 0xE, 0, 1);
        ScreenFade_Out(0, 0, 0);
    } else if (!(gDuelChara->flags & CHARA_EDIT_OPEN)) {
        D_003876AC = (s32)File_LoadStep(0, 0, 0);
        if (D_003876AC != 0) {
            gDuelChara->flags |= CHARA_EDIT_OPEN;
            if (gDuelChara->flags & CHARA_EDIT(0)) {
                if (gDuelChara->kind == DUEL_WATCH) {
                    gGameWork->edit.flags |= GAME_EDIT_LOGIC;
                }
            } else if (gDuelChara->flags & CHARA_EDIT(1)) {
                if (gDuelChara->kind == DUEL_PLAYERS) {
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
            if (gDuelChara->flags & CHARA_EDIT(0)) {
                gDuelChara->flags ^= CHARA_EDIT(0);
            } else if (gDuelChara->flags & CHARA_EDIT(1)) {
                gDuelChara->flags ^= CHARA_EDIT(1);
            }
            gDuelChara->flags &= ~CHARA_EDIT_LOAD;
            gDuelChara->flags &= ~CHARA_EDIT_OPEN;
            gGameWork->edit.flags &= ~GAME_EDIT_PAD_2;
            gGameWork->edit.flags &= ~GAME_EDIT_SIDE_2;
            gGameWork->edit.flags &= ~GAME_EDIT_LOGIC;
            ScreenFade_In(0, 0, 0);
            Mem_Free((void *)D_003876AC);
            D_003876AC = 0;
            YesNo_Init(ARCHIVE_PART(gDuelChara->archive, 27), gDuelChara->texts);
        }
    }
}

#define SET_CARD(state)              \
    gDuelChara->cardState = (state); \
    gDuelChara->wait = CARD_TIME

/* Reads the save data of the card in the second slot. */
void DuelChara_StepCard(void) {
    if (gDuelChara->cardState == 0) {
        return;
    }
    switch (gDuelChara->cardState) {
        case CARD_CHECK:
            YesNo_SetQuestion(0);
            gDuelChara->message = 0x22;
            YesNo_Control(0);
            if (--gDuelChara->wait >= 0) {
                if (Mc_GetInfo(CARD) && gDuelChara->wait <= 0) {
                    if (gMcPort[CARD].type != CARD_PS2) {
                        SET_CARD(CARD_NO_CARD);
                    } else if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_NO_CARD);
                    }
                }
            } else if (!Mc_CheckFiles(CARD, &gDuelChara->save)) {
                if (gMcPort[CARD].type != CARD_PS2) {
                    SET_CARD(CARD_NO_CARD);
                } else if (Mc_IsError(gMcPort[CARD].result)) {
                    SET_CARD(CARD_NO_CARD);
                } else if (gMcPort[CARD].result < 0) {
                    gDuelChara->cardState = CARD_NO_FILES;
                }
            } else {
                gDuelChara->wait = CARD_TIME;
                gDuelChara->cardState = CARD_READ;
            }
            break;
        case CARD_NO_FILES:
            YesNo_SetQuestion(0);
            gDuelChara->message = 0x22;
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
            gDuelChara->message = 8;
            if (--gDuelChara->wait >= 0) {
                if (Mc_GetInfo(CARD)) {
                    if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_READ_ERROR);
                    }
                }
            } else if (!Mc_Read(CARD, &gDuelChara->data[1], SAVE_SIZE, &gDuelChara->save)) {
                if (gMcPort[CARD].result < 0) {
                    SET_CARD(CARD_READ_ERROR);
                }
            } else if (gMcPort[CARD].flags & MC_SIZE_WRONG) {
                SET_CARD(CARD_BROKEN);
            } else if (Mc_Checksum((u32 *)&gDuelChara->data[1], SAVE_SIZE, 0)) {
                SET_CARD(CARD_BROKEN);
            } else {
                gGameWork->save[0] = (SaveData *)&gDuelChara->data[0];
                gGameWork->save[1] = (SaveData *)&gDuelChara->data[1];
                gGameWork->flags |= 0x2000;
                SET_CARD(CARD_READ_OVER);
            }
            break;
        case CARD_READ_OVER:
            YesNo_SetQuestion(0);
            gDuelChara->message = 10;
            if (--gDuelChara->wait < 0) {
                DuelChara_SetList();
                gDuelChara->cardState = CARD_CLOSE;
            }
            break;
        case CARD_READ_ERROR:
            YesNo_SetQuestion(0);
            gDuelChara->message = 9;
            if (--gDuelChara->wait < 0) {
                gDuelChara->cardState = CARD_ASK;
            }
            break;
        case CARD_BROKEN:
            YesNo_SetQuestion(0);
            gDuelChara->message = 0x19;
            if (--gDuelChara->wait < 0) {
                gDuelChara->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_CARD:
            YesNo_SetQuestion(0);
            gDuelChara->message = 5;
            if (--gDuelChara->wait < 0) {
                gDuelChara->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_SAVE:
            YesNo_SetQuestion(0);
            gDuelChara->message = 7;
            if (--gDuelChara->wait < 0) {
                gDuelChara->cardState = CARD_ASK;
            }
            break;
        case CARD_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            gDuelChara->cardState = CARD_CLOSING;
            break;
        case CARD_CLOSING:
            YesNo_SetQuestion(0);
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gDuelChara->cardState = 0;
                Mc_ResetStep();
            }
            break;
        case CARD_ASK:
            YesNo_SetQuestion(1);
            gDuelChara->message = 0x30;
            if (gDuelChara->answer > 0) {
                gDuelChara->cardState = CARD_CLOSE;
                gDuelChara->answer = 0;
            } else if (gDuelChara->answer < 0) {
                if (--gDuelChara->wait < 0) {
                    SET_CARD(CARD_CHECK);
                    gDuelChara->answer = 0;
                    Mc_ResetStep();
                }
            } else {
                gDuelChara->answer = YesNo_Control(0);
                gDuelChara->wait = 12;
            }
            break;
    }
    YesNo_SetMessage(gDuelChara->message);
    YesNo_Draw(1);
}

#define PLACE(i, j) (gDuelChara->column[i][j] + gDuelChara->row[i][j] * LIST_COLUMNS)

s32 DuelChara_Run(s32 part) {
    s32 isOn = 1;
    s32 i;
    s32 j;

    DuelChara_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        DuelChara_Load();
        VifList_Send();
        Pad_UpdateSlow();
        Sound_Update();
        ScreenFade_Update();
        DuelChara_Step();
        DuelChara_Draw();
        Text_Draw();
        DuelChara_StepCard();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (gDuelChara->flags & CHARA_ANY_EDIT) {
            if (gDuelChara->loadState == LOAD_DONE) {
                DuelChara_Edit();
            }
        } else if (ScreenFade_IsOut()) {
            if (isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            if (gDuelChara->loadState != LOAD_DONE) {
                continue;
            }
            goto end;
        } else if ((gDuelChara->flags & CHARA_BOTH_DONE) == CHARA_BOTH_DONE) {
            if (!(gDuelChara->flags & CHARA_VS)) {
                gDuelChara->flags |= CHARA_VS;
                gDuelChara->vs = VS_START;
            }
            if (gDuelChara->vs == 0) {
                if (gDuelChara->time-- == 0) {
                    ScreenFade_Out(0, 0, 0);
                    for (i = 0; i < SIDES; i++) {
                        for (j = 0; j < TEAM_MAX; j++) {
                            DUEL_GAME->idx[i][j] = PLACE(i, j);
                            DUEL_GAME->type[i][j] = gDuelChara->charaType[i][j];
                            DUEL_GAME->color[i][j] = gDuelChara->charaColor[i][j];
                            DUEL_GAME->form[i][j] = gDuelChara->form[i][j];
                        }
                    }
                }
            }
        } else if (gDuelChara->cardState == 0) {
            DuelChara_Control(&isOn);
        }
    }
end:
    if (isOn) {
        CharaInfo *info = gBattle->files.unk4;
        s32 chara[SIDES][TEAM_MAX];

        Battle_ClearSetup();
        gBattle->flags = 0;
        if (gDuelChara->kind == DUEL_PLAYERS) {
            gBattle->flags |= BATTLE_FLAG_SPLIT;
        }
        for (i = 0; i < SIDES; i++) {
            for (j = 0; j < gDuelChara->num[i]; j++) {
                chara[i][j] = gDuelChara->chara[i][j] * 9 + gDuelChara->charaColor[i][j];
            }
        }
        switch (gDuelChara->kind) {
            case DUEL_COM:
                Battle_SetSide(0, gDuelChara->num[0], 0, 0);
                Battle_SetSide(1, gDuelChara->num[1], 1, 0);
                break;
            case DUEL_PLAYERS:
                Battle_SetSide(0, gDuelChara->num[0], 0, 0);
                Battle_SetSide(1, gDuelChara->num[1], 0, 0);
                DUEL_GAME->option[0][0] = gDuelChara->data[0].unk1094[0];
                DUEL_GAME->option[1][0] = gDuelChara->data[1].unk1094[0];
                DUEL_GAME->option[0][1] = gDuelChara->data[0].unk1094[1];
                DUEL_GAME->option[1][1] = gDuelChara->data[1].unk1094[1];
                break;
            case DUEL_WATCH:
                Battle_SetSide(0, gDuelChara->num[0], 1, 0);
                Battle_SetSide(1, gDuelChara->num[1], 1, 0);
                break;
        }
        for (i = 0; i < SIDES; i++) {
            BattleSide *side = Battle_GetSide(i);

            for (j = 0; j < gDuelChara->num[i]; j++) {
                s32 value[8];
                u64 flags;
                s32 health;
                s32 logic;
                s32 k;

                if (gDuelChara->charaType[i][j] == TYPE_CUSTOM) {
                    if (gGameWork->save[0] && gGameWork->save[1]) {
                        SaveData *save = gGameWork->save[i];

                        flags = Items_AddParams(gDuelChara->item, gDuelChara->param, save->chara[PLACE(i, j)].item,
                                                value, 20);
                        logic = save->chara[PLACE(i, j)].unk1E;
                    } else {
                        flags = Items_AddParams(gDuelChara->item, gDuelChara->param, gSaveData->chara[PLACE(i, j)].item,
                                                value, 20);
                        logic = gSaveData->chara[PLACE(i, j)].unk1E;
                    }
                    health = info[gDuelChara->chara[i][j]].unk0 + func_0024B7F0(value[0]);
                } else {
                    flags = 0;
                    for (k = 0; k < 8; k++) {
                        value[k] = 1;
                    }
                    logic = 0;
                    health = info[gDuelChara->chara[i][j]].unk0;
                }
                Battle_SetMember(&side->member[j], chara[i][j], 0, DUEL_SAVE->level, logic,
                                 DUEL_SAVE->unk814[i] ^ 1, value[0], value[1], value[2], value[3], value[4], value[5],
                                 value[6], value[7], flags, health, health, info[gDuelChara->chara[i][j]].unk4);
            }
        }
    } else {
        gBattle->flags = 0;
    }
    if (gDuelChara->kind == DUEL_PLAYERS) {
        *(SaveBlock *)gSaveData = gDuelChara->data[0];
        *(SaveCharas *)gGameWork->unk4D0 = gDuelChara->data[1].charas;
        *(SaveSkills *)gGameWork->unk4D4 = gDuelChara->data[1].skills;
        gGameWork->save[0] = NULL;
        gGameWork->save[1] = NULL;
    }
    DuelChara_Term();
    VifList_Reset();
    return isOn;
}
