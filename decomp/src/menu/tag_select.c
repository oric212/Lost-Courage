#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_work.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "menu/duel.h"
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
 * The choice of the characters for a duel with two on each side. In a duel of two players each has a list and a
 * controller, and the second player's list comes from the memory card in the second slot.
 */

#define SIDES 2
#define MEMBERS 2
#define GAME_MEMBERS 5 /* room in GameWork */
#define ANIMS 6
#define FACES 134
#define TYPES 3
#define COLORS 6
#define COLOR_COLUMNS 3
#define FILE_CHARA 0x5EE
#define PACKED_SIZE 0xB000
#define PORTRAIT_SIZE 0x10560
#define OWN_CHARAS 74 /* from here on: characters that the player has set up */
#define CHARA_RANDOM 130
#define LEAVE_TIME 15
#define CARD 1 /* the second slot */
#define CARD_PS2 2
#define CARD_TIME 120
#define PIC_FACE 3
#define PIC_FACE_OLD 13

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
    void *packed[SIDES][MEMBERS]; /* 8: the pictures of the characters, as they are loaded */
    u32 *portrait[SIDES][MEMBERS]; /* 0x18 */
    u32 *faces;                    /* 0x28 */
    u32 *names;
    u32 *forms; /* 0x30 */
    u32 *texts;
    Movie movie[ANIMS];       /* 0x38: behind, in front, the lists of both sides, their menus */
    PictureTex *back;         /* 0x128 */
    MoviePic *picture[12];    /* 0x12C: 1 and 2, 8 and 9: the members of both sides */
    MoviePic *typePicture[6]; /* 0x15C */
    MoviePic *backPicture[4]; /* 0x174 */
    /* 0x184: from PIC_FACE the faces in this line of the list, from PIC_FACE_OLD the last ones */
    MoviePic *linePicture[SIDES][20];
    s32 loadMember[SIDES];            /* 0x224 */
    s32 state[SIDES];                 /* 0x22C: MEMBER_... */
    s32 loadSide;
    s32 flags;
    s32 column[SIDES][MEMBERS]; /* 0x23C */
    s32 row[SIDES][MEMBERS];    /* 0x24C */
    s32 form[SIDES][MEMBERS];   /* 0x25C */
    s32 shown[SIDES][MEMBERS];  /* 0x26C: the characters whose names are written */
    s32 type[SIDES];            /* 0x27C */
    s32 color[SIDES];
    s32 types[SIDES]; /* 0x28C: how many there are to choose from */
    s32 colors[SIDES];
    s32 num[SIDES];                 /* 0x29C: characters chosen */
    s32 chara[SIDES][MEMBERS];      /* 0x2A4 */
    s32 charaType[SIDES][MEMBERS];  /* 0x2B4 */
    s32 charaColor[SIDES][MEMBERS]; /* 0x2C4 */
    s32 listNum;                    /* 0x2D4 */
    CharaEntry *list[SIDES];
    s32 entryNum;                      /* 0x2E0 */
    CharaEntry entry[SIDES][LIST_MAX]; /* 0x2E4 */
    s32 lastForm[SIDES][FACES];        /* 0x3304: the form chosen last for each character */
    s32 rows;                          /* 0x3734 */
    s32 vs;                            /* VS_... */
    s32 loadState;
    s32 kind; /* 0x3740: DUEL_1P_VS_COM and so on */
    s32 turn; /* the side that the first controller chooses for */
    s32 time;
    f32 alpha[SIDES][MEMBERS]; /* 0x374C */
    Item *item;                /* 0x375C */
    ItemParam *param;
    s32 message;
    s32 cardState; /* CARD_... */
    s32 wait;
    s32 answer; /* 0x3770 */
    McSave save;
    SaveBlock data[SIDES]; /* 0x3B94 */
} TagSelect; /* 0xBB94 */

/* TagSelect.state */
#define MEMBER_CHANGED(member) (1 << (member))
#define MEMBER_ANY_CHANGED 3
#define MEMBER_PICTURE(member) (0x40 << (member)) /* its picture is loaded */

/* TagSelect.flags; those with a side stand once for each side. */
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

/* TagSelect.vs: the last part of the movie, before the screen is left. */
enum { VS_START = 1, VS_PLAY, VS_OVER };

enum { LOAD_START = 1, LOAD_WAIT, LOAD_UNPACK, LOAD_DONE, LOAD_AGAIN, LOAD_NEXT };

/* TagSelect.cardState */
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
    s32 idx[SIDES][GAME_MEMBERS];  /* the characters' places in the list */
    s32 type[SIDES][GAME_MEMBERS]; /* 0x3B8 */
    u8 unk3E0[0x28];
    s32 form[SIDES][GAME_MEMBERS];  /* 0x408 */
    s32 color[SIDES][GAME_MEMBERS]; /* 0x430 */
    s32 kind;                       /* 0x458 */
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

#define SE_COLUMN 8
#define PLAY_SE_1(se) Sound_Play(1, se, 0x40, 0x40, 1)

TagSelect *gTagSelect = NULL;

extern s32 D_003876AC;

s64 func_00339410(void);
void Text_Draw(void);
s32 Bgm_FadeOut(void);
s32 func_0024B6C8(u32 chara); /* how many colours the player has for a character */
s32 func_0024B7F0(s32 value);
s32 sprintf(char *dst, const char *format, ...); /* sprintf */

/* The member that is being chosen; once both are, the second one. */
#define SLOT(side) (gTagSelect->num[side] < MEMBERS ? gTagSelect->num[side] : MEMBERS - 1)
#define COLUMN(side) gTagSelect->column[side][SLOT(side)]
#define ROW(side) gTagSelect->row[side][SLOT(side)]
#define FORM(side) gTagSelect->form[side][SLOT(side)]
#define IDX(side) (COLUMN(side) + ROW(side) * LIST_COLUMNS)
#define ENTRY(side) gTagSelect->list[side][IDX(side)]
#define LAST_FORM(side) gTagSelect->lastForm[side][ROW(side) * LIST_COLUMNS + COLUMN(side)]
#define PLACE(i, j) (gTagSelect->column[i][j] + gTagSelect->row[i][j] * LIST_COLUMNS)
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gTagSelect->faces, (id) + 1))

void TagSelect_SetFaces(s32 side) {
    ScreenTex *tex;
    s32 i;

    for (i = 0; i < LIST_COLUMNS; i++) {
        tex = FACE_TEX(gTagSelect->list[side][gTagSelect->row[side][gTagSelect->num[side]] * LIST_COLUMNS + i].id);
        gTagSelect->linePicture[side][PIC_FACE_OLD + i] = gTagSelect->linePicture[side][PIC_FACE + i];
        gTagSelect->linePicture[side][PIC_FACE + i] = TEX_PICTURE(tex, 0);
    }
}

/* The lists once more, now that the other save data is there. */
void TagSelect_SetList(void) {
    s32 i;
    s32 j;

    gTagSelect->list[0] = (CharaEntry *)(ARCHIVE_PART(gTagSelect->archive, 11) + 1);
    gTagSelect->listNum = *ARCHIVE_PART(gTagSelect->archive, 11);
    CharaList_Build(&gTagSelect->entryNum, gTagSelect->entry[0], &gTagSelect->listNum, gTagSelect->list);
    gTagSelect->listNum = gTagSelect->entryNum;
    gTagSelect->list[0] = gTagSelect->entry[0];
    gTagSelect->list[1] = gTagSelect->entry[1];
    gTagSelect->rows = gTagSelect->listNum / LIST_COLUMNS;
    if (gTagSelect->listNum % LIST_COLUMNS) {
        gTagSelect->rows++;
    }
    gTagSelect->state[0] = 0;
    gTagSelect->state[1] = 0;
    gTagSelect->loadState = LOAD_START;
    gTagSelect->loadMember[0] = 0;
    gTagSelect->loadMember[1] = 0;
    gTagSelect->loadSide = 0;
    gTagSelect->state[1] |= MEMBER_CHANGED(0);
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < MEMBERS; j++) {
            DUEL_GAME->idx[i][j] = i;
            DUEL_GAME->type[i][j] = 0;
            DUEL_GAME->form[i][j] = 0;
            DUEL_GAME->color[i][j] = 0;
            gTagSelect->column[i][j] = DUEL_GAME->idx[i][0] % LIST_COLUMNS;
            gTagSelect->row[i][j] = DUEL_GAME->idx[i][0] / LIST_COLUMNS;
            gTagSelect->form[i][j] = DUEL_GAME->form[i][0];
            gTagSelect->charaType[i][j] = DUEL_GAME->type[i][0];
            gTagSelect->charaColor[i][j] = DUEL_GAME->color[i][0];
            gTagSelect->lastForm[i][gTagSelect->row[i][j] * LIST_COLUMNS + gTagSelect->column[i][j]] =
                gTagSelect->form[i][0];
            gTagSelect->shown[i][j] = gTagSelect->list[i][PLACE(i, j)].id;
            gTagSelect->color[i] = 0;
            gTagSelect->type[i] = 0;
        }
        TagSelect_SetFaces(i);
    }
}

/* What is loaded at the moment. The first member of a side goes before the second one. */
#define LOAD_SIDE gTagSelect->loadSide
#define LOAD_MEMBER gTagSelect->loadMember[gTagSelect->loadSide]

void TagSelect_Load(void) {
    ScreenTex *tex;

    switch (gTagSelect->loadState) {
        case LOAD_AGAIN:
            if (gTagSelect->state[LOAD_SIDE ^ 1] & MEMBER_ANY_CHANGED) {
                LOAD_SIDE ^= 1;
            }
            if (gTagSelect->state[LOAD_SIDE] & MEMBER_CHANGED(0)) {
                LOAD_MEMBER = 0;
            } else if (gTagSelect->state[LOAD_SIDE] & MEMBER_CHANGED(1)) {
                LOAD_MEMBER = 1;
            }
            gTagSelect->loadState = LOAD_NEXT;
            break;
        case LOAD_NEXT:
            if (gTagSelect->state[LOAD_SIDE] & MEMBER_CHANGED(LOAD_MEMBER)) {
                gTagSelect->state[LOAD_SIDE] ^= MEMBER_CHANGED(LOAD_MEMBER);
            }
            gTagSelect->loadState = LOAD_START;
            break;
        case LOAD_START:
            File_QueueAdd(gTagSelect->list[LOAD_SIDE][PLACE(LOAD_SIDE, LOAD_MEMBER)].id + FILE_CHARA,
                          gTagSelect->packed[LOAD_SIDE][LOAD_MEMBER], 1);
            File_QueueStep(1);
            gTagSelect->loadState = LOAD_WAIT;
            break;
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                gTagSelect->loadState = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK:
            func_002B24C8(gTagSelect->packed[LOAD_SIDE][LOAD_MEMBER], gTagSelect->portrait[LOAD_SIDE][LOAD_MEMBER], 0);
            tex = (ScreenTex *)gTagSelect->portrait[LOAD_SIDE][LOAD_MEMBER];
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            if (LOAD_SIDE == 0) {
                gTagSelect->picture[LOAD_MEMBER ? 8 : 1] = TEX_PICTURE(tex, 0);
            } else {
                gTagSelect->picture[LOAD_MEMBER ? 9 : 2] = TEX_PICTURE(tex, 0);
            }
            if (LOAD_MEMBER == 0) {
                gTagSelect->state[LOAD_SIDE] |= MEMBER_PICTURE(0);
            } else if (gTagSelect->num[LOAD_SIDE] > 0) {
                gTagSelect->state[LOAD_SIDE] |= MEMBER_PICTURE(LOAD_MEMBER);
            }
            if (gTagSelect->state[LOAD_SIDE ^ 1] & MEMBER_ANY_CHANGED) {
                LOAD_SIDE ^= 1;
                gTagSelect->loadState = LOAD_NEXT;
                if (gTagSelect->state[LOAD_SIDE] & MEMBER_CHANGED(0)) {
                    LOAD_MEMBER = 0;
                } else {
                    LOAD_MEMBER = 1;
                }
            } else {
                gTagSelect->loadState = LOAD_DONE;
            }
            break;
        case LOAD_DONE:
            if (gTagSelect->state[0] & MEMBER_CHANGED(0)) {
                gTagSelect->loadSide = 0;
                gTagSelect->loadMember[0] = 0;
                gTagSelect->loadState = LOAD_NEXT;
            } else if (gTagSelect->state[1] & MEMBER_CHANGED(0)) {
                gTagSelect->loadSide = 1;
                gTagSelect->loadMember[1] = 0;
                gTagSelect->loadState = LOAD_NEXT;
            } else if (gTagSelect->state[0] & MEMBER_CHANGED(1)) {
                gTagSelect->loadSide = 0;
                gTagSelect->loadMember[0] = 1;
                gTagSelect->loadState = LOAD_NEXT;
            } else if (gTagSelect->state[1] & MEMBER_CHANGED(1)) {
                gTagSelect->loadSide = 1;
                gTagSelect->loadMember[1] = 1;
                gTagSelect->loadState = LOAD_NEXT;
            }
            break;
    }
}

void TagSelect_Change(s32 side) {
    if (gTagSelect->state[side] & MEMBER_PICTURE(gTagSelect->num[side])) {
        gTagSelect->state[side] ^= MEMBER_PICTURE(gTagSelect->num[side]);
    } else if (gTagSelect->loadSide == side && gTagSelect->loadMember[side] == gTagSelect->num[side]) {
        gTagSelect->loadState = LOAD_AGAIN;
    }
    gTagSelect->state[side] |= MEMBER_CHANGED(gTagSelect->num[side]);
}

void TagSelect_SetForm(s32 side) {
    ScreenTex *tex;

    ENTRY(side).id = ENTRY(side).list[FORM(side)];
    tex = FACE_TEX(ENTRY(side).id);
    gTagSelect->linePicture[side][PIC_FACE + gTagSelect->column[side][gTagSelect->num[side]]] = TEX_PICTURE(tex, 0);
    LAST_FORM(side) = FORM(side);
}

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gTagSelect->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void TagSelect_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;
    s32 j;

    gTagSelect = Mem_Alloc(sizeof(TagSelect));
    memset(gTagSelect, 0, sizeof(TagSelect));
    gTagSelect->file = ARCHIVE_PART(gDuelFile, part);
    gTagSelect->archive = func_002B24C8(gTagSelect->file, NULL, 0);
    gTagSelect->kind = DUEL_GAME->kind;
    LOAD_TEX(3);
    gTagSelect->back = (PictureTex *)tex;
    LOAD_TEX(10);
    gTagSelect->picture[10] = TEX_PICTURE(tex, 0);
    gTagSelect->picture[11] = TEX_PICTURE(tex, 1);
    LOAD_TEX(4);
    gTagSelect->picture[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gTagSelect->picture[3] = TEX_PICTURE(tex, 0);
    movie = &gTagSelect->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTagSelect->archive, 12), gTagSelect->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(5);
    gTagSelect->typePicture[0] = TEX_PICTURE(tex, 0);
    gTagSelect->typePicture[1] = TEX_PICTURE(tex, 1);
    gTagSelect->typePicture[2] = TEX_PICTURE(tex, 2);
    LOAD_TEX(30);
    gTagSelect->typePicture[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(29);
    gTagSelect->typePicture[4] = TEX_PICTURE(tex, 0);
    gTagSelect->typePicture[5] = TEX_PICTURE(tex, 1);
    movie = &gTagSelect->movie[4];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTagSelect->archive, 8), gTagSelect->typePicture);
    Movie_SetRate(movie, 60);
    movie = &gTagSelect->movie[5];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTagSelect->archive, 9), gTagSelect->typePicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(15);
    gTagSelect->backPicture[0] = TEX_PICTURE(tex, 0);
    gTagSelect->backPicture[2] = TEX_PICTURE(tex, 1);
    gTagSelect->backPicture[1] = TEX_PICTURE(tex, 2);
    gTagSelect->backPicture[3] = TEX_PICTURE(tex, 3);
    movie = &gTagSelect->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTagSelect->archive, 16), gTagSelect->backPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(20);
    gTagSelect->linePicture[0][2] = TEX_PICTURE(tex, 0);
    gTagSelect->linePicture[0][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(22);
    gTagSelect->linePicture[1][2] = TEX_PICTURE(tex, 0);
    gTagSelect->linePicture[1][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    gTagSelect->linePicture[0][1] = TEX_PICTURE(tex, 0);
    gTagSelect->linePicture[1][1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(17);
    gTagSelect->linePicture[0][11] = TEX_PICTURE(tex, 0);
    gTagSelect->linePicture[0][12] = TEX_PICTURE(tex, 1);
    gTagSelect->linePicture[0][10] = TEX_PICTURE(tex, 2);
    gTagSelect->linePicture[1][11] = TEX_PICTURE(tex, 0);
    gTagSelect->linePicture[1][12] = TEX_PICTURE(tex, 1);
    gTagSelect->linePicture[1][10] = TEX_PICTURE(tex, 2);
    movie = &gTagSelect->movie[2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTagSelect->archive, 19), gTagSelect->linePicture[0]);
    Movie_SetRate(movie, 60);
    movie = &gTagSelect->movie[3];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTagSelect->archive, 21), gTagSelect->linePicture[1]);
    Movie_SetRate(movie, 60);
    gTagSelect->texts = ARCHIVE_PART(gTagSelect->archive, 28);
    YesNo_Init(ARCHIVE_PART(gTagSelect->archive, 27), gTagSelect->texts);
    gTagSelect->message = -1;
    strcpy(gTagSelect->save.title, SAVE_TITLE);
    gTagSelect->save.titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gTagSelect->save, "DBZT2", -1, -1, 1);
    gTagSelect->data[0] = *(SaveBlock *)gSaveData;
    gTagSelect->data[1] = *(SaveBlock *)gSaveData;
    if (gTagSelect->kind == DUEL_1P_VS_2P) {
        if (gGameWork->flags & GAME_FLAG_CARD) {
            Mc_GetInfoWait(CARD);
            if (gMcPort[CARD].type != CARD_PS2) {
                Mc_ResetStep();
                gTagSelect->cardState = 0;
                gGameWork->save[0] = (SaveData *)&gTagSelect->data[0];
                gGameWork->save[1] = (SaveData *)&gTagSelect->data[1];
            } else if (gMcPort[CARD].result != 0 && gMcPort[CARD].result != -1) {
                Mc_ResetStep();
                gTagSelect->cardState = 0;
                gGameWork->save[0] = (SaveData *)&gTagSelect->data[0];
                gGameWork->save[1] = (SaveData *)&gTagSelect->data[1];
            } else {
                gTagSelect->cardState = CARD_CHECK;
                YesNo_Move(0);
                YesNo_SetChoice(1);
                YesNo_SetSmall(1);
                YesNo_SetTitle(1);
                Mc_ResetStep();
                gTagSelect->wait = CARD_TIME;
            }
        } else if (gGameWork->flags & GAME_FLAG_CARD_DONE) {
            gTagSelect->data[1].charas = *(SaveCharas *)gGameWork->unk4D0;
            gTagSelect->data[1].skills = *(SaveSkills *)gGameWork->unk4D4;
            gGameWork->save[0] = (SaveData *)&gTagSelect->data[0];
            gGameWork->save[1] = (SaveData *)&gTagSelect->data[1];
        } else {
            gGameWork->save[0] = (SaveData *)&gTagSelect->data[0];
            gGameWork->save[1] = (SaveData *)&gTagSelect->data[1];
        }
        gGameWork->flags &= ~GAME_FLAG_CARD;
    } else {
        gGameWork->save[0] = NULL;
        gGameWork->save[1] = NULL;
    }
    gTagSelect->faces = func_002B24C8(ARCHIVE_PART(gTagSelect->archive, 1), NULL, 0);
    for (i = 0; i < FACES; i++) {
        tex = FACE_TEX(i);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gTagSelect->list[0] = (CharaEntry *)(ARCHIVE_PART(gTagSelect->archive, 11) + 1);
    gTagSelect->listNum = *ARCHIVE_PART(gTagSelect->archive, 11);
    CharaList_Build(&gTagSelect->entryNum, gTagSelect->entry[0], &gTagSelect->listNum, gTagSelect->list);
    gTagSelect->listNum = gTagSelect->entryNum;
    gTagSelect->list[0] = gTagSelect->entry[0];
    gTagSelect->list[1] = gTagSelect->entry[1];
    gTagSelect->rows = gTagSelect->listNum / LIST_COLUMNS;
    if (gTagSelect->listNum % LIST_COLUMNS) {
        gTagSelect->rows++;
    }
    gTagSelect->names = ARCHIVE_PART(gTagSelect->archive, 13);
    gTagSelect->forms = ARCHIVE_PART(gTagSelect->archive, 14);
    gTagSelect->item = (Item *)(ARCHIVE_PART(gTagSelect->archive, 26) + 1);
    gTagSelect->param = (ItemParam *)(ARCHIVE_PART(gTagSelect->archive, 25) + 1);
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < MEMBERS; j++) {
            gTagSelect->packed[i][j] = Mem_Alloc(PACKED_SIZE);
            gTagSelect->portrait[i][j] = Mem_Alloc(PORTRAIT_SIZE);
        }
    }
    gTagSelect->loadState = LOAD_START;
    gTagSelect->state[1] |= MEMBER_CHANGED(0);
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < MEMBERS; j++) {
            if (!CharaList_IsChara(gTagSelect->list[i], DUEL_GAME->idx[i][j])) {
                DUEL_GAME->idx[i][j] = i;
                DUEL_GAME->type[i][j] = 0;
                DUEL_GAME->color[i][j] = 0;
                DUEL_GAME->form[i][j] = 0;
            }
        }
    }
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < MEMBERS; j++) {
            gTagSelect->column[i][j] = DUEL_GAME->idx[i][j] % LIST_COLUMNS;
            gTagSelect->row[i][j] = DUEL_GAME->idx[i][j] / LIST_COLUMNS;
            gTagSelect->charaType[i][j] = DUEL_GAME->type[i][j];
            gTagSelect->charaColor[i][j] = DUEL_GAME->color[i][j];
            gTagSelect->form[i][j] = DUEL_GAME->form[i][j];
            gTagSelect->lastForm[i][gTagSelect->row[i][j] * LIST_COLUMNS + gTagSelect->column[i][j]] =
                gTagSelect->form[i][j];
        }
        gTagSelect->type[i] = 0;
        gTagSelect->color[i] = 0;
        TagSelect_SetFaces(i);
    }
    for (i = 0; i < SIDES; i++) {
        for (j = MEMBERS - 1; j >= 0; j--) {
            gTagSelect->list[i][PLACE(i, j)].id =
                gTagSelect->list[i][PLACE(i, j)]
                    .list[gTagSelect->form[i][j]];
            gTagSelect->shown[i][j] = gTagSelect->list[i][PLACE(i, j)].id;
        }
        TagSelect_SetFaces(i);
    }
}

void TagSelect_Term(void) {
    s32 i;
    s32 j;

    YesNo_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gTagSelect->movie[i]);
    }
    Mem_Free(gTagSelect->faces);
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < MEMBERS; j++) {
            Mem_Free(gTagSelect->packed[i][j]);
            Mem_Free(gTagSelect->portrait[i][j]);
        }
    }
    Mem_Free(gTagSelect->archive);
    Mem_Free(gTagSelect);
}

/* What has the pad: the list, the window with the types, or nothing any more. */
enum { FOCUS_LIST, FOCUS_TYPE, FOCUS_NONE };

void TagSelect_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;
    s32 j;

    Picture_Draw(gTagSelect->back, 0, 0x80);
    movie = &gTagSelect->movie[1];
    for (i = 0; i < SIDES; i++) {
        for (j = 0; j < MEMBERS; j++) {
            if (gTagSelect->state[i] & MEMBER_PICTURE(j)) {
                gTagSelect->alpha[i][j] += 0.075f;
                if (gTagSelect->alpha[i][j] >= 1.0f) {
                    gTagSelect->alpha[i][j] = 1.0f;
                }
            } else {
                gTagSelect->alpha[i][j] = 0.0f;
            }
            Movie_FindClip(movie,
                           i ? (j ? "mc_tag_chara_l_down" : "mc_tag_chara_r1")
                             : (j ? "mc_tag_chara_r_up" : "mc_tag_chara_l1"),
                           &ref);
            Movie_SetClipAlpha(movie, &ref, gTagSelect->alpha[i][j]);
        }
    }
    {
        MovieRef name;
        MovieRef form;
        s32 align;
        s32 id;

        for (i = 0; i < SIDES; i++) {
            for (j = 0; j < MEMBERS; j++) {
                id = gTagSelect->shown[i][j];
                if (PLACE(i, j) >= OWN_CHARAS) {
                    id = CHARA_84;
                }
                if (i == 0) {
                    Movie_FindClip(movie, j ? "mc_name_text_l_up" : "mc_name_text_r_up", &name);
                    Movie_FindClip(movie, j ? "mc_form_text_l_up" : "mc_form_text_r_up", &form);
                    align = j ? 0 : 2;
                } else {
                    Movie_FindClip(movie, j ? "mc_name_text_r_down" : "mc_name_text_l_down", &name);
                    Movie_FindClip(movie, j ? "mc_form_text_r_down" : "mc_form_text_l_down", &form);
                    align = j ? 2 : 0;
                }
                if (j != 1 || gTagSelect->num[i] != 0) {
                    ScreenText_DrawFit225(movie, &name, 0, 0, gTagSelect->names, id, align);
                    ScreenText_DrawFit212(movie, &form, 0, 0, gTagSelect->forms, id, align);
                }
            }
        }
    }
    Movie_FindClip(movie, "mc_name_plate_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    Movie_FindClip(movie, "mc_name_plate_turn2", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    {
        MovieRect rects[TYPES] = { { 0, 0, 256, 32 }, { 0, 32, 256, 64 }, { 0, 64, 256, 92 } };
        char names[TYPES][0xFF] = { "mc_type_text_normal", "mc_type_text_custom", "mc_type_text_evoz" };
        MovieRef chosen;

        for (i = 0; i < SIDES; i++) {
            movie = &gTagSelect->movie[4 + i];
            Movie_SetPos(movie, 0, i ? 0xFD : 0x2C);
            Movie_FindClip(movie, "mc_type_text_onanime", &chosen);
            Movie_SetClipPos(movie, &chosen, 0, gTagSelect->type[i] * 22);
            Movie_FindClip(movie, names[gTagSelect->type[i]], &ref);
            Movie_SetClipAlpha(movie, &chosen, Movie_GetClipAlpha(movie, &ref));
            Movie_FindClip(movie, "type_text_on", &ref);
            Movie_SetClipRect(movie, &ref, &rects[gTagSelect->type[i]]);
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
            movie = &gTagSelect->movie[4 + i];
            pos[0] = gTagSelect->colors[i] < 3 ? 25 : 0;
            pos[1] = gTagSelect->colors[i] < 4 ? 14 : 0;
            Movie_FindClip(movie, "mc_select_color_on", &color);
            Movie_SetClipPos(movie, &color, pos[0] + gTagSelect->color[i] % COLOR_COLUMNS * 50,
                             pos[1] + gTagSelect->color[i] / COLOR_COLUMNS * 28);
            Movie_SetClipRect(movie, &color, &rects[gTagSelect->color[i]]);
            for (j = 0; j < COLORS; j++) {
                sprintf(name, "mc_select_color_off_%d", j + 1);
                Movie_FindClip(movie, name, &color);
                Movie_SetClipRect(movie, &color, &rects[j]);
                Movie_SetClipPos(movie, &color, pos[0], pos[1]);
                if (j < gTagSelect->colors[i]) {
                    Movie_ChangeClip(movie, &color, MOVIE_CLIP_SHOW);
                } else {
                    Movie_ChangeClip(movie, &color, MOVIE_CLIP_HIDE);
                }
                if (j == gTagSelect->color[i]) {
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

        movie = &gTagSelect->movie[2 + i];
        Movie_SetPos(movie, 0, i ? 0x16A : 0x9A);
        if (gTagSelect->flags & CHARA_TYPE(i)) {
            focus[i] = FOCUS_TYPE;
        }
        if (gTagSelect->flags & CHARA_READY(i)) {
            focus[i] = FOCUS_NONE;
        }
        if (gTagSelect->kind != DUEL_1P_VS_2P) {
            if (!(gTagSelect->flags & CHARA_READY(0))) {
                focus[1] = FOCUS_NONE;
            }
        }
        n = 0;
        switch (gTagSelect->kind) {
            case DUEL_1P_VS_COM:
                n = i ? 2 : 0;
                break;
            case DUEL_1P_VS_2P:
                n = i ? 1 : 0;
                break;
            case DUEL_COM_VS_COM:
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
        Movie_SetClipPos(movie, &ref, gTagSelect->column[i][gTagSelect->num[i]] * 60, 0);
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
        Movie_SetClipPos(movie, &ref, gTagSelect->column[i][gTagSelect->num[i]] * 60, 0);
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
        if (gTagSelect->rows > 1) {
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
        if (gTagSelect->rows > 1) {
            MovieRect down = { 0, 32, 32, 64 };

            Movie_FindClip(movie, "mc_chara_select_yazurushi_down", &ref);
            Movie_SetClipRect(movie, &ref, &down);
        }
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gTagSelect->movie[i]);
    }
}

void TagSelect_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gTagSelect->movie[i]);
    }
    switch (gTagSelect->vs) {
        case VS_START:
            Movie_GotoLabel(&gTagSelect->movie[1], "fr_vs");
            gTagSelect->vs++;
            /* fallthrough */
        case VS_PLAY:
            if (Movie_GetFlags(&gTagSelect->movie[1]) & MOVIE_END) {
                gTagSelect->vs++;
            }
            break;
        case VS_OVER:
            gTagSelect->vs = 0;
            break;
    }
}

#define SIDE (i + gTagSelect->turn)
#define COLOR gTagSelect->color[SIDE]
#define TYPE gTagSelect->type[SIDE]
#define NUM gTagSelect->num[SIDE]
#define HAS_FLAG(FLAG) (gTagSelect->flags & FLAG(SIDE))
#define CLEAR_FLAG(FLAG)                 \
    if (HAS_FLAG(FLAG)) {                \
        gTagSelect->flags ^= FLAG(SIDE); \
    }

/* The team is complete. */
#define END_TEAM()                                                  \
    Movie_GotoLabel(&gTagSelect->movie[2 + SIDE], "fr_out");        \
    gTagSelect->flags |= CHARA_READY(SIDE);                         \
    gTagSelect->flags |= CHARA_DONE(SIDE);                          \
    gTagSelect->time = LEAVE_TIME

#define NEXT_SIDE()                         \
    if (gTagSelect->kind != DUEL_1P_VS_2P) { \
        gTagSelect->turn = 1;               \
    }

#define NEXT_MEMBER()               \
    NUM++;                          \
    if (NUM == MEMBERS) {          \
        END_TEAM();                 \
        NEXT_SIDE();                \
    } else {                        \
        TagSelect_SetForm(SIDE);    \
        TagSelect_Change(SIDE);     \
        TagSelect_SetFaces(SIDE);   \
    }

/* The colour chosen last, if this character has it. */
#define SET_COLOR()                                         \
    gTagSelect->colors[SIDE] = func_0024B6C8(ENTRY(SIDE).id); \
    COLOR = gTagSelect->charaColor[SIDE][NUM];              \
    if (COLOR >= gTagSelect->colors[SIDE]) {                \
        COLOR = gTagSelect->colors[SIDE] - 1;               \
    }

/* A complete team is taken back. */
#define REOPEN_TEAM()                          \
    Movie_Reset(&gTagSelect->movie[2 + SIDE]); \
    if (NUM == MEMBERS) {                      \
        NUM = MEMBERS - 1;                     \
    }                                          \
    CLEAR_FLAG(CHARA_COLOR);                   \
    CLEAR_FLAG(CHARA_TYPE);                    \
    CLEAR_FLAG(CHARA_CUSTOM);                  \
    CLEAR_FLAG(CHARA_READY);                   \
    CLEAR_FLAG(CHARA_DONE)

/* The name on the screen follows the list. */
#define SHOW_NAME() gTagSelect->shown[SIDE][NUM] = ENTRY(SIDE).id

void TagSelect_Control(s32 *isOn) {
    s32 players = 0;
    s32 i;
    s32 j;
    s32 column;

    if (!Movie_TakesPad(&gTagSelect->movie[1])) {
        return;
    }
    switch (gTagSelect->kind) {
        case DUEL_1P_VS_COM:
        case DUEL_COM_VS_COM:
            players = 1;
            break;
        case DUEL_1P_VS_2P:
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
                    if (COLOR >= gTagSelect->colors[SIDE]) {
                        COLOR = gTagSelect->colors[SIDE] - 1;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else {
                TagSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveLeft(gTagSelect->list[SIDE], &gTagSelect->column[SIDE][NUM], ROW(SIDE));
                FORM(SIDE) = LAST_FORM(SIDE);
                SHOW_NAME();
                PLAY_SE(SE_COLUMN);
            }
        } else if ((gPad[i].repeat & PAD_RIGHT) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    column = COLOR % COLOR_COLUMNS + 1;
                    COLOR = COLOR - COLOR % COLOR_COLUMNS + column % COLOR_COLUMNS;
                    if (COLOR >= gTagSelect->colors[SIDE]) {
                        COLOR = COLOR - COLOR % COLOR_COLUMNS;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else {
                TagSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveRight(gTagSelect->list[SIDE], &gTagSelect->column[SIDE][NUM], ROW(SIDE));
                FORM(SIDE) = LAST_FORM(SIDE);
                SHOW_NAME();
                PLAY_SE(SE_COLUMN);
            }
        } else if ((gPad[i].repeat & PAD_UP) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    COLOR -= COLOR_COLUMNS;
                    if (COLOR < 0) {
                        COLOR += COLORS;
                        while (COLOR >= gTagSelect->colors[SIDE]) {
                            COLOR -= COLOR_COLUMNS;
                        }
                    }
                    if (gTagSelect->colors[SIDE] > COLOR_COLUMNS) {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    TYPE--;
                    if (TYPE < 0) {
                        TYPE = gTagSelect->types[SIDE] - 1;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (gTagSelect->rows > 1) {
                TagSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveUp(gTagSelect->list[SIDE], &gTagSelect->column[SIDE][NUM], &ROW(SIDE), gTagSelect->rows);
                FORM(SIDE) = LAST_FORM(SIDE);
                TagSelect_SetFaces(SIDE);
                SHOW_NAME();
                Movie_GotoLabel(&gTagSelect->movie[2 + SIDE], "fr_reel_up");
                PLAY_SE_1(2);
            }
        } else if ((gPad[i].repeat & PAD_DOWN) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    COLOR += COLOR_COLUMNS;
                    if (COLOR >= gTagSelect->colors[SIDE]) {
                        COLOR %= COLOR_COLUMNS;
                    }
                    if (gTagSelect->colors[SIDE] > COLOR_COLUMNS) {
                        PLAY_SE(SE_MOVE);
                    }
                } else {
                    TYPE++;
                    if (TYPE > gTagSelect->types[SIDE] - 1) {
                        TYPE = 0;
                    }
                    PLAY_SE(SE_MOVE);
                }
            } else if (gTagSelect->rows > 1) {
                TagSelect_Change(SIDE);
                LAST_FORM(SIDE) = FORM(SIDE);
                CharaList_MoveDown(gTagSelect->list[SIDE], &gTagSelect->column[SIDE][NUM], &ROW(SIDE),
                                   gTagSelect->rows);
                FORM(SIDE) = LAST_FORM(SIDE);
                TagSelect_SetFaces(SIDE);
                SHOW_NAME();
                Movie_GotoLabel(&gTagSelect->movie[2 + SIDE], "fr_reel_down");
                PLAY_SE_1(2);
            }
        } else if ((gPad[i].repeat & PAD_L1) && !HAS_FLAG(CHARA_READY)) {
            if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
                TagSelect_Change(SIDE);
                FORM(SIDE)--;
                if (FORM(SIDE) < 0) {
                    FORM(SIDE) = ENTRY(SIDE).num - 1;
                }
                LAST_FORM(SIDE) = FORM(SIDE);
                TagSelect_SetForm(SIDE);
                SHOW_NAME();
                PLAY_SE(SE_MOVE);
            }
        } else if ((gPad[i].repeat & PAD_R1) && !HAS_FLAG(CHARA_READY)) {
            if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
                TagSelect_Change(SIDE);
                FORM(SIDE)++;
                if (FORM(SIDE) > ENTRY(SIDE).num - 1) {
                    FORM(SIDE) = 0;
                }
                LAST_FORM(SIDE) = FORM(SIDE);
                TagSelect_SetForm(SIDE);
                SHOW_NAME();
                PLAY_SE(SE_MOVE);
            }
        } else if ((gPad[i].pressed & PAD_CROSS) && !HAS_FLAG(CHARA_READY)) {
            if (HAS_FLAG(CHARA_TYPE)) {
                if (HAS_FLAG(CHARA_COLOR)) {
                    PLAY_SE(SE_OK);
                    CLEAR_FLAG(CHARA_TYPE);
                    CLEAR_FLAG(CHARA_COLOR);
                    Movie_GotoLabel(&gTagSelect->movie[4 + SIDE], "fr_color_select_out");
                    gTagSelect->chara[SIDE][NUM] = ENTRY(SIDE).id;
                    gTagSelect->charaType[SIDE][NUM] = TYPE;
                    gTagSelect->charaColor[SIDE][NUM] = COLOR;
                    NEXT_MEMBER();
                } else {
                    switch (TYPE) {
                        case TYPE_CUSTOM:
                            gTagSelect->flags |= CHARA_CUSTOM(SIDE);
                            /* fallthrough */
                        case TYPE_NORMAL:
                            PLAY_SE(SE_OK);
                            if (ENTRY(SIDE).id == CHARA_RANDOM) {
                                s32 id;
                                s32 idx;

                                /* Somebody by chance. */
                                CLEAR_FLAG(CHARA_TYPE);
                                CLEAR_FLAG(CHARA_COLOR);
                                Movie_GotoLabel(&gTagSelect->movie[4 + SIDE], "fr_type_out");
                                srand((s32)func_00339410());
                                while (1) {
                                    idx = rand() % gTagSelect->listNum;
                                    if (gTagSelect->list[SIDE][idx].id < CHARA_RANDOM) {
                                        id = gTagSelect->list[SIDE][idx].id;
                                        break;
                                    }
                                }
                                if (gTagSelect->list[SIDE][idx].num) {
                                    j = rand() % gTagSelect->list[SIDE][idx].num;
                                    id = gTagSelect->list[SIDE][idx].list[j];
                                }
                                gTagSelect->chara[SIDE][NUM] = id;
                                gTagSelect->charaType[SIDE][NUM] = TYPE;
                                gTagSelect->charaColor[SIDE][NUM] = rand() % func_0024B6C8(id);
                                NEXT_MEMBER();
                            } else {
                                gTagSelect->flags |= CHARA_COLOR(SIDE);
                                Movie_GotoLabel(&gTagSelect->movie[4 + SIDE], "fr_color_select");
                                SET_COLOR();
                            }
                            break;
                        case TYPE_EDIT:
                            if (ENTRY(SIDE).id == CHARA_RANDOM) {
                                PLAY_SE(SE_NO);
                            } else if (!(gTagSelect->flags & CHARA_ANY_EDIT)) {
                                gTagSelect->flags |= CHARA_EDIT(SIDE);
                                PLAY_SE(SE_OK);
                            }
                            break;
                    }
                }
            } else {
                gTagSelect->flags |= CHARA_TYPE(SIDE);
                TYPE = gTagSelect->charaType[SIDE][NUM];
                if (IDX(SIDE) >= OWN_CHARAS) {
                    gTagSelect->flags |= CHARA_CUSTOM(SIDE);
                    gTagSelect->flags |= CHARA_TYPE(SIDE);
                    gTagSelect->flags |= CHARA_COLOR(SIDE);
                    TYPE = TYPE_CUSTOM;
                    Movie_GotoLabel(&gTagSelect->movie[4 + SIDE], "fr_color_select_in");
                    SET_COLOR();
                    PLAY_SE(SE_OK);
                } else {
                    if (ENTRY(SIDE).id == CHARA_RANDOM) {
                        gTagSelect->types[SIDE] = 2;
                        if (TYPE == TYPE_EDIT) {
                            TYPE = TYPE_NORMAL;
                        }
                    } else {
                        gTagSelect->types[SIDE] = TYPES;
                    }
                    Movie_GotoLabel(&gTagSelect->movie[4 + SIDE], "fr_type_in");
                    PLAY_SE_1(0);
                }
            }
        } else if (gPad[i].pressed & PAD_TRIANGLE) {
            if (HAS_FLAG(CHARA_TYPE)) {
                gTagSelect->flags ^= CHARA_TYPE(SIDE);
                if (HAS_FLAG(CHARA_COLOR)) {
                    Movie_GotoLabel(&gTagSelect->movie[4 + SIDE], "fr_color_select_out");
                } else {
                    Movie_GotoLabel(&gTagSelect->movie[4 + SIDE], "fr_type_out");
                }
                CLEAR_FLAG(CHARA_COLOR);
                CLEAR_FLAG(CHARA_CUSTOM);
                PLAY_SE(SE_BACK);
            } else if (HAS_FLAG(CHARA_DONE)) {
                REOPEN_TEAM();
                PLAY_SE(SE_BACK);
            } else if (NUM != 0) {
                gTagSelect->state[SIDE] &= ~MEMBER_PICTURE(NUM);
                NUM--;
                TagSelect_SetForm(SIDE);
                TagSelect_SetFaces(SIDE);
                PLAY_SE(SE_BACK);
            } else {
                if (gTagSelect->kind != DUEL_1P_VS_2P) {
                    gTagSelect->turn = 0;
                }
                if (HAS_FLAG(CHARA_DONE)) {
                    REOPEN_TEAM();
                } else if (gTagSelect->loadState == LOAD_DONE) {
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
void TagSelect_Edit(void) {
    s32 isEditing = 1;
    s32 kind;

    if (!(gTagSelect->flags & CHARA_EDIT_LOAD)) {
        gTagSelect->flags |= CHARA_EDIT_LOAD;
        File_LoadStep(gGameWork->fileBase + 0xE, 0, 1);
        ScreenFade_Out(0, 0, 0);
    } else if (!(gTagSelect->flags & CHARA_EDIT_OPEN)) {
        D_003876AC = (s32)File_LoadStep(0, 0, 0);
        if (D_003876AC != 0) {
            gTagSelect->flags |= CHARA_EDIT_OPEN;
            if (gTagSelect->flags & CHARA_EDIT(0)) {
                if (gTagSelect->kind == DUEL_COM_VS_COM) {
                    gGameWork->edit.flags |= GAME_EDIT_LOGIC;
                }
            } else if (gTagSelect->flags & CHARA_EDIT(1)) {
                if (gTagSelect->kind == DUEL_1P_VS_2P) {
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
            if (gTagSelect->flags & CHARA_EDIT(0)) {
                gTagSelect->flags ^= CHARA_EDIT(0);
            } else if (gTagSelect->flags & CHARA_EDIT(1)) {
                gTagSelect->flags ^= CHARA_EDIT(1);
            }
            gTagSelect->flags &= ~CHARA_EDIT_LOAD;
            gTagSelect->flags &= ~CHARA_EDIT_OPEN;
            gGameWork->edit.flags &= ~GAME_EDIT_PAD_2;
            gGameWork->edit.flags &= ~GAME_EDIT_SIDE_2;
            gGameWork->edit.flags &= ~GAME_EDIT_LOGIC;
            ScreenFade_In(0, 0, 0);
            Mem_Free((void *)D_003876AC);
            D_003876AC = 0;
            YesNo_Init(ARCHIVE_PART(gTagSelect->archive, 27), gTagSelect->texts);
        }
    }
}

#define SET_CARD(state)              \
    gTagSelect->cardState = (state); \
    gTagSelect->wait = CARD_TIME

/* Reads the save data of the card in the second slot. */
void TagSelect_StepCard(void) {
    if (gTagSelect->cardState == 0) {
        return;
    }
    switch (gTagSelect->cardState) {
        case CARD_CHECK:
            YesNo_SetQuestion(0);
            gTagSelect->message = 0x22;
            YesNo_Control(0);
            if (--gTagSelect->wait >= 0) {
                if (Mc_GetInfo(CARD) && gTagSelect->wait <= 0) {
                    if (gMcPort[CARD].type != CARD_PS2) {
                        SET_CARD(CARD_NO_CARD);
                    } else if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_NO_CARD);
                    }
                }
            } else if (!Mc_CheckFiles(CARD, &gTagSelect->save)) {
                if (gMcPort[CARD].type != CARD_PS2) {
                    SET_CARD(CARD_NO_CARD);
                } else if (Mc_IsError(gMcPort[CARD].result)) {
                    SET_CARD(CARD_NO_CARD);
                } else if (gMcPort[CARD].result < 0) {
                    gTagSelect->cardState = CARD_NO_FILES;
                }
            } else {
                gTagSelect->wait = CARD_TIME;
                gTagSelect->cardState = CARD_READ;
            }
            break;
        case CARD_NO_FILES:
            YesNo_SetQuestion(0);
            gTagSelect->message = 0x22;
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
            gTagSelect->message = 8;
            if (--gTagSelect->wait >= 0) {
                if (Mc_GetInfo(CARD)) {
                    if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_READ_ERROR);
                    }
                }
            } else if (!Mc_Read(CARD, &gTagSelect->data[1], SAVE_SIZE, &gTagSelect->save)) {
                if (gMcPort[CARD].result < 0) {
                    SET_CARD(CARD_READ_ERROR);
                }
            } else if (gMcPort[CARD].flags & MC_SIZE_WRONG) {
                SET_CARD(CARD_BROKEN);
            } else if (Mc_Checksum((u32 *)&gTagSelect->data[1], SAVE_SIZE, 0)) {
                SET_CARD(CARD_BROKEN);
            } else {
                gGameWork->save[0] = (SaveData *)&gTagSelect->data[0];
                gGameWork->save[1] = (SaveData *)&gTagSelect->data[1];
                gGameWork->flags |= GAME_FLAG_CARD_DONE;
                SET_CARD(CARD_READ_OVER);
            }
            break;
        case CARD_READ_OVER:
            YesNo_SetQuestion(0);
            gTagSelect->message = 10;
            if (--gTagSelect->wait < 0) {
                TagSelect_SetList();
                gTagSelect->cardState = CARD_CLOSE;
            }
            break;
        case CARD_READ_ERROR:
            YesNo_SetQuestion(0);
            gTagSelect->message = 9;
            if (--gTagSelect->wait < 0) {
                gTagSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_BROKEN:
            YesNo_SetQuestion(0);
            gTagSelect->message = 0x19;
            if (--gTagSelect->wait < 0) {
                gTagSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_CARD:
            YesNo_SetQuestion(0);
            gTagSelect->message = 5;
            if (--gTagSelect->wait < 0) {
                gTagSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_SAVE:
            YesNo_SetQuestion(0);
            gTagSelect->message = 7;
            if (--gTagSelect->wait < 0) {
                gTagSelect->cardState = CARD_ASK;
            }
            break;
        case CARD_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            gTagSelect->cardState = CARD_CLOSING;
            break;
        case CARD_CLOSING:
            YesNo_SetQuestion(0);
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gTagSelect->cardState = 0;
                Mc_ResetStep();
            }
            break;
        case CARD_ASK:
            YesNo_SetQuestion(1);
            gTagSelect->message = 0x30;
            if (gTagSelect->answer > 0) {
                gTagSelect->cardState = CARD_CLOSE;
                gTagSelect->answer = 0;
            } else if (gTagSelect->answer < 0) {
                if (--gTagSelect->wait < 0) {
                    SET_CARD(CARD_CHECK);
                    gTagSelect->answer = 0;
                    Mc_ResetStep();
                }
            } else {
                gTagSelect->answer = YesNo_Control(0);
                gTagSelect->wait = 12;
            }
            break;
    }
    YesNo_SetMessage(gTagSelect->message);
    YesNo_Draw(1);
}

s32 TagSelect_Run(s32 part) {
    s32 isOn = 1;
    s32 i;
    s32 j;

    TagSelect_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        TagSelect_Load();
        VifList_Send();
        Pad_UpdateSlow();
        Sound_Update();
        ScreenFade_Update();
        TagSelect_Step();
        TagSelect_Draw();
        Text_Draw();
        TagSelect_StepCard();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (gTagSelect->flags & CHARA_ANY_EDIT) {
            if (gTagSelect->loadState == LOAD_DONE) {
                TagSelect_Edit();
            }
        } else if (ScreenFade_IsOut()) {
            if (isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            if (gTagSelect->loadState != LOAD_DONE) {
                continue;
            }
            goto end;
        } else if ((gTagSelect->flags & CHARA_BOTH_DONE) == CHARA_BOTH_DONE) {
            if (!(gTagSelect->flags & CHARA_VS)) {
                gTagSelect->flags |= CHARA_VS;
                gTagSelect->vs = VS_START;
            }
            if (gTagSelect->vs == 0) {
                if (gTagSelect->time-- == 0) {
                    ScreenFade_Out(0, 0, 0);
                    for (i = 0; i < SIDES; i++) {
                        for (j = 0; j < MEMBERS; j++) {
                            DUEL_GAME->idx[i][j] = PLACE(i, j);
                            DUEL_GAME->type[i][j] = gTagSelect->charaType[i][j];
                            DUEL_GAME->color[i][j] = gTagSelect->charaColor[i][j];
                            DUEL_GAME->form[i][j] = gTagSelect->form[i][j];
                        }
                    }
                }
            }
        } else if (gTagSelect->cardState == 0) {
            TagSelect_Control(&isOn);
        }
    }
end:
    if (isOn) {
        CharaInfo *info = gBattle->files.unk4;
        s32 chara[SIDES][MEMBERS];

        Battle_ClearSetup();
        gBattle->flags = 0;
        if (gTagSelect->kind == DUEL_1P_VS_2P) {
            gBattle->flags |= BATTLE_FLAG_SPLIT;
        }
        for (i = 0; i < SIDES; i++) {
            for (j = 0; j < gTagSelect->num[i]; j++) {
                chara[i][j] = gTagSelect->chara[i][j] * 9 + gTagSelect->charaColor[i][j];
            }
        }
        switch (gTagSelect->kind) {
            case DUEL_1P_VS_COM:
                Battle_SetSide(0, gTagSelect->num[0], 0, 0);
                Battle_SetSide(1, gTagSelect->num[1], 1, 0);
                break;
            case DUEL_1P_VS_2P:
                Battle_SetSide(0, gTagSelect->num[0], 0, 0);
                Battle_SetSide(1, gTagSelect->num[1], 0, 0);
                DUEL_GAME->option[0][0] = gTagSelect->data[0].unk1094[0];
                DUEL_GAME->option[1][0] = gTagSelect->data[1].unk1094[0];
                DUEL_GAME->option[0][1] = gTagSelect->data[0].unk1094[1];
                DUEL_GAME->option[1][1] = gTagSelect->data[1].unk1094[1];
                break;
            case DUEL_COM_VS_COM:
                Battle_SetSide(0, gTagSelect->num[0], 1, 0);
                Battle_SetSide(1, gTagSelect->num[1], 1, 0);
                break;
        }
        for (i = 0; i < SIDES; i++) {
            BattleSide *side = Battle_GetSide(i);

            for (j = 0; j < gTagSelect->num[i]; j++) {
                s32 value[8];
                u64 flags;
                s32 health;
                s32 logic;
                s32 k;

                if (gTagSelect->charaType[i][j] == TYPE_CUSTOM) {
                    if (gGameWork->save[0] && gGameWork->save[1]) {
                        SaveData *save = gGameWork->save[i];

                        flags = Items_AddParams(gTagSelect->item, gTagSelect->param, save->chara[PLACE(i, j)].item,
                                                value, 20);
                        logic = save->chara[PLACE(i, j)].unk1E;
                    } else {
                        flags = Items_AddParams(gTagSelect->item, gTagSelect->param, gSaveData->chara[PLACE(i, j)].item,
                                                value, 20);
                        logic = gSaveData->chara[PLACE(i, j)].unk1E;
                    }
                    health = info[gTagSelect->chara[i][j]].unk0 + func_0024B7F0(value[0]);
                } else {
                    flags = 0;
                    for (k = 0; k < 8; k++) {
                        value[k] = 1;
                    }
                    logic = 0;
                    health = info[gTagSelect->chara[i][j]].unk0;
                }
                Battle_SetMember(&side->member[j], chara[i][j], 0, DUEL_SAVE->level, logic,
                                 DUEL_SAVE->unk814[i] ^ 1, value[0], value[1], value[2], value[3], value[4], value[5],
                                 value[6], value[7], flags, health, health, info[gTagSelect->chara[i][j]].unk4);
            }
        }
    } else {
        gBattle->flags = 0;
    }
    if (gTagSelect->kind == DUEL_1P_VS_2P) {
        *(SaveBlock *)gSaveData = gTagSelect->data[0];
        *(SaveCharas *)gGameWork->unk4D0 = gTagSelect->data[1].charas;
        *(SaveSkills *)gGameWork->unk4D4 = gTagSelect->data[1].skills;
        gGameWork->save[0] = NULL;
        gGameWork->save[1] = NULL;
    }
    TagSelect_Term();
    VifList_Reset();
    return isOn;
}
