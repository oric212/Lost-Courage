#include "common.h"
#include "menu/pass_screen.h"
#include "menu/pass_old.h"
#include "sys/password.h"

/*
 * The entry of a password for a character. A correct one, also of the first Budokai Tenkaichi, gives a character that
 * the player puts into one of the ten places of the save data, which is then saved.
 */

#define INPUT_MOVIES 3
#define INPUT_TEXTURES 27
#define INPUT_LINES 3 /* of the list on the screen */
#define INPUT_REPEAT 6 /* pictures between two steps of the cursor */

#define PASS_LETTERS 36
#define PASS_ROW 16 /* letters in one line of the password */

#define KEY_PAGES 2
#define KEY_ROWS 3
#define KEY_COLUMNS 14
#define KEY_END '\1'
#define KEY_DELETE '\2'
#define KEY_LAST_ROW (KEY_ROWS - 1)
#define KEY_LAST_COLUMN (KEY_COLUMNS - 1)

#define FACE_FILE 0x5EE
#define FACE_FILE_SIZE 0xB000
#define FACE_SIZE 0x10560

/* PassInput.text */
#define TEXT_CORRECT 5
#define TEXT_WRONG 6
#define TEXT_REFUSED 7 /* one of three phrases that only get an answer (guess) */
#define TEXT_CHOOSE 8
#define TEXT_OVERWRITE 9

#define ITEM_NOT_FROM_PASS 0x41 /* bits of an item that a password cannot give */

/* A character of the first Budokai Tenkaichi. */
typedef struct {
    s32 id;
    s32 chara; /* in this game, negative: it is missing (guess) */
    s32 set[5]; /* of items, by level */
} OldChara; /* 0x1C */

/* The items that stand for a level. */
typedef struct {
    s32 id;
    s32 item[7]; /* negative: none */
} OldSet; /* 0x20 */

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    u32 *names; /* 0x10 */
    u32 *forms;
    u32 *windowTexts;
    Item *item;
    s32 oldCharaNum; /* 0x20 */
    OldChara *oldChara;
    s32 oldSetNum;
    OldSet *oldSet;
    void *faceFile; /* 0x30 */
    ScreenTex *face;
    Movie movie[INPUT_MOVIES];      /* 0x38: background, screen, question */
    ScreenTex *tex[INPUT_TEXTURES]; /* 0xB0 */
    MoviePic *picture[34];          /* 0x11C */
    MoviePic *backPicture[3];       /* 0x1A4 */
    MoviePic *askPicture[3];        /* 0x1B0 */
    s32 cursor;                     /* 0x1BC: in the list of the save data's places */
    s32 top;
    s32 answer; /* of the window: 1 yes, below 0 no; of the question: 0 yes, 1 no */
    s32 column; /* 0x1C8: the chosen key */
    s32 row;
    s32 pos; /* in the password */
    char password[PASS_LETTERS + 4];
    s32 flags; /* 0x1FC */
    s32 time;
    s32 page; /* 0: big letters, 1: small ones */
    s32 mode; /* INPUT_MODE_* */
    s32 nextMode;
    s32 text; /* 0x210: what the guide says */
    s32 message;
    s32 state; /* SAVE_*, 0: the player has control */
    s32 wait;
    McSave save;     /* 0x220 */
    SaveChara chara; /* 0x640: from the password */
    f32 backX;       /* 0x664 */
    s32 eye;         /* frames of the faces */
    s32 mouth;
    s32 eye2; /* 0x670 */
    s32 mouth2;
    s32 faceState; /* FACE_* */
    f32 faceAlpha;
    s32 repeat; /* 0x680 */
    s32 charaNum;
    CharaEntry *charas;
} PassInput; /* 0x68C */

/* PassInput.flags */
#define INPUT_SAVED 1 /* guess */
#define INPUT_LEAVE 2
#define INPUT_WRONG 4 /* tells that the password is wrong */
#define INPUT_CHOOSE 8 /* the player chooses a place */
#define INPUT_ASK 0x10 /* whether to overwrite the place */
#define INPUT_GUIDE_2 0x20
#define INPUT_FACE_WANTED 0x40
#define INPUT_FACE_READY 0x80

#define INPUT_MODE_KEYS 0
#define INPUT_MODE_LIST 1

/* PassInput.faceState */
enum {
    FACE_ADD = 1,
    FACE_LOAD,
    FACE_READ,
    FACE_WAIT,
    FACE_START,
    FACE_START_2
};

/* The keys on the screen; '\0': there is none. */
char gKeys[KEY_PAGES][KEY_ROWS][KEY_COLUMNS] = {
    { "ABCDEFGHIJKLMN", "OPQRSTUVWXYZ\0\2", "#$%&@!?-+*()\0\1" },
    { "abcdefghijklmn", "opqrstuvwxyz\0\2", "#$%&@!?-+*()\0\1" },
};

PassInput *gPassInput = NULL;

#define TEX(i, clut) TEX_PICTURE(gPassInput->tex[i], clut)

/* Where the cursor stands in the password: the first two lines have groups of four letters. */
s32 PassInput_CursorX(void) {
    s32 column = gPassInput->pos % PASS_ROW;

    if (gPassInput->pos / PASS_ROW < 2) {
        return column / 4 * 108 + column % 4 * 24;
    }
    return column % 4 * 24 + 160;
}

s32 PassInput_CursorY(void) {
    return gPassInput->pos / PASS_ROW * 36;
}

#define KEY(letter, x, y) \
    case letter:          \
        rect->left = (x); \
        rect->top = (y);  \
        break;

/* Where a letter is in the picture of the keys. */
void PassInput_GetLetterRect(MovieRect *rect, char letter) {
    switch (letter) {
    KEY('A', 56, 8)
    KEY('B', 80, 8)
    KEY('C', 104, 8)
    KEY('D', 128, 8)
    KEY('E', 152, 8)
    KEY('F', 176, 8)
    KEY('G', 200, 8)
    KEY('H', 288, 8)
    KEY('I', 312, 8)
    KEY('J', 336, 8)
    KEY('K', 360, 8)
    KEY('L', 384, 8)
    KEY('M', 408, 8)
    KEY('N', 432, 8)
    KEY('O', 56, 48)
    KEY('P', 80, 48)
    KEY('Q', 104, 48)
    KEY('R', 128, 48)
    KEY('S', 152, 48)
    KEY('T', 176, 48)
    KEY('U', 200, 48)
    KEY('V', 288, 48)
    KEY('W', 312, 48)
    KEY('X', 336, 48)
    KEY('Y', 360, 48)
    KEY('Z', 384, 48)
    KEY('a', 56, 136)
    KEY('b', 80, 136)
    KEY('c', 104, 136)
    KEY('d', 128, 136)
    KEY('e', 152, 136)
    KEY('f', 176, 136)
    KEY('g', 200, 136)
    KEY('h', 288, 136)
    KEY('i', 312, 136)
    KEY('j', 336, 136)
    KEY('k', 360, 136)
    KEY('l', 384, 136)
    KEY('m', 408, 136)
    KEY('n', 432, 136)
    KEY('o', 56, 174)
    KEY('p', 80, 174)
    KEY('q', 104, 174)
    KEY('r', 128, 174)
    KEY('s', 152, 174)
    KEY('t', 176, 174)
    KEY('u', 200, 174)
    KEY('v', 288, 174)
    KEY('w', 312, 174)
    KEY('x', 336, 174)
    KEY('y', 360, 174)
    KEY('z', 384, 174)
    KEY('#', 56, 88)
    KEY('$', 80, 88)
    KEY('%', 104, 88)
    KEY('&', 128, 88)
    KEY('@', 152, 88)
    KEY('!', 176, 88)
    KEY('?', 200, 88)
    KEY('-', 288, 88)
    KEY('+', 312, 88)
    KEY('*', 336, 88)
    KEY('(', 360, 88)
    KEY(')', 384, 88)
    KEY(KEY_DELETE, 432, 48)
    KEY(KEY_END, 432, 88)
    default:
        rect->left = 0;
        rect->top = 0;
        break;
    }
    rect->right = rect->left + 24;
    rect->bottom = rect->top + 32;
}

void PassInput_GetKeyRect(MovieRect *rect, s32 page, s32 row, s32 column) {
    PassInput_GetLetterRect(rect, gKeys[page][row][column]);
}

/* Takes the chosen place's character out of the teams. */
void PassInput_ClearTeams(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++) {
        for (j = 0; j < 5; j++) {
            if (gGameWork->unk390[i * 5 + j] == gPassInput->cursor + PASS_CHARA_FIRST) {
                gGameWork->unk408[i * 5 + j] = 0;
            }
        }
    }
}

/* Loads the character's face, one step for each picture. */
void PassInput_StepFace(void) {
    ScreenTex *tex;

    switch (gPassInput->faceState) {
    case FACE_START:
        gPassInput->faceState = FACE_START_2;
        break;
    case FACE_START_2:
        if (gPassInput->flags & INPUT_FACE_WANTED) {
            gPassInput->flags ^= INPUT_FACE_WANTED;
        }
        gPassInput->faceState = FACE_ADD;
        break;
    case FACE_ADD:
        File_QueueAdd(gPassInput->chara.chara + FACE_FILE, gPassInput->faceFile, 1);
        File_QueueStep(1);
        gPassInput->faceState = FACE_LOAD;
        break;
    case FACE_LOAD:
        if (File_QueueStep(0)) {
            gPassInput->faceState = FACE_READ;
        }
        break;
    case FACE_READ:
        func_002B24C8(gPassInput->faceFile, gPassInput->face, 0);
        tex = gPassInput->face;
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
        gPassInput->picture[26] = TEX_PICTURE(tex, 0);
        gPassInput->flags |= INPUT_FACE_READY;
        gPassInput->faceState = FACE_WAIT;
        break;
    case FACE_WAIT:
        if (gPassInput->flags & INPUT_FACE_WANTED) {
            gPassInput->faceState = FACE_START_2;
        }
        break;
    }
}

/* Can the player choose this character in the game? (guess) */
s32 PassInput_HasChara(s32 chara) {
    s32 i;

    for (i = 0; i < gPassInput->charaNum; i++) {
        if (gPassInput->charas[i].list[0] == chara) {
            return 1;
        }
    }
    return 0;
}

void PassInput_LoadFace(void) {
    if (gPassInput->flags & INPUT_FACE_READY) {
        gPassInput->flags ^= INPUT_FACE_READY;
    } else {
        gPassInput->faceState = FACE_START;
    }
    gPassInput->flags |= INPUT_FACE_WANTED;
}

void PassInput_Init(s32 part) {
    s32 i;

    gPassInput = Mem_Alloc(sizeof(PassInput));
    memset(gPassInput, 0, sizeof(PassInput));
    if (PASS_FLAGS & PASS_GUIDE_2) {
        gPassInput->flags |= INPUT_GUIDE_2;
    }
    gPassInput->file = ARCHIVE_PART(gDataFile, part);
    gPassInput->archive = func_002B24C8(gPassInput->file, NULL, 0);
    for (i = 0; i < INPUT_TEXTURES; i++) {
        s32 parts[INPUT_TEXTURES] = { 26, 2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14,
                                      15, 16, 17, 19, 20, 21, 28, 29, 30, 18, 34, 35, 36 };

        TexFile_Fix(&gPassInput->tex[i], ARCHIVE_PART(gPassInput->archive, parts[i]),
                    ARCHIVE_PART(gPassInput->archive, parts[i]));
    }
    gPassInput->picture[0] = TEX(12, 0);
    gPassInput->picture[1] = TEX(6, 0);
    gPassInput->picture[2] = TEX(19, 0);
    gPassInput->picture[3] = TEX(7, 0);
    gPassInput->picture[4] = TEX(10, 0);
    gPassInput->picture[5] = TEX(11, 0);
    gPassInput->picture[6] = TEX(10, 0);
    gPassInput->picture[7] = TEX(8, 0);
    gPassInput->picture[8] = TEX(9, 0);
    if (gPassInput->flags & INPUT_GUIDE_2) {
        gPassInput->picture[9] = TEX(21, 0);
        gPassInput->picture[10] = TEX(21, 0);
        gPassInput->picture[11] = TEX(21, 0);
    } else {
        gPassInput->picture[12] = TEX(20, 0);
        gPassInput->picture[13] = TEX(20, 0);
        gPassInput->picture[14] = TEX(20, 0);
    }
    gPassInput->picture[15] = TEX(22, 1);
    gPassInput->picture[16] = TEX(1, 0);
    gPassInput->picture[17] = TEX(22, 0);
    gPassInput->picture[18] = TEX(5, 0);
    gPassInput->picture[19] = TEX(13, 0);
    gPassInput->picture[20] = TEX(2, 1);
    gPassInput->picture[21] = TEX(2, 0);
    gPassInput->picture[22] = TEX(3, 0);
    gPassInput->picture[25] = TEX(4, 0);
    gPassInput->picture[27] = TEX(18, 0);
    gPassInput->picture[30] = TEX(16, 0);
    gPassInput->picture[31] = TEX(16, 1);
    gPassInput->picture[32] = TEX(14, 0);
    gPassInput->picture[33] = TEX(15, 0);
    gPassInput->backPicture[2] = TEX(0, 1);
    gPassInput->backPicture[1] = TEX(0, 0);
    gPassInput->backPicture[0] = TEX(0, 2);
    gPassInput->askPicture[0] = TEX(24, 0);
    gPassInput->askPicture[1] = TEX(25, 0);
    gPassInput->askPicture[2] = TEX(26, 0);
    Movie_Open(&gPassInput->movie[0], (u8 *)ARCHIVE_PART(gPassInput->archive, 27), gPassInput->backPicture);
    Movie_SetRate(&gPassInput->movie[0], 60);
    Movie_Open(&gPassInput->movie[1], (u8 *)ARCHIVE_PART(gPassInput->archive, 1), gPassInput->picture);
    Movie_SetRate(&gPassInput->movie[1], 60);
    Movie_Open(&gPassInput->movie[2], (u8 *)ARCHIVE_PART(gPassInput->archive, 33), gPassInput->askPicture);
    gPassInput->texts = ARCHIVE_PART(gPassInput->archive, 24);
    gPassInput->voiceTexts = ARCHIVE_PART(gPassInput->archive, 25);
    gPassInput->names = ARCHIVE_PART(gPassInput->archive, 22);
    gPassInput->forms = ARCHIVE_PART(gPassInput->archive, 23);
    gPassInput->windowTexts = ARCHIVE_PART(gPassInput->archive, 31);
    gPassInput->item = (Item *)(ARCHIVE_PART(gPassInput->archive, 37) + 1);
    {
        u32 *files[2];

        files[0] = ARCHIVE_PART(gPassInput->archive, 41);
        files[1] = ARCHIVE_PART(gPassInput->archive, 40);
        gPassInput->oldCharaNum = files[0][0];
        gPassInput->oldSetNum = files[1][0];
        gPassInput->oldChara = (OldChara *)(files[0] + 1);
        gPassInput->oldSet = (OldSet *)(files[1] + 1);
    }
    gPassInput->charas = (CharaEntry *)(ARCHIVE_PART(gPassInput->archive, 42) + 1);
    gPassInput->charaNum = *ARCHIVE_PART(gPassInput->archive, 42);
    YesNo_Init(ARCHIVE_PART(gPassInput->archive, 32), gPassInput->windowTexts);
    gPassInput->message = -1;
    gPassInput->save.icon[0] = ARCHIVE_PART(gPassInput->archive, 39);
    gPassInput->save.iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gPassInput->save.title, SAVE_TITLE);
    gPassInput->save.titleBreak = SAVE_TITLE_BREAK;
    Mc_SetNames(&gPassInput->save, "DBZT2", -1, -1, 1);
    gPassInput->faceFile = Mem_Alloc(FACE_FILE_SIZE);
    gPassInput->face = Mem_Alloc(FACE_SIZE);
    gPassInput->faceState = FACE_WAIT;
}

void PassInput_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < INPUT_MOVIES; i++) {
        Movie_Close(&gPassInput->movie[i]);
    }
    Mem_Free(gPassInput->faceFile);
    Mem_Free(gPassInput->face);
    Mem_Free(gPassInput->archive);
    Mem_Free(gPassInput);
}

void PassInput_StepMovies(void) {
    MovieRef ref;
    MovieRect rect;
    s32 i;

    if (gPassInput->repeat > 0) {
        gPassInput->repeat--;
    }
    if (Movie_GetFlags(&gPassInput->movie[1]) & MOVIE_END) {
        rect.left = 0;
        if (gPassInput->flags & INPUT_CHOOSE) {
            rect.top = 0;
        } else {
            rect.top = 32;
        }
        rect.right = rect.left + 512;
        rect.bottom = rect.top + 32;
        Movie_FindClip(&gPassInput->movie[1], "mc_button_icon", &ref);
        Movie_SetClipRect(&gPassInput->movie[1], &ref, &rect);
    }
    for (i = 0; i < INPUT_MOVIES; i++) {
        Movie_Step(&gPassInput->movie[i]);
    }
}

void PassInput_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;
    s32 y;

    movie = &gPassInput->movie[0];
    rect.left = 0;
    rect.top = 0;
    rect.right = 512;
    rect.bottom = 256;
    Movie_FindClip(movie, "mc_bg", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gPassInput->backX, NULL, -0.25f, 0.0f);
    movie = &gPassInput->movie[1];
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gPassInput->texts, gPassInput->text, 1);
    if (gPassInput->flags & INPUT_GUIDE_2) {
        Movie_FindClip(movie, "mc_guide_eye_v1", &ref);
        ScreenEye_Update(movie, &ref, &gPassInput->eye2, 1);
        Movie_FindClip(movie, "mc_guide_mouth_v1", &ref);
        ScreenMouth_Update(movie, &ref, &gPassInput->mouth2, 3);
    } else {
        Movie_FindClip(movie, "mc_guide_eye", &ref);
        ScreenEye_Update(movie, &ref, &gPassInput->eye, 1);
        Movie_FindClip(movie, "mc_guide_mouth", &ref);
        ScreenMouth_Update(movie, &ref, &gPassInput->mouth, 3);
    }
    Movie_FindClip(movie, "mc_cursor_t", &ref);
    Movie_SetClipPos(movie, &ref, PassInput_CursorX(), PassInput_CursorY());
    Movie_FindClip(movie, "mc_cursor_l", &ref);
    PassInput_GetKeyRect(&rect, 0, gPassInput->row, gPassInput->column);
    Movie_SetClipPos(movie, &ref, rect.left - 56, rect.top - 8);
    {
        char name[64];

        for (i = 0; i < PASS_LETTERS; i++) {
            sprintf(name, "mc_password_font_%02d", i);
            Movie_FindClip(movie, name, &ref);
            if (gPassInput->password[i] == '\0') {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                PassInput_GetLetterRect(&rect, gPassInput->password[i]);
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
    }
    rect.left = 0;
    rect.top = gPassInput->page * 32;
    rect.right = 256;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_password_text", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = 0;
    rect.top = gPassInput->page * 64;
    rect.right = 512;
    rect.bottom = rect.top + 64;
    Movie_FindClip(movie, "mc_password_input_underline", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = 0;
    rect.top = gPassInput->page * 128;
    rect.right = 512;
    rect.bottom = rect.top + 128;
    Movie_FindClip(movie, "mc_password_code", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_name", &ref);
    ScreenText_DrawFit225(movie, &ref, 0, 0, gPassInput->names, gPassInput->chara.chara, 0);
    Movie_FindClip(movie, "mc_form", &ref);
    ScreenText_DrawFit212(movie, &ref, 0, 0, gPassInput->forms, gPassInput->chara.chara, 0);
    {
        char name[32];

        for (i = 0; i < INPUT_LINES; i++) {
            sprintf(name, "mc_memory_name_%d", i);
            Movie_FindClip(movie, name, &ref);
            if (SaveChara_IsUsed(&PASS_CHARA(gPassInput->top + i))) {
                ScreenText_DrawFit225(movie, &ref, 0, 0, gPassInput->names, PASS_CHARA(gPassInput->top + i).chara, 0);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
            sprintf(name, "mc_memory_form_%d", i);
            Movie_FindClip(movie, name, &ref);
            if (SaveChara_IsUsed(&PASS_CHARA(gPassInput->top + i))) {
                ScreenText_DrawFit212(movie, &ref, 0, 0, gPassInput->forms, PASS_CHARA(gPassInput->top + i).chara, 0);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    Movie_FindClip(movie, "mc_memory_csr_on", &ref);
    Movie_SetClipPos(movie, &ref, 0, (gPassInput->cursor - gPassInput->top) * 58);
    Movie_FindClip(movie, "mc_arrow_memory", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    Movie_FindClip(movie, "mc_yazirusi_t", &ref);
    if (gPassInput->top <= 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    rect.left = 32;
    rect.top = 0;
    rect.right = 64;
    rect.bottom = 32;
    Movie_FindClip(movie, "mc_yazirusi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gPassInput->top >= PASS_CHARAS - INPUT_LINES) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    y = (u32)(gPassInput->top * 187.52f / 10.0f);
    Movie_FindClip(movie, "mc_ber", &ref);
    Movie_SetClipScale(movie, &ref, 1.0f, 1.7579998f);
    Movie_SetClipPos(movie, &ref, 0, y);
    if (gPassInput->flags & INPUT_FACE_READY) {
        gPassInput->faceAlpha += 0.075f;
        if (gPassInput->faceAlpha >= 1.0f) {
            gPassInput->faceAlpha = 1.0f;
        }
    } else {
        gPassInput->faceAlpha = 0.0f;
    }
    Movie_FindClip(movie, "mc_dummy_face", &ref);
    Movie_SetClipAlpha(movie, &ref, gPassInput->faceAlpha);
    movie = &gPassInput->movie[2];
    {
        char names[2][64] = { "mc_yesno_plate_yes", "mc_yesno_plate_no" };

        for (i = 0; i < 2; i++) {
            Movie_FindClip(movie, names[i], &ref);
            if (i == gPassInput->answer) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        char names[2][64] = { "mc_yesno_off_yes", "mc_yesno_off_no" };

        for (i = 0; i < 2; i++) {
            rect.left = 0;
            rect.top = i * 64;
            rect.right = 128;
            rect.bottom = i * 64 + 64;
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (i == gPassInput->answer) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        char names[2][64] = { "mc_yesno_off_yes", "mc_yesno_off_no" };
        f32 alpha;

        rect.left = 0;
        rect.right = 128;
        rect.top = gPassInput->answer * 64;
        rect.bottom = rect.top + 64;
        Movie_FindClip(movie, names[gPassInput->answer], &ref);
        alpha = Movie_GetClipAlpha(movie, &ref);
        Movie_FindClip(movie, "mc_yesno_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_yesno_on_cursor", &ref);
        Movie_SetClipPos(movie, &ref, 0, gPassInput->answer * 65);
        Movie_SetClipAlpha(movie, &ref, alpha);
    }
    for (i = 0; i < INPUT_MOVIES; i++) {
        if (i != 2) {
            Movie_Draw(&gPassInput->movie[i]);
        }
    }
    Text_Draw();
    Movie_Draw(&gPassInput->movie[2]);
}

/* Turns the entered text into a character: above 0 if it is correct, below 0 for the texts that only get an answer. */
s32 PassInput_Read(void) {
    OldPassword old;
    PassChara pass;
    s32 ret;
    s32 i;
    s32 j;

    SaveChara_Clear(&gPassInput->chara);
    memset(&old, 0, sizeof(old));
    if (func_00325B74(gPassInput->password, "JaanaMinna-!ShindaraMataAouna-!") == 0
        || func_00325B74(gPassInput->password, "GahahaSaikouda!!!-Saikounokibunda!!!") == 0
        || func_00325B74(gPassInput->password, "DoumoSumimasenOmataseshimashita") == 0) {
        return -1;
    }
    for (i = 0; i < PASS_LETTERS; i++) {
        old.letter[i] = gPassInput->password[i];
    }
    if (OldPassword_Read(&old, 1) == 0) {
        s32 chara = -1;
        s32 set = 0;

        for (i = 0; i < gPassInput->oldCharaNum; i++) {
            if (gPassInput->oldChara[i].id == old.value[0]) {
                s32 level;

                chara = gPassInput->oldChara[i].chara;
                if (old.value[1] > 80) {
                    level = 4;
                } else if (old.value[1] > 60) {
                    level = 3;
                } else if (old.value[1] > 40) {
                    level = 2;
                } else if (old.value[1] > 20) {
                    level = 1;
                } else {
                    level = 0;
                }
                set = gPassInput->oldChara[i].set[level];
                break;
            }
        }
        if (chara >= 0) {
            gPassInput->chara.chara = chara;
            for (i = 0; i < gPassInput->oldSetNum; i++) {
                if (gPassInput->oldSet[i].id == set) {
                    for (j = 0; j < 7; j++) {
                        if (gPassInput->oldSet[i].item[j] >= 0) {
                            gPassInput->chara.item[j].id = gPassInput->oldSet[i].item[j];
                        }
                    }
                    break;
                }
            }
            gPassInput->chara.flags = 1;
            ret = 1;
        } else {
            ret = 0;
        }
    } else {
        s32 isEnd = 0;

        for (i = 0; i < PASS_LETTERS; i++) {
            if (isEnd) {
                if (gPassInput->password[i] != '\0') {
                    return 0;
                }
            } else {
                isEnd = gPassInput->password[i] == '\0';
            }
        }
        ret = Password_ReadChara(&pass, gPassInput->password);
        if (ret > 0) {
            if ((u32)pass.ai >= 3) {
                return 0;
            }
            gPassInput->chara.chara = pass.chara;
            for (i = 0; i < 7; i++) {
                gPassInput->chara.item[i].id = pass.item[i];
            }
            gPassInput->chara.unk1E = pass.ai;
            gPassInput->chara.flags = 1;
        }
        for (i = 0; i < 7; i++) {
            s32 id = gPassInput->chara.item[i].id;
    
            if (id != 0) {
                if (gPassInput->item[id - 1].flags & ITEM_NOT_FROM_PASS) {
                    ret = 0;
                }
                if (!Items_CanCarry(id - 1, gPassInput->chara.chara, gPassInput->item)) {
                    ret = 0;
                }
            }
        }
    }
    if (ret > 0 && !PassInput_HasChara(gPassInput->chara.chara)) {
        return 0;
    }
    return ret;
}

#define SAY() ScreenVoice_Play(gPassInput->voiceTexts, PASS_VOICE, PASS_VOICE_2, 0, gPassInput->text)

void PassInput_PlaySounds(void) {
    if (Movie_GetFlags(&gPassInput->movie[1]) & MOVIE_SOUND) {
        SAY();
    }
    if (Movie_GetFlags(&gPassInput->movie[1]) & MOVIE_SOUND_N(0)) {
        Sound_Play(2, 3, 0x40, 0x40, 1);
    }
    if (Movie_GetFlags(&gPassInput->movie[1]) & MOVIE_SOUND_N(1)) {
        Sound_Play(2, 4, 0x40, 0x40, 1);
    }
}

#define KEY_AT_CURSOR gKeys[gPassInput->page][gPassInput->row][gPassInput->column]

void PassInput_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gPassInput->movie[1])) {
        return;
    }
    if (gPassInput->state != SAVE_OVER) {
        return;
    }
    if (gPassInput->mode == INPUT_MODE_KEYS) {
        if (gPassInput->flags & INPUT_WRONG) {
            if (gPad[0].pressed & (PAD_CROSS | PAD_TRIANGLE)) {
                gPassInput->flags &= ~INPUT_WRONG;
                PLAY_SE(SE_OK);
                Movie_GotoLabel(&gPassInput->movie[1], "fr_failure_out");
            }
        } else if (gPad[0].repeat & PAD_UP) {
            do {
                gPassInput->row--;
                if (gPassInput->row < 0) {
                    gPassInput->row = KEY_LAST_ROW;
                }
            } while (KEY_AT_CURSOR == '\0');
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            do {
                gPassInput->row++;
                if (gPassInput->row >= KEY_ROWS) {
                    gPassInput->row = 0;
                }
            } while (KEY_AT_CURSOR == '\0');
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_LEFT) {
            do {
                gPassInput->column--;
                if (gPassInput->column < 0) {
                    gPassInput->column = KEY_LAST_COLUMN;
                }
            } while (KEY_AT_CURSOR == '\0');
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_RIGHT) {
            do {
                gPassInput->column++;
                if (gPassInput->column >= KEY_COLUMNS) {
                    gPassInput->column = 0;
                }
            } while (KEY_AT_CURSOR == '\0');
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_L1) {
            if (gPassInput->pos > 0) {
                gPassInput->pos--;
                PLAY_SE(SE_BACK);
            }
        } else if (gPad[0].repeat & PAD_R1) {
            gPassInput->pos++;
            if (gPassInput->pos >= PASS_LETTERS) {
                gPassInput->pos = PASS_LETTERS - 1;
            } else {
                PLAY_SE(SE_BACK);
            }
        } else if (gPad[0].pressed & PAD_CIRCLE) {
            if (gPassInput->page == 0) {
                gPassInput->page = 1;
            } else {
                gPassInput->page = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_START) {
            if (gPassInput->column != KEY_LAST_COLUMN || gPassInput->row != KEY_LAST_ROW) {
                PLAY_SE(SE_MOVE);
                gPassInput->column = KEY_LAST_COLUMN;
                gPassInput->row = KEY_LAST_ROW;
            }
        } else if (gPad[0].repeat & PAD_CROSS) {
            char key = KEY_AT_CURSOR;

            if (key == KEY_END) {
                if (gPad[0].pressed & PAD_CROSS) {
                    s32 result;

                    gPassInput->flags |= INPUT_SAVED;
                    result = PassInput_Read();
                    if (result > 0) {
                        PassInput_LoadFace();
                        ScreenFade_Out(0, 0, 0);
                        gPassInput->nextMode = INPUT_MODE_LIST;
                        Movie_GotoLabel(&gPassInput->movie[1], "fr_success");
                        Sound_Play(2, 1, 0x40, 0x40, 1);
                        gPassInput->text = TEXT_CORRECT;
                    } else {
                        gPassInput->flags |= INPUT_WRONG;
                        Movie_GotoLabel(&gPassInput->movie[1], "fr_failure");
                        Sound_Play(2, 2, 0x40, 0x40, 1);
                        if (result < 0) {
                            gPassInput->text = TEXT_REFUSED;
                            SAY();
                        } else {
                            gPassInput->text = TEXT_WRONG;
                            SAY();
                        }
                    }
                }
            } else if (key == KEY_DELETE) {
                if (gPassInput->password[gPassInput->pos] == '\0') {
                    if (gPassInput->pos > 0) {
                        gPassInput->pos--;
                        PLAY_SE(SE_BACK);
                    }
                    gPassInput->password[gPassInput->pos] = '\0';
                } else {
                    gPassInput->password[gPassInput->pos] = '\0';
                    PLAY_SE(SE_BACK);
                    if (gPassInput->pos > 0) {
                        gPassInput->pos--;
                    }
                }
            } else {
                if (gPassInput->password[gPassInput->pos] != key || gPassInput->pos < PASS_LETTERS - 1) {
                    Sound_Play(2, 0, 0x40, 0x40, 1);
                }
                gPassInput->password[gPassInput->pos] = KEY_AT_CURSOR;
                gPassInput->pos++;
                if (gPassInput->pos >= PASS_LETTERS) {
                    gPassInput->pos = PASS_LETTERS - 1;
                    gPassInput->column = KEY_LAST_COLUMN;
                    gPassInput->row = KEY_LAST_ROW;
                }
            }
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            ScreenFade_Out(0, 0, 0);
            *isOn = 0;
            gPassInput->flags |= INPUT_LEAVE;
            PLAY_SE(SE_BACK);
        }
    } else if (gPassInput->mode == INPUT_MODE_LIST) {
        if (!(gPassInput->flags & INPUT_CHOOSE)) {
            if (gPad[0].pressed & PAD_CROSS) {
                gPassInput->flags |= INPUT_CHOOSE;
                Movie_GotoLabel(&gPassInput->movie[1], "fr_memory_select");
                PLAY_SE(SE_OK);
                gPassInput->text = TEXT_CHOOSE;
                SAY();
            }
        } else if (gPassInput->flags & INPUT_ASK) {
            if (gPad[0].repeat & PAD_UP) {
                if (--gPassInput->answer < 0) {
                    gPassInput->answer = 1;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].repeat & PAD_DOWN) {
                if (++gPassInput->answer >= 2) {
                    gPassInput->answer = 0;
                }
                PLAY_SE(SE_MOVE);
            } else if ((gPad[0].pressed & PAD_CROSS) && gPassInput->answer == 0) {
                PASS_CHARA(gPassInput->cursor) = gPassInput->chara;
                PassInput_ClearTeams();
                gPassInput->wait = SAVE_WAIT;
                gPassInput->state = SAVE_ASK;
                gPassInput->answer = 0;
                YesNo_Move(0);
                YesNo_SetChoice(1);
                YesNo_SetSmall(1);
                YesNo_SetTitle(0);
                ScreenVoice_Stop();
                gPassInput->flags &= ~INPUT_ASK;
                Movie_GotoLabel(&gPassInput->movie[2], "fr_out");
                PLAY_SE(SE_OK);
            } else if ((gPad[0].pressed & PAD_TRIANGLE)
                       || ((gPad[0].pressed & PAD_CROSS) && gPassInput->answer == 1)) {
                gPassInput->flags &= ~INPUT_ASK;
                Movie_GotoLabel(&gPassInput->movie[2], "fr_out");
                PLAY_SE(SE_BACK);
                gPassInput->text = TEXT_CHOOSE;
                SAY();
            }
        } else if ((gPad[0].repeat & PAD_UP) && gPassInput->repeat <= 0) {
            gPassInput->cursor--;
            if (gPassInput->cursor < 0) {
                gPassInput->cursor = 0;
            } else {
                PLAY_SE(SE_MOVE);
            }
            if (gPassInput->cursor < gPassInput->top) {
                gPassInput->top = gPassInput->cursor;
            }
            gPassInput->repeat = INPUT_REPEAT;
        } else if ((gPad[0].repeat & PAD_DOWN) && gPassInput->repeat <= 0) {
            gPassInput->cursor++;
            if (gPassInput->cursor >= PASS_CHARAS) {
                gPassInput->cursor = PASS_CHARAS - 1;
            } else {
                PLAY_SE(SE_MOVE);
            }
            if (gPassInput->top < gPassInput->cursor - (INPUT_LINES - 1)) {
                gPassInput->top = gPassInput->cursor - (INPUT_LINES - 1);
            }
            gPassInput->repeat = INPUT_REPEAT;
        } else if (gPad[0].repeat & (PAD_L1 | PAD_LEFT)) {
            if (gPassInput->top > 0) {
                gPassInput->cursor -= INPUT_LINES;
                gPassInput->top -= INPUT_LINES;
                while (gPassInput->top < 0) {
                    gPassInput->cursor++;
                    gPassInput->top++;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPassInput->cursor > 0) {
                gPassInput->cursor = 0;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & (PAD_R1 | PAD_RIGHT)) {
            if (gPassInput->top < PASS_CHARAS - INPUT_LINES) {
                gPassInput->cursor += INPUT_LINES;
                gPassInput->top += INPUT_LINES;
                while (gPassInput->top > PASS_CHARAS - INPUT_LINES) {
                    gPassInput->cursor--;
                    gPassInput->top--;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPassInput->cursor < PASS_CHARAS - 1) {
                gPassInput->cursor = PASS_CHARAS - 1;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & PAD_L2) {
            if (gPassInput->cursor > 0) {
                gPassInput->cursor = 0;
                gPassInput->top = 0;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].repeat & PAD_R2) {
            if (gPassInput->cursor < PASS_CHARAS - 1) {
                gPassInput->cursor = PASS_CHARAS - 1;
                gPassInput->top = PASS_CHARAS - INPUT_LINES;
                PLAY_SE(SE_MOVE);
            }
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            ScreenFade_Out(0, 0, 0);
            gPassInput->flags &= ~INPUT_CHOOSE;
            PLAY_SE(SE_BACK);
            gPassInput->nextMode = INPUT_MODE_KEYS;
            ScreenVoice_Stop();
        } else if (gPad[0].pressed & PAD_CROSS) {
            if (SaveChara_IsUsed(&PASS_CHARA(gPassInput->cursor))) {
                gPassInput->flags |= INPUT_ASK;
                PLAY_SE(SE_OK);
                gPassInput->text = TEXT_OVERWRITE;
                SAY();
                Movie_SetRate(&gPassInput->movie[2], 60);
                Movie_Reset(&gPassInput->movie[2]);
                gPassInput->answer = 1;
            } else {
                PASS_CHARA(gPassInput->cursor) = gPassInput->chara;
                PassInput_ClearTeams();
                gPassInput->wait = SAVE_WAIT;
                gPassInput->answer = 0;
                gPassInput->state = SAVE_ASK;
                YesNo_Move(0);
                YesNo_SetChoice(1);
                YesNo_SetSmall(1);
                YesNo_SetTitle(0);
                ScreenVoice_Stop();
                PLAY_SE(SE_OK);
            }
        }
    }
}

#define SET_STATE_WAIT(next, time) \
    gPassInput->state = (next);    \
    gPassInput->wait = (time)

/* Waits for the answer; after "no" the player is asked whether to leave without saving. */
#define ASK_REST()                             \
    if (gPassInput->answer < 0) {              \
        YesNo_SetChoice(1);                    \
        gPassInput->state = SAVE_ASK_LEAVE;    \
        gPassInput->answer = 0;                \
    } else {                                   \
        gPassInput->answer = YesNo_Control(0); \
        gPassInput->wait = SAVE_WAIT_ANSWER;   \
    }

#define WAIT_BUTTON()                                \
    if (gPad[0].pressed & (PAD_CROSS | PAD_START)) { \
        PLAY_SE(SE_OK);                              \
        YesNo_SetChoice(1);                          \
        gPassInput->state = SAVE_ASK_LEAVE;          \
    }

/* The window that saves the game, one step for each picture. The same steps as SaveScreen_Step. */
void PassInput_Save(void) {
    if (gPassInput->state == SAVE_OVER) {
        return;
    }
    switch (gPassInput->state) {
    case SAVE_ASK:
#ifdef BT2_PC
        if (Mc_AutoSave()) {
            gPassInput->state = SAVE_OVER;
            gPassInput->flags |= INPUT_SAVED;
            gPassInput->flags |= INPUT_LEAVE;
            gPassInput->time = MENU_LEAVE_TIME;
            return;
        }
#endif
        YesNo_SetQuestion(1);
        gPassInput->message = 0x1C;
        if (gPassInput->answer > 0) {
            if (--gPassInput->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK, SAVE_WAIT);
                gPassInput->answer = 0;
                Mc_ResetStep();
            }
        } else ASK_REST();
        break;
    case SAVE_CHECK:
        YesNo_SetQuestion(0);
        if (--gPassInput->wait >= 0) {
            gPassInput->message = 0x22;
            if (Mc_GetInfo(0) && gPassInput->wait <= 0) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (gMcPort[0].result != 0) {
                    if (gGameWork->flags & 4) {
                        gGameWork->flags ^= 4;
                    } else {
                        Mc_CheckWait(0);
                        if (Mc_IsError(gMcPort[0].result)) {
                            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                        } else {
                            gPassInput->state = SAVE_CHANGED;
                            YesNo_SetChoice(1);
                        }
                    }
                } else if (gMcPort[0].format == 0) {
                    gPassInput->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                }
            }
        } else {
            gPassInput->message = 0x22;
            if (!Mc_CheckFiles(0, &gPassInput->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (gMcPort[0].format == 0) {
                    gPassInput->state = SAVE_ASK_FORMAT;
                    YesNo_SetChoice(1);
                } else if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
                } else if (gMcPort[0].result < 0) {
                    if (gMcPort[0].free < SAVE_CLUSTERS) {
                        SET_STATE_WAIT(SAVE_NO_SPACE, SAVE_WAIT_ERROR);
                    } else {
                        gPassInput->state = SAVE_FIND;
                    }
                }
            } else {
                Mc_ResetStep();
                gPassInput->state = SAVE_NEEDED;
            }
        }
        break;
    case SAVE_CHANGED:
        YesNo_SetQuestion(1);
        gPassInput->message = 0x18;
        if (gPassInput->answer > 0) {
            if (--gPassInput->wait < 0) {
                SET_STATE_WAIT(SAVE_CHECK, SAVE_WAIT);
                gPassInput->answer = 0;
                Mc_CheckWait(0);
            }
        } else if (gPassInput->answer < -1) {
            YesNo_SetChoice(1);
            gPassInput->state = SAVE_ASK_LEAVE;
            gPassInput->answer = 0;
        } else {
            gPassInput->answer = YesNo_Control(0);
            gPassInput->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_ASK_FORMAT:
        YesNo_SetQuestion(1);
        gPassInput->message = 0xD;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            YesNo_SetQuestion(0);
            gPassInput->message = 5;
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassInput->answer = 0;
        } else if (gPassInput->answer > 0) {
            if (--gPassInput->wait < 0) {
                SET_STATE_WAIT(SAVE_FORMAT, SAVE_WAIT);
                gPassInput->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_FORMAT:
        YesNo_SetQuestion(0);
        if (--gPassInput->wait >= 0) {
            gPassInput->message = 0xC;
            if (Mc_GetInfo(0) && gPassInput->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_NOT_FORMATTED, SAVE_WAIT_ERROR);
                }
            }
        } else {
            gPassInput->message = 0xC;
            if (!Mc_Format(0)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_NOT_FORMATTED, SAVE_WAIT_ERROR);
                }
            } else {
                SET_STATE_WAIT(SAVE_FORMATTED, SAVE_WAIT_ERROR);
            }
        }
        break;
    case SAVE_ASK_OVERWRITE:
        YesNo_SetQuestion(1);
        gPassInput->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassInput->answer = 0;
        } else if (gPassInput->answer > 0) {
            if (--gPassInput->wait < 0) {
                SET_STATE_WAIT(SAVE_WRITE, SAVE_WAIT);
                gPassInput->answer = 0;
            }
        } else ASK_REST();
        break;
    case SAVE_CREATE:
        YesNo_SetQuestion(0);
        if (--gPassInput->wait >= 0) {
            gPassInput->message = 0x1D;
            if (Mc_GetInfo(0) && gPassInput->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            }
        } else {
            gPassInput->message = 0x1D;
            if (!Mc_CreateSave(0, &gPassInput->save)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            } else {
                gPassInput->state = SAVE_WRITE;
            }
        }
        break;
    case SAVE_WRITE:
        YesNo_SetQuestion(0);
        if (--gPassInput->wait >= 0) {
            gPassInput->message = 0x1D;
            if (Mc_GetInfo(0) && gPassInput->wait <= 0) {
                if (Mc_IsError(gMcPort[0].result)) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            }
        } else {
            gPassInput->message = 0x1D;
            Mc_Checksum((u32 *)gSaveData, SAVE_SIZE, 1);
            if (!Mc_Write(0, gSaveData, SAVE_SIZE, &gPassInput->save)) {
                if (gMcPort[0].result < 0) {
                    SET_STATE_WAIT(SAVE_FAILED, SAVE_WAIT_ERROR);
                }
            } else {
                PLAY_SE(SE_SAVED);
                SET_STATE_WAIT(SAVE_WRITTEN, SAVE_WAIT_ERROR);
            }
        }
        break;
    case SAVE_FIND:
        YesNo_SetQuestion(0);
        gPassInput->message = 0x22;
        if (!Mc_FindSave(0, 1)) {
            if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            }
        } else if (gMcPort[0].result == 1) {
            SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
        } else {
            SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
        }
        break;
    case SAVE_NO_SPACE:
        YesNo_SetQuestion(0);
        gPassInput->message = 0x10;
        WAIT_BUTTON();
        break;
    case SAVE_WRITTEN:
        YesNo_SetQuestion(0);
        gGameWork->flags &= ~1;
        gPassInput->message = 0x1E;
#ifdef BT2_PC
        gGameWork->flags |= GAME_FLAG_ON_CARD;
#endif
        if (gPad[0].pressed & (PAD_CROSS | PAD_START)) {
            PLAY_SE(SE_OK);
            gPassInput->state = SAVE_CLOSE;
        }
        break;
    case SAVE_FAILED:
        YesNo_SetQuestion(0);
        gPassInput->message = 0x1F;
        WAIT_BUTTON();
        break;
    case SAVE_FORMATTED:
        YesNo_SetQuestion(0);
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassInput->answer = 0;
        } else if (--gPassInput->wait >= 0) {
            gPassInput->message = 0xE;
        } else {
            SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
        }
        break;
    case SAVE_NOT_FORMATTED:
        YesNo_SetQuestion(0);
        gPassInput->message = 0xF;
        WAIT_BUTTON();
        break;
    case SAVE_NO_CARD:
        YesNo_SetQuestion(0);
        gPassInput->message = 5;
        WAIT_BUTTON();
        break;
    case SAVE_STATE_6:
        break;
    case SAVE_ASK_LEAVE:
        YesNo_SetQuestion(1);
        gPassInput->message = 0x2F;
        if (gPassInput->answer > 0) {
            if (--gPassInput->wait < 0) {
                gPassInput->state = SAVE_CLOSE;
                gPassInput->answer = 0;
            }
        } else if (gPassInput->answer < -1) {
            SET_STATE_WAIT(SAVE_ASK, SAVE_WAIT);
            gPassInput->answer = 0;
            Mc_ResetStep();
        } else {
            gPassInput->answer = YesNo_Control(0);
            gPassInput->wait = SAVE_WAIT_ANSWER;
        }
        break;
    case SAVE_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        gPassInput->state = SAVE_CLOSING;
        break;
    case SAVE_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gPassInput->state = SAVE_OVER;
            gPassInput->flags |= INPUT_SAVED;
            gPassInput->flags |= INPUT_LEAVE;
            gPassInput->time = MENU_LEAVE_TIME;
        }
        break;
    case SAVE_NEEDED:
        YesNo_SetQuestion(0);
        gPassInput->message = 0x22;
        if (!Mc_GetNeeded(0, &gPassInput->save)) {
            if (gMcPort[0].type != CARD_PS2) {
                SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            } else if (gMcPort[0].format == 0) {
                gPassInput->state = SAVE_ASK_FORMAT;
                YesNo_SetChoice(1);
            } else if (Mc_IsError(gMcPort[0].result)) {
                SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            }
        } else if (gMcPort[0].size > 0) {
            if (gMcPort[0].free < gMcPort[0].size) {
                SET_STATE_WAIT(SAVE_NO_SPACE, SAVE_WAIT_ERROR);
            } else {
                SET_STATE_WAIT(SAVE_ASK_REPAIR, SAVE_WAIT);
                YesNo_SetChoice(1);
            }
        } else {
            SET_STATE_WAIT(SAVE_ASK_OVERWRITE, SAVE_WAIT);
            YesNo_SetChoice(1);
        }
        break;
    case SAVE_ASK_REPAIR:
        YesNo_SetQuestion(1);
        gPassInput->message = 0x15;
        Mc_CheckWait(0);
        if (Mc_IsError(gMcPort[0].result)) {
            SET_STATE_WAIT(SAVE_NO_CARD, SAVE_WAIT_ERROR);
            gPassInput->answer = 0;
        } else if (gPassInput->answer > 0) {
            if (--gPassInput->wait < 0) {
                SET_STATE_WAIT(SAVE_CREATE, SAVE_WAIT);
                gPassInput->answer = 0;
            }
        } else ASK_REST();
        break;
    }
    YesNo_SetMessage(gPassInput->message);
    YesNo_Draw(1);
}

s32 PassInput_Run(s32 part) {
    s32 isOn = 1;

    PassInput_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        PassInput_StepFace();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        PassInput_StepMovies();
        PassInput_Draw();
        PassInput_PlaySounds();
        PassInput_Save();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut() && (gPassInput->flags & INPUT_LEAVE)) {
            Voice_FadeOut();
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            if (gPassInput->flags & INPUT_LEAVE) {
                if (gPassInput->faceState == FACE_WAIT) {
                    break;
                }
                continue;
            }
            gPassInput->mode = gPassInput->nextMode;
            if (gPassInput->mode == INPUT_MODE_KEYS) {
                Movie_SetRate(&gPassInput->movie[1], 60);
                Movie_Reset(&gPassInput->movie[1]);
            }
            ScreenFade_In(0, 0, 0);
        }
        if (gPassInput->flags & INPUT_LEAVE) {
            if (gPassInput->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            PassInput_Control(&isOn);
        }
    }
    isOn = 0;
    PassInput_Term();
    VifList_Reset();
    return isOn;
}
