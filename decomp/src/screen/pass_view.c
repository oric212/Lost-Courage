#include "common.h"
#include "game/save_data.h"
#include "screen/screen_list.h"
#include "sys/file.h"

/* A window that shows a password of 32 characters, for a character or an item that the player gives away (guess). */

#define PASS_LENGTH 32
#define PASS_CODES 64
#define PASS_CHARAS 85
#define PASS_ANIMS 1

typedef struct {
    u32 *archive;
    Movie anim[PASS_ANIMS];
    ScreenTex *tex[1]; /* 0x2C */
    MoviePic *picture[2];
    s32 flags; /* 0x38 */
    MovieRect *font;
    s8 *text;
} PassView; /* 0x44 */

#define PASS_OPEN 4
#define PASS_CLOSED 8

/* What a password is made from. */
typedef struct {
    s32 chara;
    s32 item[7];
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
} PassChara; /* 0x30 */

typedef struct {
    s32 unk0[4];
    s32 unk10;
    s32 unk14;
    s32 unk18;
} PassItem; /* 0x1C */

PassView *gPassView = NULL;

s32 Password_MakeChara(PassChara *param);
s32 Password_MakeItem(PassItem *param);
s8 *Password_GetText(void);
void Text_Draw(void);
s32 sprintf(char *dst, const char *format, ...);

void PassView_Init(void *file) {
    s32 i;

    gPassView = Mem_Alloc(sizeof(PassView));
    memset(gPassView, 0, sizeof(PassView));
    gPassView->archive = func_002B24C8(file, 0, 0);
    for (i = 0; i < 1; i++) {
        s32 parts[1] = { 1 };

        TexFile_Fix(&gPassView->tex[i], ARCHIVE_PART(gPassView->archive, parts[i]),
                      ARCHIVE_PART(gPassView->archive, parts[i]));
    }
    gPassView->picture[0] = TEX_PICTURE(gPassView->tex[0], 1);
    gPassView->picture[1] = TEX_PICTURE(gPassView->tex[0], 0);
    Movie_Open(&gPassView->anim[0], (u8 *)ARCHIVE_PART(gPassView->archive, 2), gPassView->picture);
    gPassView->font = (MovieRect *)ARCHIVE_PART(gPassView->archive, 3);
}

void PassView_Term(void) {
    Movie_Close(&gPassView->anim[0]);
    Mem_Free(gPassView->archive);
    Mem_Free(gPassView);
}

/* The number of a character's picture in the font. */
static inline s32 PassView_GetCode(s8 c) {
    switch (c) {
        case 'A':
            return 0;
        case 'B':
            return 1;
        case 'C':
            return 2;
        case 'D':
            return 3;
        case 'E':
            return 4;
        case 'F':
            return 5;
        case 'G':
            return 6;
        case 'H':
            return 7;
        case 'I':
            return 8;
        case 'J':
            return 9;
        case 'K':
            return 10;
        case 'L':
            return 11;
        case 'M':
            return 12;
        case 'N':
            return 13;
        case 'O':
            return 14;
        case 'P':
            return 15;
        case 'Q':
            return 16;
        case 'R':
            return 17;
        case 'S':
            return 18;
        case 'T':
            return 19;
        case 'U':
            return 20;
        case 'V':
            return 21;
        case 'W':
            return 22;
        case 'X':
            return 23;
        case 'Y':
            return 24;
        case 'Z':
            return 25;
        case 'a':
            return 26;
        case 'b':
            return 27;
        case 'c':
            return 28;
        case 'd':
            return 29;
        case 'e':
            return 30;
        case 'f':
            return 31;
        case 'g':
            return 32;
        case 'h':
            return 33;
        case 'i':
            return 34;
        case 'j':
            return 35;
        case 'k':
            return 36;
        case 'l':
            return 37;
        case 'm':
            return 38;
        case 'n':
            return 39;
        case 'o':
            return 40;
        case 'p':
            return 41;
        case 'q':
            return 42;
        case 'r':
            return 43;
        case 's':
            return 44;
        case 't':
            return 45;
        case 'u':
            return 46;
        case 'v':
            return 47;
        case 'w':
            return 48;
        case 'x':
            return 49;
        case 'y':
            return 50;
        case 'z':
            return 51;
        case '!':
            return 52;
        case '#':
            return 53;
        case '$':
            return 54;
        case '%':
            return 55;
        case '&':
            return 56;
        case '@':
            return 57;
        case '-':
            return 58;
        case '+':
            return 59;
        case '*':
            return 60;
        case '(':
            return 61;
        case ')':
            return 62;
        case '?':
            return 63;
    }
    return PASS_CODES;
}

void PassView_Draw(void) {
    s32 i;
    s32 isEnd;

    if (gPassView->text == NULL) {
        return;
    }
    isEnd = 0;
    for (i = 0; i < PASS_LENGTH; i++) {
        MovieRef part;
        char name[0x100];

        sprintf(name, "mc_password_font_%02d", i);
        Movie_FindClip(&gPassView->anim[0], name, &part);
        if (gPassView->text[i] == 0) {
            isEnd = 1;
        }
        if (isEnd) {
            Movie_ChangeClip(&gPassView->anim[0], &part, MOVIE_CLIP_HIDE);
        } else {
            s32 code = PassView_GetCode(gPassView->text[i]);

            if (code < PASS_CODES) {
                Movie_SetClipRect(&gPassView->anim[0], &part, &gPassView->font[code]);
                Movie_ChangeClip(&gPassView->anim[0], &part, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(&gPassView->anim[0], &part, MOVIE_CLIP_HIDE);
            }
        }
    }
    Movie_Draw(&gPassView->anim[0]);
    Text_Draw();
}

/* The save data has room for 84 characters, so the last number reads what follows them. */
void PassView_SetChara(u32 idx, s32 chara) {
    if (idx < PASS_CHARAS) {
        PassChara param;
        s32 i;

        memset(&param, 0, sizeof(PassChara));
        param.chara = chara;
        for (i = 0; i < 7; i++) {
            param.item[i] = gSaveData->chara[idx].item[i].id;
        }
        param.unk20 = gSaveData->chara[idx].unk1E;
        param.unk24 = 1;
        param.unk28 = 1;
        param.unk2C = 0;
        if (Password_MakeChara(&param)) {
            gPassView->text = Password_GetText();
        }
    }
}

void PassView_SetItem(s32 a, s32 b, s32 c, s32 d) {
    PassItem param;

    memset(&param, 0, sizeof(PassItem));
    param.unk0[0] = a;
    param.unk0[1] = b;
    param.unk0[2] = c;
    param.unk0[3] = d;
    param.unk10 = 1;
    param.unk18 = 1;
    param.unk14 = 1;
    if (Password_MakeItem(&param)) {
        gPassView->text = Password_GetText();
    }
}

void PassView_Open(void) {
    if (!(gPassView->flags & PASS_OPEN)) {
        gPassView->flags = PASS_OPEN;
        Movie_SetRate(&gPassView->anim[0], 60);
        Movie_Reset(&gPassView->anim[0]);
    }
}

void PassView_Close(void) {
    if (!(gPassView->flags & PASS_CLOSED)) {
        gPassView->flags |= PASS_CLOSED;
        gPassView->flags &= ~PASS_OPEN;
        Movie_GotoLabel(&gPassView->anim[0], "fr_out");
    }
}

void PassView_Step(void) {
    s32 i;

    for (i = 0; i < PASS_ANIMS; i++) {
        Movie_Step(&gPassView->anim[i]);
    }
}
