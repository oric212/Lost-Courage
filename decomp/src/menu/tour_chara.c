#include "common.h"
#include "battle/screen_fade.h"
#include "gfx/gfx_frame.h"
#include "gfx/picture.h"
#include "menu/menu_files.h"
#include "menu/tour.h"
#include "screen/chara_edit.h"
#include "screen/item_list.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/mc.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/*
 * The choice of the characters that enter a tournament, up to eight. They come from two lists: that of the player's own
 * save data and that of another memory card in the second slot.
 */

#define SIDES 2
#define FACES 134
#define TYPES 3
#define COLORS 6
#define COLOR_COLUMNS 3
#define FILE_CHARA 0x56B
#define PACKED_SIZE 0x17800
#define PORTRAIT_SIZE 0x20560
#define OWN_CHARAS 74 /* from here on: characters that the player has set up */
#define CHARA_98 98
#define CHARA_RANDOM 130 /* the entry for somebody by chance */
#define CARD 1        /* the second slot */
#define CARD_PS2 2
#define CARD_TIME 120
#define PIC_FACE 3
#define PIC_FACE_OLD 13
#define SAVE_SIZE 0x4000

/* The kinds of one character, in the order of their names in the movie: normal, custom, with an EVO.Z item (guess). */
#define TYPE_NORMAL 0
#define TYPE_CUSTOM 1
#define TYPE_EDIT 2 /* opens the character edit screen */

/* The moving pictures. */
enum { ANIM_BACK, ANIM_ENTRY, ANIM_LIST, ANIM_TYPE, ANIMS };

typedef struct {
    SaveChara chara[84];
} SaveCharas; /* 0xB28 */

typedef struct {
    SaveSkill skill[579];
} SaveSkills; /* 0x90C */

/* The whole save data; the two parts in the middle are kept over a battle. */
typedef struct {
    u8 unk0[0x1408];
    SaveCharas charas;
    SaveSkills skills; /* 0x1F30 */
    s32 zeni;
    u8 unk2840[0x17C0];
} SaveBlock; /* 0x4000 */

typedef struct {
    u32 *file;
    u32 *archive;
    void *packed; /* 8: the picture of the character, as it is loaded */
    u32 *portrait;
    u32 *faces; /* 0x10 */
    u32 *names;
    u32 *forms;
    u32 *texts;
    Movie movie[ANIMS];         /* 0x20 */
    ScreenTex *tex;             /* 0xC0 */
    MoviePic *pictureEntry[19]; /* 0xC4 */
    MoviePic *pictureBack[4];   /* 0x110 */
    MoviePic *pictureType[6];   /* 0x120 */
    MoviePic *pictureList[20];  /* 0x138: from PIC_FACE the faces in this line of the list, from PIC_FACE_OLD the last ones */
    s32 side; /* 0x188: which list */
    s32 flags;
    s32 column[SIDES]; /* 0x190 */
    s32 row[SIDES];
    s32 form[SIDES]; /* 0x1A0 */
    s32 type[SIDES];
    s32 color[SIDES]; /* 0x1B0 */
    s32 colorOld[SIDES];
    s32 loaded; /* 0x1C0: the character whose picture is loaded */
    s32 types;
    s32 num;
    CharaEntry *list[SIDES];
    s32 entryNum; /* 0x1D4 */
    CharaEntry entry[SIDES][LIST_MAX];
    s32 forms2[SIDES][FACES]; /* 0x31F8: the form chosen last for each character */
    s32 rows;                 /* 0x3628 */
    s32 loadState;
    f32 alpha; /* 0x3630 */
    s32 unk3634;
    s32 kind; /* these three as in TourWork */
    s32 level;
    s32 players; /* 0x3640 */
    s32 entrants;
    s32 entrant[TOUR_ENTRANTS / 2]; /* 0x3648 */
    s32 entrantType[TOUR_ENTRANTS / 2];
    s32 entrantColor[TOUR_ENTRANTS / 2]; /* 0x3688 */
    s32 entrantSide[TOUR_ENTRANTS / 2];
    s32 entrantIdx[TOUR_ENTRANTS / 2]; /* 0x36C8 */
    s32 message;
    s32 cardState; /* CARD_... */
    s32 wait;      /* 0x36F0 */
    s32 answer;
    McSave save; /* 0x36F8 */
    SaveBlock data[SIDES]; /* 0x3B18 */
} TourChara; /* 0xBB18 */

/* TourChara.flags */
#define CHARA_MOVED 1 /* another character was chosen */
#define CHARA_PICTURE 0x40
#define CHARA_FULL 0x100 /* everybody is chosen */
#define CHARA_LEAVE 0x400
#define CHARA_TYPE 0x1000 /* the type is being chosen */
#define CHARA_EDIT 0x4000
#define CHARA_EDIT_PAD_2 0x8000 /* never set here */
#define CHARA_EDIT_LOAD 0x10000
#define CHARA_EDIT_OPEN 0x20000
#define CHARA_CUSTOM 0x40000
#define CHARA_LEAVE_NOW 0x100000
#define CHARA_IS_OWN(n) (0x200000 << (n))
#define CHARA_CARD 0x20000000  /* the second list is there */
#define CHARA_COLOR 0x40000000 /* the colour is being chosen */

enum { LOAD_START = 1, LOAD_WAIT, LOAD_UNPACK, LOAD_DONE, LOAD_AGAIN, LOAD_NEXT };

/* TourChara.cardState */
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

TourChara *gTourChara = NULL;

extern s32 D_003876AC;

char *strcpy(char *dst, const char *src);
s64 func_00339410(void);
void Text_Draw(void);
s32 Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
s32 func_0024B6C8(u32 chara);
s32 sprintf(char *dst, const char *format, ...);

#define SIDE gTourChara->side
#define IDX_OF(side) (gTourChara->column[side] + gTourChara->row[side] * LIST_COLUMNS)
#define ENTRY_OF(side) gTourChara->list[side][IDX_OF(side)]
#define IDX IDX_OF(SIDE)
#define ENTRY ENTRY_OF(SIDE)
#define FORM gTourChara->forms2[SIDE][IDX]
#define COLOR_NUM func_0024B6C8(ENTRY.id)
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gTourChara->faces, (id) + 1))

void TourChara_SetFaces(s32 side) {
    ScreenTex *tex;
    s32 i;

    for (i = 0; i < LIST_COLUMNS; i++) {
        tex = FACE_TEX(gTourChara->list[side][gTourChara->row[side] * LIST_COLUMNS + i].id);
        gTourChara->pictureList[PIC_FACE_OLD + i] = gTourChara->pictureList[PIC_FACE + i];
        gTourChara->pictureList[PIC_FACE + i] = TEX_PICTURE(tex, 0);
    }
}

/* The lists once more, now that the other save data is there. */
void TourChara_SetList(void) {
    gTourChara->list[0] = (CharaEntry *)(ARCHIVE_PART(gTourChara->archive, 11) + 1);
    gTourChara->num = *ARCHIVE_PART(gTourChara->archive, 11);
    CharaList_Build(&gTourChara->entryNum, gTourChara->entry[0], &gTourChara->num, gTourChara->list);
    gTourChara->num = gTourChara->entryNum;
    gTourChara->list[0] = gTourChara->entry[0];
    gTourChara->list[1] = gTourChara->entry[1];
    gTourChara->rows = gTourChara->num / LIST_COLUMNS;
    if (gTourChara->num % LIST_COLUMNS) {
        gTourChara->rows++;
    }
    gTourChara->flags &= ~CHARA_PICTURE;
    gTourChara->loadState = LOAD_START;
    gTourChara->flags |= CHARA_CARD;
    gGameWork->unk390[0] = 0;
    gGameWork->unk3B8[0] = 0;
    gGameWork->unk408[0] = 0;
    gGameWork->unk430[0] = 0;
    gTourChara->column[0] = gGameWork->unk390[0] % LIST_COLUMNS;
    gTourChara->row[0] = gGameWork->unk390[0] / LIST_COLUMNS;
    gTourChara->type[0] = gGameWork->unk3B8[0];
    gTourChara->color[0] = gGameWork->unk430[0];
    gTourChara->colorOld[0] = gGameWork->unk430[0];
    TourChara_SetFaces(0);
}

/* The faces of those who have entered. */
void TourChara_SetEntrants(void) {
    ScreenTex *tex;
    s32 idx[] = { 8, 10, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < TOUR_ENTRANTS / 2; i++) {
        gTourChara->pictureEntry[idx[i]] = NULL;
    }
    for (i = 0; i < gTourChara->entrants; i++) {
        tex = FACE_TEX(gTourChara->entrant[i]);
        gTourChara->pictureEntry[idx[i]] = TEX_PICTURE(tex, 0);
    }
}

void TourChara_Load(void) {
    ScreenTex *tex;
    s32 id;

    switch (gTourChara->loadState) {
        case LOAD_AGAIN:
            gTourChara->loadState = LOAD_NEXT;
            break;
        case LOAD_NEXT:
            if (gTourChara->flags & CHARA_MOVED) {
                gTourChara->flags ^= CHARA_MOVED;
            }
            gTourChara->loadState = LOAD_START;
            break;
        case LOAD_START:
            id = gTourChara->loaded = ENTRY.id;
            File_QueueAdd(id + FILE_CHARA, gTourChara->packed, 1);
            File_QueueStep(1);
            gTourChara->loadState = LOAD_WAIT;
            break;
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                gTourChara->loadState = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK:
            func_002B24C8(gTourChara->packed, gTourChara->portrait, 0);
            tex = (ScreenTex *)gTourChara->portrait;
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            gTourChara->pictureEntry[1] = TEX_PICTURE(tex, 0);
            gTourChara->flags |= CHARA_PICTURE;
            gTourChara->loadState = LOAD_DONE;
            break;
        case LOAD_DONE:
            if (gTourChara->flags & CHARA_MOVED) {
                gTourChara->loadState = LOAD_NEXT;
            }
            break;
    }
}

void TourChara_ChangeChara(void) {
    if (gTourChara->flags & CHARA_PICTURE) {
        gTourChara->flags ^= CHARA_PICTURE;
    } else {
        gTourChara->loadState = LOAD_AGAIN;
    }
    gTourChara->flags |= CHARA_MOVED;
}

void TourChara_SetForm(s32 side) {
    ScreenTex *tex;

    ENTRY_OF(side).id = ENTRY_OF(side).list[gTourChara->form[side]];
    tex = FACE_TEX(ENTRY_OF(side).id);
    gTourChara->pictureList[PIC_FACE + gTourChara->column[side]] = TEX_PICTURE(tex, 0);
    gTourChara->forms2[side][IDX_OF(side)] = gTourChara->form[side];
}

#define SAY(voice, voice2) ScreenVoice_Play(0, voice, voice2, 0, 0)

void TourChara_Greet(void) {
    srand((s32)func_00339410());
    switch (gTourChara->kind) {
        case TOUR_TENKAICHI:
            SAY(0x3440, 0x3859);
            break;
        case TOUR_CELL:
            if (rand() & 1) {
                SAY(0x35B4, 0x39CD);
            } else {
                SAY(0x35B5, 0x39CE);
            }
            break;
        case TOUR_DAI_TENKAICHI:
            SAY(0x3507, 0x3920);
            break;
    }
}

void TourChara_SayOver(void) {
    srand((s32)func_00339410());
    switch (gTourChara->kind) {
        case TOUR_TENKAICHI:
            if (rand() & 1) {
                SAY(0x3441, 0x385A);
            } else {
                SAY(0x3442, 0x385A);
            }
            break;
        case TOUR_CELL:
            if (rand() & 1) {
                SAY(0x3672, 0x3A8B);
            } else {
                SAY(0x3673, 0x3A8C);
            }
            break;
        case TOUR_DAI_TENKAICHI:
            SAY(0x3508, 0x3921);
            break;
    }
}

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gTourChara->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void TourChara_Init(s32 part) {
    ScreenTex *tex;
    Movie *movie;
    s32 i;

    gTourChara = Mem_Alloc(sizeof(TourChara));
    memset(gTourChara, 0, sizeof(TourChara));
    gTourChara->file = ARCHIVE_PART(gTourFile, part);
    gTourChara->archive = func_002B24C8(gTourChara->file, NULL, 0);
    gTourChara->tex = (ScreenTex *)ARCHIVE_PART(gTourChara->archive, 2);
    TexFile_Fix(&gTourChara->tex, (u32 *)gTourChara->tex, (u32 *)gTourChara->tex);
    LOAD_TEX(21);
    gTourChara->pictureEntry[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gTourChara->pictureEntry[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gTourChara->pictureEntry[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gTourChara->pictureEntry[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(4);
    gTourChara->pictureEntry[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(5);
    gTourChara->pictureEntry[17] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gTourChara->pictureEntry[9] = TEX_PICTURE(tex, 0);
    movie = &gTourChara->movie[ANIM_ENTRY];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTourChara->archive, 1), gTourChara->pictureEntry);
    Movie_SetRate(movie, 60);
    LOAD_TEX(9);
    gTourChara->pictureType[0] = TEX_PICTURE(tex, 0);
    gTourChara->pictureType[1] = TEX_PICTURE(tex, 1);
    gTourChara->pictureType[2] = TEX_PICTURE(tex, 2);
    LOAD_TEX(25);
    gTourChara->pictureType[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(24);
    gTourChara->pictureType[4] = TEX_PICTURE(tex, 0);
    gTourChara->pictureType[5] = TEX_PICTURE(tex, 1);
    movie = &gTourChara->movie[ANIM_TYPE];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTourChara->archive, 12), gTourChara->pictureType);
    Movie_SetRate(movie, 60);
    LOAD_TEX(7);
    gTourChara->pictureList[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(16);
    gTourChara->pictureList[2] = TEX_PICTURE(tex, 0);
    gTourChara->pictureList[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(17);
    gTourChara->pictureList[11] = TEX_PICTURE(tex, 0);
    gTourChara->pictureList[12] = TEX_PICTURE(tex, 1);
    gTourChara->pictureList[10] = TEX_PICTURE(tex, 2);
    movie = &gTourChara->movie[ANIM_LIST];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTourChara->archive, 18), gTourChara->pictureList);
    Movie_SetRate(movie, 60);
    LOAD_TEX(19);
    gTourChara->pictureBack[0] = TEX_PICTURE(tex, 0);
    gTourChara->pictureBack[2] = TEX_PICTURE(tex, 1);
    gTourChara->pictureBack[1] = TEX_PICTURE(tex, 2);
    gTourChara->pictureBack[3] = TEX_PICTURE(tex, 3);
    movie = &gTourChara->movie[ANIM_BACK];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTourChara->archive, 20), gTourChara->pictureBack);
    Movie_SetRate(movie, 60);
    gTourChara->texts = ARCHIVE_PART(gTourChara->archive, 23);
    YesNo_Init(ARCHIVE_PART(gTourChara->archive, 22), gTourChara->texts);
    gTourChara->message = -1;
    strcpy(gTourChara->save.title, SAVE_TITLE);
    gTourChara->save.titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gTourChara->save, "DBZT2", -1, -1, 1);
    gTourChara->data[0] = *(SaveBlock *)gSaveData;
    gTourChara->data[1] = *(SaveBlock *)gSaveData;
    if (gGameWork->flags & 0x1000) {
        Mc_GetInfoWait(CARD);
        if (gMcPort[CARD].type != CARD_PS2) {
            Mc_ResetStep();
            gTourChara->cardState = 0;
            gGameWork->save[0] = (SaveData *)&gTourChara->data[0];
            gGameWork->save[1] = (SaveData *)&gTourChara->data[0];
        } else if (gMcPort[CARD].result != 0 && gMcPort[CARD].result != -1) {
            Mc_ResetStep();
            gTourChara->cardState = 0;
            gGameWork->save[0] = (SaveData *)&gTourChara->data[0];
            gGameWork->save[1] = (SaveData *)&gTourChara->data[0];
        } else {
            gTourChara->cardState = CARD_CHECK;
            YesNo_Move(0);
            YesNo_SetChoice(1);
            YesNo_SetSmall(1);
            YesNo_SetTitle(1);
            Mc_ResetStep();
            gTourChara->wait = CARD_TIME;
        }
    } else if (gGameWork->flags & 0x2000) {
        gTourChara->data[1].charas = *(SaveCharas *)gGameWork->unk4D0;
        gTourChara->data[1].skills = *(SaveSkills *)gGameWork->unk4D4;
        gGameWork->save[0] = (SaveData *)&gTourChara->data[0];
        gGameWork->save[1] = (SaveData *)&gTourChara->data[1];
        gTourChara->flags |= CHARA_CARD;
    } else {
        gGameWork->save[0] = (SaveData *)&gTourChara->data[0];
        gGameWork->save[1] = (SaveData *)&gTourChara->data[0];
    }
    gGameWork->flags &= ~0x1000;
    gTourChara->faces = func_002B24C8(ARCHIVE_PART(gTourChara->archive, 10), NULL, 0);
    for (i = 0; i < FACES; i++) {
        ScreenTex *face = FACE_TEX(i);

        TexFile_Fix(&face, (u32 *)face, (u32 *)face);
    }
    gTourChara->list[0] = (CharaEntry *)(ARCHIVE_PART(gTourChara->archive, 11) + 1);
    gTourChara->num = *ARCHIVE_PART(gTourChara->archive, 11);
    gTourChara->names = ARCHIVE_PART(gTourChara->archive, 13);
    gTourChara->forms = ARCHIVE_PART(gTourChara->archive, 14);
    CharaList_Build(&gTourChara->entryNum, gTourChara->entry[0], &gTourChara->num, gTourChara->list);
    gTourChara->num = gTourChara->entryNum;
    gTourChara->list[0] = gTourChara->entry[0];
    gTourChara->list[1] = gTourChara->entry[1];
    gTourChara->rows = gTourChara->num / LIST_COLUMNS;
    gTourChara->packed = Mem_Alloc(PACKED_SIZE);
    gTourChara->portrait = Mem_Alloc(PORTRAIT_SIZE);
    gTourChara->loadState = LOAD_START;
    if (!CharaList_IsChara(gTourChara->list[0], gGameWork->unk390[0])) {
        gGameWork->unk390[0] = 0;
        gGameWork->unk3B8[0] = 0;
        gGameWork->unk408[0] = 0;
        gGameWork->unk430[0] = 0;
    }
    gTourChara->column[0] = gGameWork->unk390[0] % LIST_COLUMNS;
    gTourChara->row[0] = gGameWork->unk390[0] / LIST_COLUMNS;
    gTourChara->type[0] = gGameWork->unk3B8[0];
    gTourChara->form[0] = gGameWork->unk408[0];
    gTourChara->color[0] = gGameWork->unk430[0];
    gTourChara->colorOld[0] = gGameWork->unk430[0];
    TourChara_SetFaces(0);
    ENTRY_OF(0).id = ENTRY_OF(0).list[gTourChara->form[0]];
    TourChara_SetFaces(0);
    gTourChara->kind = TOUR->kind;
    gTourChara->level = TOUR_STATE.level;
    gTourChara->players = TOUR_STATE.players;
    memset(&TOUR_STATE.entrants, 0, sizeof(TourEntrants));
    TourChara_Greet();
}

void TourChara_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gTourChara->movie[i]);
    }
    Mem_Free(gTourChara->faces);
    Mem_Free(gTourChara->packed);
    Mem_Free(gTourChara->portrait);
    Mem_Free(gTourChara->archive);
    Mem_Free(gTourChara);
}

#define SET_RECT(rect, l, t, w, h)        \
    (rect).top = (t);                     \
    (rect).bottom = (rect).top + (h);     \
    (rect).left = (l);                    \
    (rect).right = (rect).left + (w)

/* What has the pad: the list, the window with the types, or nothing any more. */
enum { FOCUS_LIST, FOCUS_TYPE, FOCUS_NONE };

void TourChara_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;
    s32 id;
    s32 focus;

    Picture_Draw((PictureTex *)gTourChara->tex, 0, 0x80);
    movie = &gTourChara->movie[ANIM_ENTRY];
    if (gTourChara->flags & CHARA_PICTURE) {
        gTourChara->alpha += 0.075f;
        if (gTourChara->alpha >= 1.0f) {
            gTourChara->alpha = 1.0f;
        }
    } else {
        gTourChara->alpha = 0.0f;
    }
    Movie_FindClip(movie, "mc_single_chara_l", &ref);
    Movie_SetClipAlpha(movie, &ref, gTourChara->alpha);
    if ((gTourChara->flags & CHARA_CARD) && SIDE != 0) {
        Movie_FindClip(movie, "mc_entry_dummy_text", &ref);
        ScreenText_Draw(movie, &ref, 0, 0, gTourChara->texts, 0x2C, 1);
    }
    id = ENTRY.id;
    if (IDX >= OWN_CHARAS) {
        id = CHARA_84;
    }
    Movie_FindClip(movie, "mc_name_text_r", &ref);
    ScreenText_DrawFit225(movie, &ref, 0, 0, gTourChara->names, id, 2);
    Movie_FindClip(movie, "mc_form_text_r", &ref);
    ScreenText_DrawFit212(movie, &ref, 0, 0, gTourChara->forms, id, 2);
    {
        MovieRect rect;
        char name[0x100];

        Movie_FindClip(movie, "mc_chara_entry", &ref);
        if (gTourChara->flags & CHARA_FULL) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            SET_RECT(rect, gTourChara->entrants % 4 * 64, gTourChara->entrants / 4 * 64, 64, 64);
            Movie_SetClipPos(movie, &ref, gTourChara->entrants % 4 * 60, gTourChara->entrants / 4 * 64);
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
        for (i = 0; i < TOUR_ENTRANTS / 2; i++) {
            SET_RECT(rect, i % 4 * 64, i / 4 * 32, 64, 32);
            sprintf(name, "mc_entry_decision_text%d", i);
            Movie_FindClip(movie, name, &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (i < gTourChara->entrants) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
        for (i = 0; i < TOUR_ENTRANTS / 2; i++) {
            sprintf(name, "mc_chara_entry_00%d", i);
            Movie_FindClip(movie, name, &ref);
            if (i < gTourChara->entrants) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
    }
    Movie_FindClip(movie, "mc_entry_change_g", &ref);
    if (gTourChara->flags & CHARA_CARD) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    Movie_FindClip(movie, "mc_name_plate_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    movie = &gTourChara->movie[ANIM_TYPE];
    Movie_SetPos(movie, 0, 166);
    {
        MovieRect rect;
        char names[TYPES][0xFF] = { "mc_type_text_normal", "mc_type_text_custom", "mc_type_text_evoz" };
        MovieRef chosen;

        Movie_FindClip(movie, "mc_type_text_onanime", &chosen);
        Movie_SetClipPos(movie, &chosen, 0, gTourChara->type[SIDE] * 22);
        Movie_FindClip(movie, names[gTourChara->type[SIDE]], &ref);
        Movie_SetClipAlpha(movie, &chosen, Movie_GetClipAlpha(movie, &ref));
        SET_RECT(rect, 0, gTourChara->type[SIDE] * 32, 256, 32);
        Movie_FindClip(movie, "type_text_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_type_plate_turn", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
        for (i = 0; i < TYPES; i++) {
            SET_RECT(rect, 0, i * 32, 256, 32);
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (ENTRY.id == CHARA_RANDOM) {
                if (i == TYPE_EDIT) {
                    Movie_SetClipBright(movie, &ref, 0.4f);
                }
            } else {
                if (i == TYPE_EDIT) {
                    Movie_SetClipBright(movie, &ref, 1.0f);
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

        pos[0] = COLOR_NUM < 3 ? 25 : 0;
        pos[1] = COLOR_NUM < 4 ? 14 : 0;
        Movie_FindClip(movie, "mc_select_color_on", &color);
        Movie_SetClipPos(movie, &color, pos[0] + gTourChara->color[SIDE] % COLOR_COLUMNS * 50,
                         pos[1] + gTourChara->color[SIDE] / COLOR_COLUMNS * 28);
        Movie_SetClipRect(movie, &color, &rects[gTourChara->color[SIDE]]);
        for (i = 0; i < COLORS; i++) {
            sprintf(name, "mc_select_color_off_%d", i + 1);
            Movie_FindClip(movie, name, &color);
            Movie_SetClipRect(movie, &color, &rects[i]);
            Movie_SetClipPos(movie, &color, pos[0], pos[1]);
            if (i < COLOR_NUM) {
                Movie_ChangeClip(movie, &color, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &color, MOVIE_CLIP_HIDE);
            }
            if (i == gTourChara->color[SIDE]) {
                f32 alpha = Movie_GetClipAlpha(movie, &color);

                Movie_FindClip(movie, "mc_select_color_on", &color);
                Movie_SetClipAlpha(movie, &color, alpha);
            }
        }
    }
    movie = &gTourChara->movie[ANIM_LIST];
    Movie_SetPos(movie, 0, 24);
    focus = FOCUS_LIST;
    if (gTourChara->flags & CHARA_TYPE) {
        focus = FOCUS_TYPE;
    }
    if (gTourChara->flags & CHARA_FULL) {
        focus = FOCUS_NONE;
    }
    {
        MovieRect rect;
        s32 n;

        if (gTourChara->flags & CHARA_FULL) {
            n = gTourChara->entrants - 1;
        } else {
            n = gTourChara->entrants;
        }
        SET_RECT(rect, n % 2 * 64, n / 2 * 32, 64, 32);
        Movie_FindClip(movie, "mc_chara_plate_text", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    Movie_FindClip(movie, "mc_chara_cursor", &ref);
    Movie_SetClipPos(movie, &ref, gTourChara->column[SIDE] * 60, 0);
    if (focus == FOCUS_TYPE) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
    } else if (focus == FOCUS_NONE) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY | MOVIE_CLIP_SHOW);
    }
    {
        MovieRect rect;

        SET_RECT(rect, 32, 0, 32, 32);
        Movie_FindClip(movie, "mc_r_button", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    Movie_FindClip(movie, "mc_lr_buttonanime", &ref);
    Movie_SetClipPos(movie, &ref, gTourChara->column[SIDE] * 60, 0);
    if (focus == FOCUS_TYPE) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
    } else if (focus == FOCUS_NONE) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        if (ENTRY.num != 0) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
    }
    Movie_FindClip(movie, "mc_chara_select_yazirushi_anime", &ref);
    if (gTourChara->rows > 1) {
        if (focus == FOCUS_TYPE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
        } else if (focus == FOCUS_NONE) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY | MOVIE_CLIP_SHOW);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    if (gTourChara->rows > 1) {
        MovieRect rect = { 0, 32, 32, 64 };

        Movie_FindClip(movie, "mc_chara_select_yazurushi_down", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gTourChara->movie[i]);
    }
}

void func_003C8A40(void) {
}

void TourChara_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gTourChara->movie[i]);
    }
}

void TourChara_Leave(void) {
    ScreenFade_Out(0, 0, 0);
}

#define ADD_ENTRANT(id_, type_, idx_)                                        \
    gTourChara->entrant[gTourChara->entrants] = (id_);                       \
    gTourChara->entrantType[gTourChara->entrants] = (type_);                 \
    gTourChara->entrantColor[gTourChara->entrants] = gTourChara->color[SIDE]; \
    gTourChara->entrantSide[gTourChara->entrants] = SIDE;                    \
    gTourChara->entrantIdx[gTourChara->entrants] = (idx_)

#define END_ENTRANT()                                    \
    gTourChara->entrants++;                              \
    TourChara_SetEntrants();                             \
    gTourChara->flags &= ~CHARA_TYPE;                    \
    gTourChara->flags &= ~CHARA_COLOR;                   \
    if (gTourChara->entrants == gTourChara->players) {   \
        gTourChara->flags |= CHARA_FULL;                 \
        gTourChara->flags |= CHARA_LEAVE;                \
        TourChara_SayOver();                             \
    }

/* The colour chosen last, if this character has it. */
#define SET_COLOR()                                      \
    gTourChara->color[SIDE] = gTourChara->colorOld[SIDE]; \
    if (gTourChara->color[SIDE] >= COLOR_NUM) {          \
        gTourChara->color[SIDE] = COLOR_NUM - 1;         \
    }

void TourChara_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gTourChara->movie[ANIM_ENTRY])) {
        return;
    }
    if ((gPad[0].repeat & PAD_LEFT) && !(gTourChara->flags & CHARA_FULL)) {
        if (gTourChara->flags & CHARA_TYPE) {
            if (gTourChara->flags & CHARA_COLOR) {
                s32 column = gTourChara->color[SIDE] % COLOR_COLUMNS - 1;

                if (column < 0) {
                    column = COLOR_COLUMNS - 1;
                }
                gTourChara->color[SIDE] = gTourChara->color[SIDE] - gTourChara->color[SIDE] % COLOR_COLUMNS + column;
                if (gTourChara->color[SIDE] >= COLOR_NUM) {
                    gTourChara->color[SIDE] = COLOR_NUM - 1;
                }
                PLAY_SE(SE_MOVE);
            }
        } else {
            TourChara_ChangeChara();
            FORM = gTourChara->form[SIDE];
            CharaList_MoveLeft(gTourChara->list[SIDE], &gTourChara->column[SIDE], gTourChara->row[SIDE]);
            gTourChara->form[SIDE] = FORM;
            PLAY_SE(SE_COLUMN);
        }
    } else if ((gPad[0].repeat & PAD_RIGHT) && !(gTourChara->flags & CHARA_FULL)) {
        if (gTourChara->flags & CHARA_TYPE) {
            if (gTourChara->flags & CHARA_COLOR) {
                gTourChara->color[SIDE] = gTourChara->color[SIDE] - gTourChara->color[SIDE] % COLOR_COLUMNS +
                                          (gTourChara->color[SIDE] % COLOR_COLUMNS + 1) % COLOR_COLUMNS;
                if (gTourChara->color[SIDE] >= COLOR_NUM) {
                    gTourChara->color[SIDE] = gTourChara->color[SIDE] - gTourChara->color[SIDE] % COLOR_COLUMNS;
                }
                PLAY_SE(SE_MOVE);
            }
        } else {
            TourChara_ChangeChara();
            FORM = gTourChara->form[SIDE];
            CharaList_MoveRight(gTourChara->list[SIDE], &gTourChara->column[SIDE], gTourChara->row[SIDE]);
            gTourChara->form[SIDE] = FORM;
            PLAY_SE(SE_COLUMN);
        }
    } else if ((gPad[0].repeat & PAD_UP) && !(gTourChara->flags & CHARA_FULL)) {
        if (gTourChara->flags & CHARA_TYPE) {
            if (gTourChara->flags & CHARA_COLOR) {
                gTourChara->color[SIDE] -= COLOR_COLUMNS;
                if (gTourChara->color[SIDE] < 0) {
                    gTourChara->color[SIDE] += COLORS;
                    while (gTourChara->color[SIDE] >= COLOR_NUM) {
                        gTourChara->color[SIDE] -= COLOR_COLUMNS;
                    }
                }
                if (COLOR_NUM > COLOR_COLUMNS) {
                    PLAY_SE(SE_MOVE);
                }
            } else {
                gTourChara->type[SIDE]--;
                if (gTourChara->type[SIDE] < 0) {
                    gTourChara->type[SIDE] = gTourChara->types - 1;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gTourChara->rows > 1) {
            TourChara_ChangeChara();
            FORM = gTourChara->form[SIDE];
            CharaList_MoveUp(gTourChara->list[SIDE], &gTourChara->column[SIDE], &gTourChara->row[SIDE],
                             gTourChara->rows);
            gTourChara->form[SIDE] = FORM;
            TourChara_SetFaces(SIDE);
            Movie_GotoLabel(&gTourChara->movie[ANIM_LIST], "fr_reel_up");
            PLAY_SE_1(2);
        }
    } else if ((gPad[0].repeat & PAD_DOWN) && !(gTourChara->flags & CHARA_FULL)) {
        if (gTourChara->flags & CHARA_TYPE) {
            if (gTourChara->flags & CHARA_COLOR) {
                gTourChara->color[SIDE] += COLOR_COLUMNS;
                if (gTourChara->color[SIDE] >= COLOR_NUM) {
                    gTourChara->color[SIDE] %= COLOR_COLUMNS;
                }
                if (COLOR_NUM > COLOR_COLUMNS) {
                    PLAY_SE(SE_MOVE);
                }
            } else {
                gTourChara->type[SIDE]++;
                if (gTourChara->type[SIDE] > gTourChara->types - 1) {
                    gTourChara->type[SIDE] = 0;
                }
                PLAY_SE(SE_MOVE);
            }
        } else if (gTourChara->rows > 1) {
            TourChara_ChangeChara();
            FORM = gTourChara->form[SIDE];
            CharaList_MoveDown(gTourChara->list[SIDE], &gTourChara->column[SIDE], &gTourChara->row[SIDE],
                               gTourChara->rows);
            gTourChara->form[SIDE] = FORM;
            TourChara_SetFaces(SIDE);
            Movie_GotoLabel(&gTourChara->movie[ANIM_LIST], "fr_reel_down");
            PLAY_SE_1(2);
        }
    } else if ((gPad[0].repeat & PAD_L1) && !(gTourChara->flags & CHARA_FULL)) {
        if (!(gTourChara->flags & CHARA_TYPE) && ENTRY.num != 0) {
            TourChara_ChangeChara();
            gTourChara->form[SIDE]--;
            if (gTourChara->form[SIDE] < 0) {
                gTourChara->form[SIDE] = ENTRY.num - 1;
            }
            TourChara_SetForm(SIDE);
            PLAY_SE(SE_MOVE);
        }
    } else if ((gPad[0].repeat & PAD_R1) && !(gTourChara->flags & CHARA_FULL)) {
        if (!(gTourChara->flags & CHARA_TYPE) && ENTRY.num != 0) {
            TourChara_ChangeChara();
            gTourChara->form[SIDE]++;
            if (gTourChara->form[SIDE] > ENTRY.num - 1) {
                gTourChara->form[SIDE] = 0;
            }
            TourChara_SetForm(SIDE);
            PLAY_SE(SE_MOVE);
        }
    } else if ((gPad[0].pressed & PAD_CIRCLE) && (gTourChara->flags & CHARA_CARD) &&
               !(gTourChara->flags & CHARA_FULL)) {
        if (!(gTourChara->flags & CHARA_TYPE)) {
            TourChara_ChangeChara();
            FORM = gTourChara->form[SIDE];
            SIDE ^= 1;
            TourChara_SetFaces(SIDE);
            TourChara_SetForm(SIDE);
            gTourChara->form[SIDE] = FORM;
            PLAY_SE(SE_OK);
        }
    } else if ((gPad[0].pressed & PAD_CROSS) && !(gTourChara->flags & CHARA_FULL)) {
        if (gTourChara->flags & CHARA_TYPE) {
            if (gTourChara->flags & CHARA_COLOR) {
                PLAY_SE(SE_OK);
                ADD_ENTRANT(ENTRY.id, gTourChara->type[SIDE], IDX);
                Movie_GotoLabel(&gTourChara->movie[ANIM_TYPE], "fr_color_select_out");
                gTourChara->colorOld[SIDE] = gTourChara->color[SIDE];
                END_ENTRANT();
            } else {
                switch (gTourChara->type[SIDE]) {
                    case TYPE_CUSTOM:
                        gTourChara->flags |= CHARA_CUSTOM;
                        /* fallthrough */
                    case TYPE_NORMAL:
                        PLAY_SE(SE_OK);
                        if (ENTRY.id == CHARA_RANDOM) {
                            s32 id;
                            s32 found;
                            s32 idx;

                            /* The entry for a character by chance; 98 is never taken. */
                            Movie_GotoLabel(&gTourChara->movie[ANIM_TYPE], "fr_type_out");
                            srand((s32)func_00339410());
                            while (1) {
                                idx = rand() % gTourChara->num;
                                found = gTourChara->list[SIDE][idx].id;
                                if (found < CHARA_RANDOM && found != CHARA_98) {
                                    id = found;
                                    break;
                                }
                            }
                            if (gTourChara->list[SIDE][idx].num != 0) {
                                id = gTourChara->list[SIDE][idx].list[rand() % gTourChara->list[SIDE][idx].num];
                            }
                            gTourChara->color[SIDE] = rand() % func_0024B6C8(id);
                            ADD_ENTRANT(id, gTourChara->type[SIDE], idx);
                            END_ENTRANT();
                        } else {
                            Movie_GotoLabel(&gTourChara->movie[ANIM_TYPE], "fr_color_select");
                            gTourChara->flags |= CHARA_COLOR;
                            SET_COLOR();
                        }
                        break;
                    case TYPE_EDIT:
                        if (ENTRY.id == CHARA_RANDOM) {
                            PLAY_SE(SE_NO);
                        } else if (!(gTourChara->flags & (CHARA_EDIT | CHARA_EDIT_PAD_2))) {
                            gTourChara->flags |= CHARA_EDIT;
                            PLAY_SE(SE_OK);
                        }
                        break;
                }
            }
        } else {
            gTourChara->flags |= CHARA_TYPE;
            if (IDX >= OWN_CHARAS) {
                gTourChara->flags |= CHARA_IS_OWN(gTourChara->entrants);
                gTourChara->flags |= CHARA_COLOR;
                ADD_ENTRANT(ENTRY.id, TYPE_CUSTOM, IDX);
                SET_COLOR();
                Movie_GotoLabel(&gTourChara->movie[ANIM_TYPE], "fr_color_select_in");
                PLAY_SE(SE_OK);
            } else {
                if (ENTRY.id == CHARA_RANDOM) {
                    gTourChara->types = 2;
                    if (gTourChara->type[SIDE] == TYPE_EDIT) {
                        gTourChara->type[SIDE] = TYPE_NORMAL;
                    }
                } else {
                    gTourChara->types = TYPES;
                }
                Movie_GotoLabel(&gTourChara->movie[ANIM_TYPE], "fr_type_in");
                PLAY_SE_1(0);
            }
        }
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        if (gTourChara->flags & CHARA_TYPE) {
            if (gTourChara->flags & CHARA_COLOR) {
                Movie_GotoLabel(&gTourChara->movie[ANIM_TYPE], "fr_color_select_out");
            } else {
                Movie_GotoLabel(&gTourChara->movie[ANIM_TYPE], "fr_type_out");
            }
            gTourChara->flags &= ~CHARA_TYPE;
            gTourChara->flags &= ~CHARA_COLOR;
            PLAY_SE(SE_BACK);
        } else if (gTourChara->entrants != 0) {
            if (gTourChara->flags & CHARA_IS_OWN(gTourChara->entrants)) {
                gTourChara->flags ^= CHARA_IS_OWN(gTourChara->entrants);
            }
            gTourChara->entrants--;
            TourChara_SetEntrants();
            if (gTourChara->flags & CHARA_FULL) {
                gTourChara->flags ^= CHARA_FULL;
            }
            if (gTourChara->flags & CHARA_LEAVE) {
                gTourChara->flags ^= CHARA_LEAVE;
            }
            PLAY_SE(SE_BACK);
        } else if (gTourChara->loadState == LOAD_DONE) {
            TourChara_Leave();
            *isOn = 0;
            PLAY_SE(SE_BACK);
        }
    }
}

/* Goes to the character edit screen and back. */
void TourChara_Edit(void) {
    s32 isEditing;
    s32 kind;

    if (!(gTourChara->flags & CHARA_EDIT_LOAD)) {
        gTourChara->flags |= CHARA_EDIT_LOAD;
        File_LoadStep(gGameWork->fileBase + 0xE, 0, 1);
        ScreenFade_Out(0, 0, 0);
    } else if (!(gTourChara->flags & CHARA_EDIT_OPEN)) {
        D_003876AC = (s32)File_LoadStep(0, 0, 0);
        if (D_003876AC != 0) {
            gTourChara->flags |= CHARA_EDIT_OPEN;
            if (gTourChara->flags & CHARA_EDIT) {
                if (SIDE != 0) {
                    gGameWork->edit.flags |= GAME_EDIT_SIDE_2;
                }
            } else if (gTourChara->flags & CHARA_EDIT_PAD_2) {
                if (SIDE != 0) {
                    gGameWork->edit.flags |= GAME_EDIT_SIDE_2;
                }
                gGameWork->edit.flags |= GAME_EDIT_PAD_2;
            }
            gGameWork->edit.idx = IDX;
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
            if (gTourChara->flags & CHARA_EDIT) {
                gTourChara->flags ^= CHARA_EDIT;
            } else if (gTourChara->flags & CHARA_EDIT_PAD_2) {
                gTourChara->flags ^= CHARA_EDIT_PAD_2;
            }
            gTourChara->flags &= ~CHARA_EDIT_LOAD;
            gTourChara->flags &= ~CHARA_EDIT_OPEN;
            gGameWork->edit.flags &= ~GAME_EDIT_PAD_2;
            gGameWork->edit.flags &= ~GAME_EDIT_SIDE_2;
            ScreenFade_In(0, 0, 0);
            Mem_Free((void *)D_003876AC);
            D_003876AC = 0;
            YesNo_Init(ARCHIVE_PART(gTourChara->archive, 22), gTourChara->texts);
        }
    }
}

#define SET_CARD(state)               \
    gTourChara->cardState = (state);  \
    gTourChara->wait = CARD_TIME

/* Reads the save data of the card in the second slot. */
void TourChara_StepCard(void) {
    if (gTourChara->cardState == 0) {
        return;
    }
    switch (gTourChara->cardState) {
        case CARD_CHECK:
            YesNo_SetQuestion(0);
            gTourChara->message = 0x22;
            YesNo_Control(0);
            if (--gTourChara->wait >= 0) {
                if (Mc_GetInfo(CARD) && gTourChara->wait <= 0) {
                    if (gMcPort[CARD].type != CARD_PS2) {
                        SET_CARD(CARD_NO_CARD);
                    } else if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_NO_CARD);
                    }
                }
            } else if (!Mc_CheckFiles(CARD, &gTourChara->save)) {
                if (gMcPort[CARD].type != CARD_PS2) {
                    SET_CARD(CARD_NO_CARD);
                } else if (Mc_IsError(gMcPort[CARD].result)) {
                    SET_CARD(CARD_NO_CARD);
                } else if (gMcPort[CARD].result < 0) {
                    gTourChara->cardState = CARD_NO_FILES;
                }
            } else {
                gTourChara->wait = CARD_TIME;
                gTourChara->cardState = CARD_READ;
            }
            break;
        case CARD_NO_FILES:
            YesNo_SetQuestion(0);
            gTourChara->message = 0x22;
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
            gTourChara->message = 8;
            if (--gTourChara->wait >= 0) {
                if (Mc_GetInfo(CARD)) {
                    if (Mc_IsError(gMcPort[CARD].result)) {
                        SET_CARD(CARD_READ_ERROR);
                    }
                }
            } else if (!Mc_Read(CARD, &gTourChara->data[1], SAVE_SIZE, &gTourChara->save)) {
                if (gMcPort[CARD].result < 0) {
                    SET_CARD(CARD_READ_ERROR);
                }
            } else if (gMcPort[CARD].flags & MC_SIZE_WRONG) {
                SET_CARD(CARD_BROKEN);
            } else if (Mc_Checksum((u32 *)&gTourChara->data[1], SAVE_SIZE, 0)) {
                SET_CARD(CARD_BROKEN);
            } else {
                gGameWork->save[0] = (SaveData *)&gTourChara->data[0];
                gGameWork->save[1] = (SaveData *)&gTourChara->data[1];
                gGameWork->flags |= 0x2000;
                SET_CARD(CARD_READ_OVER);
            }
            break;
        case CARD_READ_OVER:
            YesNo_SetQuestion(0);
            gTourChara->message = 10;
            if (--gTourChara->wait < 0) {
                TourChara_SetList();
                gTourChara->cardState = CARD_CLOSE;
            }
            break;
        case CARD_READ_ERROR:
            YesNo_SetQuestion(0);
            gTourChara->message = 9;
            if (--gTourChara->wait < 0) {
                gTourChara->cardState = CARD_ASK;
            }
            break;
        case CARD_BROKEN:
            YesNo_SetQuestion(0);
            gTourChara->message = 0x19;
            if (--gTourChara->wait < 0) {
                gTourChara->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_CARD:
            YesNo_SetQuestion(0);
            gTourChara->message = 5;
            if (--gTourChara->wait < 0) {
                gTourChara->cardState = CARD_ASK;
            }
            break;
        case CARD_NO_SAVE:
            YesNo_SetQuestion(0);
            gTourChara->message = 7;
            if (--gTourChara->wait < 0) {
                gTourChara->cardState = CARD_ASK;
            }
            break;
        case CARD_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            gTourChara->cardState = CARD_CLOSING;
            break;
        case CARD_CLOSING:
            YesNo_SetQuestion(0);
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gTourChara->cardState = 0;
                Mc_ResetStep();
            }
            break;
        case CARD_ASK:
            YesNo_SetQuestion(1);
            gTourChara->message = 0x30;
            if (gTourChara->answer > 0) {
                gTourChara->cardState = CARD_CLOSE;
                gTourChara->answer = 0;
            } else if (gTourChara->answer < 0) {
                if (--gTourChara->wait < 0) {
                    SET_CARD(CARD_CHECK);
                    gTourChara->answer = 0;
                    Mc_ResetStep();
                }
            } else {
                gTourChara->answer = YesNo_Control(0);
                gTourChara->wait = 12;
            }
            break;
    }
    YesNo_SetMessage(gTourChara->message);
    YesNo_Draw(1);
}

s32 TourChara_Run(s32 part) {
    s32 isOn = 1;
    s32 i;
    s32 j;

    TourChara_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        TourChara_Load();
        VifList_Send();
        Pad_UpdateSlow();
        Sound_Update();
        ScreenFade_Update();
        TourChara_Step();
        TourChara_Draw();
        Text_Draw();
        TourChara_StepCard();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (gTourChara->flags & (CHARA_EDIT | CHARA_EDIT_PAD_2)) {
            if (gTourChara->loadState == LOAD_DONE) {
                TourChara_Edit();
            }
        } else if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            if (gTourChara->loadState == LOAD_DONE) {
                break;
            }
        } else if (gTourChara->flags & CHARA_LEAVE) {
            if (gTourChara->flags & CHARA_LEAVE_NOW) {
                TourChara_Leave();
                for (i = 0; i < gTourChara->players; i++) {
                    TOUR_STATE.entrants.entrant[i].chara = gTourChara->entrant[i];
                    TOUR_STATE.entrants.entrant[i].unk4 = gTourChara->entrantIdx[i];
                    TOUR_STATE.entrants.entrant[i].color = gTourChara->entrantColor[i];
                    TOUR_STATE.entrants.entrant[i].unk6 = i;
                    TOUR_STATE.entrants.entrant[i].flags |= ENTRANT_PLAYER;
                    if (gTourChara->entrantType[i] != TYPE_NORMAL) {
                        TOUR_STATE.entrants.entrant[i].flags |= ENTRANT_ITEMS;
                        for (j = 0; j < TOUR_SLOTS; j++) {
                            TOUR_STATE.entrants.entrant[i].item[j] =
                                gTourChara->data[gTourChara->entrantSide[i]].charas.chara[gTourChara->entrantIdx[i]].item[j].id;
                        }
                    }
                    if (gTourChara->flags & CHARA_IS_OWN(i)) {
                        TOUR_STATE.entrants.entrant[i].flags |= ENTRANT_OWN;
                    }
                }
            } else {
                if (gPad[0].pressed & PAD_CROSS) {
                    PLAY_SE(SE_OK);
                    gTourChara->flags |= CHARA_LEAVE_NOW;
                }
                if (Voice_GetStat() == 5) {
                    gTourChara->flags |= CHARA_LEAVE_NOW;
                }
            }
        } else if (gTourChara->cardState == 0) {
            TourChara_Control(&isOn);
        }
    }
    *(SaveBlock *)gSaveData = gTourChara->data[0];
    *(SaveCharas *)gGameWork->unk4D0 = gTourChara->data[1].charas;
    *(SaveSkills *)gGameWork->unk4D4 = gTourChara->data[1].skills;
    gGameWork->save[0] = NULL;
    gGameWork->save[1] = NULL;
    TourChara_Term();
    VifList_Reset();
    return isOn;
}
