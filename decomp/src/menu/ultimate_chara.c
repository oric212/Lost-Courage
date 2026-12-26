#include "common.h"
#include "menu/ultimate.h"
#include "screen/chara_edit.h"
#include "screen/item_list.h"

/* Ultimate Battle: the choice of the character, of a partner if the course asks for one, their colours and items. */

#define SIDES 2 /* the player's character and the partner */
#define CHARA_MOVIES 6
#define LIST_OWN 74 /* the first of the player's own characters */
#define COLORS 6
#define COLOR_COLUMNS 3
#define TYPES 3
#define FILE_CHARA 0x56B
#define TALK_WAIT 15

typedef struct {
    void *file;
    u32 *archive;
    void *packed[SIDES]; /* 8 */
    u32 *portrait[SIDES]; /* 0x10 */
    u32 *faces;
    u32 *names;
    u32 *forms; /* 0x20 */
    Movie movie[CHARA_MOVIES]; /* 0x24: behind, in front, the lists of both sides, their menus */
    PictureTex *back; /* 0x114 */
    MoviePic *picture[12]; /* 0x118 */
    MoviePic *typePicture[6]; /* 0x148 */
    MoviePic *backPicture[4]; /* 0x160 */
    MoviePic *linePicture[SIDES][20]; /* 0x170: from [3] on this line's faces, from [13] on the last one's */
    s32 loadSide; /* 0x210 */
    s32 side; /* whose turn it is */
    s32 flags;
    s32 column[SIDES]; /* 0x21C */
    s32 row[SIDES]; /* 0x224 */
    s32 form[SIDES]; /* 0x22C */
    s32 type[SIDES]; /* 0x234 */
    s32 color[SIDES]; /* 0x23C */
    s32 colorSet[SIDES]; /* 0x244 */
    s32 loaded[SIDES]; /* 0x24C: the character whose picture is loaded */
    s32 num; /* 0x254 */
    CharaEntry *list[SIDES]; /* 0x258 */
    s32 entryNum;
    CharaEntry entry[SIDES][LIST_MAX]; /* 0x264 */
    s32 lastForm[SIDES][ULTIMATE_FACES]; /* 0x3284 */
    s32 rows; /* 0x36B4 */
    s32 loadState;
    f32 alpha[SIDES]; /* 0x36BC */
    s32 time;
    s32 isBegun; /* 0x36C8 */
    s32 talk; /* 0x36CC: the way back */
    UltimateCourse *course;
} UltimateChara; /* 0x36D4 */

/* UltimateChara.flags; those with a side stand once for each side. */
#define CHARA_CHANGED(side) (1 << (side))
#define CHARA_PICTURE(side) (0x40 << (side))
#define CHARA_READY(side) (0x100 << (side))
#define CHARA_DONE(side) (0x400 << (side))
#define CHARA_BOTH_DONE 0xC00
#define CHARA_TYPE(side) (0x1000 << (side)) /* chooses a line of the menu */
#define CHARA_EDIT(side) (0x4000 << (side)) /* goes to the items */
#define CHARA_ANY_EDIT 0xC000
#define CHARA_EDIT_LOAD 0x10000
#define CHARA_EDIT_OPEN 0x20000
#define CHARA_ITEMS(side) (0x40000 << (side))
#define CHARA_COLOR(side) (0x800000 << (side))

/* UltimateChara.type */
enum { TYPE_NORMAL, TYPE_CUSTOM, TYPE_EVOLUTION };

enum { LOAD_START = 1, LOAD_WAIT, LOAD_UNPACK, LOAD_DONE, LOAD_AGAIN, LOAD_NEXT };

UltimateChara *gUltimateChara = NULL;

extern s32 gFileLoadStep;

s32 CharaList_GetColorNum(s32 chara); /* how many colours the player has for a character */

#define SIDE gUltimateChara->side
#define LIST_IDX(n) (gUltimateChara->row[n] * LIST_COLUMNS + gUltimateChara->column[n])
#define ENTRY(n) gUltimateChara->list[n][LIST_IDX(n)]
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gUltimateChara->faces, (id) + 1))
#define COURSE gUltimateChara->course[ULTIMATE.course]

void UltimateChara_SetFaces(s32 side) {
    s32 i;

    for (i = 0; i < LIST_COLUMNS; i++) {
        ScreenTex *tex = FACE_TEX(gUltimateChara->list[side][gUltimateChara->row[side] * LIST_COLUMNS + i].id);

        gUltimateChara->linePicture[side][13 + i] = gUltimateChara->linePicture[side][3 + i];
        gUltimateChara->linePicture[side][3 + i] = TEX_PICTURE(tex, 0);
    }
}

void UltimateChara_Load(void) {
    ScreenTex *tex;
    s32 id;

    switch (gUltimateChara->loadState) {
        case LOAD_AGAIN:
            if (gUltimateChara->flags & CHARA_CHANGED(gUltimateChara->loadSide ^ 1)) {
                gUltimateChara->loadSide ^= 1;
            }
            gUltimateChara->loadState = LOAD_NEXT;
            break;
        case LOAD_NEXT:
            if (gUltimateChara->flags & CHARA_CHANGED(gUltimateChara->loadSide)) {
                gUltimateChara->flags ^= CHARA_CHANGED(gUltimateChara->loadSide);
            }
            gUltimateChara->loadState = LOAD_START;
            break;
        case LOAD_START:
            id = ENTRY(gUltimateChara->loadSide).id;
            gUltimateChara->loaded[gUltimateChara->loadSide] = id;
            File_QueueAdd(id + FILE_CHARA, gUltimateChara->packed[gUltimateChara->loadSide], 1);
            File_QueueStep(1);
            gUltimateChara->loadState = LOAD_WAIT;
            break;
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                gUltimateChara->loadState = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK:
            func_002B24C8(gUltimateChara->packed[gUltimateChara->loadSide],
                          gUltimateChara->portrait[gUltimateChara->loadSide], 0);
            tex = (ScreenTex *)gUltimateChara->portrait[gUltimateChara->loadSide];
            TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
            if (gUltimateChara->loadSide == 0) {
                gUltimateChara->picture[3] = TEX_PICTURE(tex, 0);
            } else {
                gUltimateChara->picture[9] = TEX_PICTURE(tex, 0);
            }
            gUltimateChara->flags |= CHARA_PICTURE(gUltimateChara->loadSide);
            if (gUltimateChara->flags & CHARA_CHANGED(gUltimateChara->loadSide ^ 1)) {
                gUltimateChara->loadSide ^= 1;
                gUltimateChara->loadState = LOAD_NEXT;
            } else {
                gUltimateChara->loadState = LOAD_DONE;
            }
            break;
        case LOAD_DONE:
            if (gUltimateChara->flags & CHARA_CHANGED(0)) {
                gUltimateChara->loadSide = 0;
                gUltimateChara->loadState = LOAD_NEXT;
            } else if (gUltimateChara->flags & CHARA_CHANGED(1)) {
                gUltimateChara->loadSide = 1;
                gUltimateChara->loadState = LOAD_NEXT;
            }
            break;
    }
}

void UltimateChara_Change(s32 side) {
    if (gUltimateChara->flags & CHARA_PICTURE(side)) {
        gUltimateChara->flags ^= CHARA_PICTURE(side);
    } else if (gUltimateChara->loadSide == side) {
        gUltimateChara->loadState = LOAD_AGAIN;
    }
    gUltimateChara->flags |= CHARA_CHANGED(side);
}

void UltimateChara_SetForm(s32 side) {
    ScreenTex *tex;

    ENTRY(side).id = ENTRY(side).list[gUltimateChara->form[side]];
    tex = FACE_TEX(ENTRY(side).id);
    gUltimateChara->linePicture[side][3 + gUltimateChara->column[side]] = TEX_PICTURE(tex, 0);
}

#define LOAD_TEX(part)                                              \
    tex = (ScreenTex *)ARCHIVE_PART(gUltimateChara->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void UltimateChara_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    gUltimateChara = Mem_Alloc(sizeof(UltimateChara));
    memset(gUltimateChara, 0, sizeof(UltimateChara));
    gUltimateChara->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateChara->archive = func_002B24C8(gUltimateChara->file, NULL, 0);
    LOAD_TEX(4);
    gUltimateChara->back = (PictureTex *)tex;
    LOAD_TEX(2);
    gUltimateChara->picture[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(24);
    gUltimateChara->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(22);
    gUltimateChara->picture[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(23);
    gUltimateChara->picture[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(5);
    gUltimateChara->picture[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gUltimateChara->picture[4] = TEX_PICTURE(tex, 0);
    movie = &gUltimateChara->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateChara->archive, 1), gUltimateChara->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(13);
    gUltimateChara->backPicture[0] = TEX_PICTURE(tex, 0);
    gUltimateChara->backPicture[2] = TEX_PICTURE(tex, 1);
    gUltimateChara->backPicture[1] = TEX_PICTURE(tex, 2);
    gUltimateChara->backPicture[3] = TEX_PICTURE(tex, 3);
    movie = &gUltimateChara->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateChara->archive, 14), gUltimateChara->backPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(6);
    gUltimateChara->typePicture[0] = TEX_PICTURE(tex, 0);
    gUltimateChara->typePicture[1] = TEX_PICTURE(tex, 1);
    gUltimateChara->typePicture[2] = TEX_PICTURE(tex, 2);
    LOAD_TEX(26);
    gUltimateChara->typePicture[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(25);
    gUltimateChara->typePicture[4] = TEX_PICTURE(tex, 0);
    gUltimateChara->typePicture[5] = TEX_PICTURE(tex, 1);
    movie = &gUltimateChara->movie[4];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateChara->archive, 8), gUltimateChara->typePicture);
    Movie_SetRate(movie, 60);
    movie = &gUltimateChara->movie[5];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateChara->archive, 9), gUltimateChara->typePicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(18);
    gUltimateChara->linePicture[0][2] = TEX_PICTURE(tex, 0);
    gUltimateChara->linePicture[0][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(20);
    gUltimateChara->linePicture[1][2] = TEX_PICTURE(tex, 0);
    gUltimateChara->linePicture[1][0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(16);
    gUltimateChara->linePicture[0][1] = TEX_PICTURE(tex, 0);
    gUltimateChara->linePicture[1][1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gUltimateChara->linePicture[0][11] = TEX_PICTURE(tex, 0);
    gUltimateChara->linePicture[0][12] = TEX_PICTURE(tex, 1);
    gUltimateChara->linePicture[0][10] = TEX_PICTURE(tex, 2);
    gUltimateChara->linePicture[1][11] = TEX_PICTURE(tex, 0);
    gUltimateChara->linePicture[1][12] = TEX_PICTURE(tex, 1);
    gUltimateChara->linePicture[1][10] = TEX_PICTURE(tex, 2);
    movie = &gUltimateChara->movie[2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateChara->archive, 17), gUltimateChara->linePicture[0]);
    Movie_SetRate(movie, 60);
    Movie_Open(&gUltimateChara->movie[3], (u8 *)ARCHIVE_PART(gUltimateChara->archive, 19),
               gUltimateChara->linePicture[1]);
    gUltimateChara->faces = func_002B24C8(ARCHIVE_PART(gUltimateChara->archive, 3), NULL, 0);
    for (i = 0; i < ULTIMATE_FACES; i++) {
        tex = FACE_TEX(i);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gUltimateChara->list[0] = (CharaEntry *)(ARCHIVE_PART(gUltimateChara->archive, 10) + 1);
    gUltimateChara->num = *ARCHIVE_PART(gUltimateChara->archive, 10);
    CharaList_Build(&gUltimateChara->entryNum, gUltimateChara->entry[0], &gUltimateChara->num,
                    &gUltimateChara->list[0]);
    gUltimateChara->num = gUltimateChara->entryNum;
    gUltimateChara->list[0] = gUltimateChara->entry[0];
    gUltimateChara->list[1] = gUltimateChara->entry[1];
    gUltimateChara->rows = gUltimateChara->num / LIST_COLUMNS;
    gUltimateChara->names = ARCHIVE_PART(gUltimateChara->archive, 11);
    gUltimateChara->forms = ARCHIVE_PART(gUltimateChara->archive, 12);
    gUltimateChara->course = (UltimateCourse *)(ARCHIVE_PART(gUltimateChara->archive, 21) + 1);
    gUltimateChara->packed[0] = Mem_Alloc(0x17800);
    gUltimateChara->packed[1] = Mem_Alloc(0x17800);
    gUltimateChara->portrait[0] = Mem_Alloc(0x20560);
    gUltimateChara->portrait[1] = Mem_Alloc(0x20560);
    gUltimateChara->loadState = LOAD_START;
    gUltimateChara->flags |= CHARA_CHANGED(1);
    for (i = 0; i < SIDES; i++) {
        if (!CharaList_IsChara(gUltimateChara->list[0], ULTIMATE_GAME->idx[i][0])) {
            ULTIMATE_GAME->idx[i][0] = 0;
            ULTIMATE_GAME->unk3B8[i][0] = 0;
            ULTIMATE_GAME->form[i][0] = 0;
            ULTIMATE_GAME->color[i][0] = 0;
        }
    }
    gUltimateChara->column[0] = ULTIMATE_GAME->idx[0][0] % LIST_COLUMNS;
    gUltimateChara->column[1] = ULTIMATE_GAME->idx[1][0] % LIST_COLUMNS;
    gUltimateChara->row[0] = ULTIMATE_GAME->idx[0][0] / LIST_COLUMNS;
    gUltimateChara->row[1] = ULTIMATE_GAME->idx[1][0] / LIST_COLUMNS;
    gUltimateChara->form[0] = ULTIMATE_GAME->form[0][0];
    gUltimateChara->form[1] = ULTIMATE_GAME->form[1][0];
    gUltimateChara->color[0] = ULTIMATE_GAME->color[0][0];
    gUltimateChara->color[1] = ULTIMATE_GAME->color[1][0];
    gUltimateChara->colorSet[0] = ULTIMATE_GAME->color[0][0];
    gUltimateChara->colorSet[1] = ULTIMATE_GAME->color[1][0];
    UltimateChara_SetFaces(0);
    UltimateChara_SetFaces(1);
    for (i = 0; i < SIDES; i++) {
        ENTRY(i).id = ENTRY(i).list[gUltimateChara->form[i]];
        UltimateChara_SetFaces(i);
    }
    if (COURSE.kind != COURSE_PAIR) {
        gUltimateChara->flags |= CHARA_DONE(1);
    }
}

void UltimateChara_Term(void) {
    s32 i;

    for (i = 0; i < CHARA_MOVIES; i++) {
        Movie_Close(&gUltimateChara->movie[i]);
    }
    Mem_Free(gUltimateChara->faces);
    Mem_Free(gUltimateChara->packed[0]);
    Mem_Free(gUltimateChara->packed[1]);
    Mem_Free(gUltimateChara->portrait[0]);
    Mem_Free(gUltimateChara->portrait[1]);
    Mem_Free(gUltimateChara->archive);
    Mem_Free(gUltimateChara);
}

typedef struct {
    s32 x;
    s32 y;
} UltimatePos;

enum { CURSOR_ON, CURSOR_STOPPED, CURSOR_HIDDEN };

void UltimateChara_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;
    s32 j;

    Picture_Draw(gUltimateChara->back, 0, 0x80);
    movie = &gUltimateChara->movie[1];
    for (i = 0; i < SIDES; i++) {
        if (gUltimateChara->flags & CHARA_PICTURE(i)) {
            gUltimateChara->alpha[i] += 0.075f;
            if (gUltimateChara->alpha[i] >= 1.0f) {
                gUltimateChara->alpha[i] = 1.0f;
            }
        } else {
            gUltimateChara->alpha[i] = 0.0f;
        }
        Movie_FindClip(movie, i == 0 ? "mc_single_chara_l" : "mc_single_chara_r", &ref);
        Movie_SetClipAlpha(movie, &ref, gUltimateChara->alpha[i]);
    }
    for (i = 0; i < SIDES; i++) {
        s32 id = ENTRY(i).id;

        if (LIST_IDX(i) >= LIST_OWN) {
            id = CHARA_84;
        }
        Movie_FindClip(movie, i ? "mc_name_text_l" : "mc_name_text_r", &ref);
        ScreenText_DrawFit225(movie, &ref, 0, 0, gUltimateChara->names, id, i ? 0 : 2);
        Movie_FindClip(movie, i ? "mc_form_text_l" : "mc_form_text_r", &ref);
        ScreenText_DrawFit212(movie, &ref, 0, 0, gUltimateChara->forms, id, i ? 0 : 2);
    }
    Movie_FindClip(movie, "mc_name_plate_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
    rect.top = ULTIMATE.course % 8 % 4 * 64;
    rect.bottom = rect.top + 64;
    rect.left = ULTIMATE.course % 8 / 4 * 256;
    rect.right = rect.left + 256;
    Movie_FindClip(movie, "mc_couse_name", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipClut(movie, &ref, ULTIMATE.course / 8);
    rect.top = 0;
    rect.bottom = 64;
    rect.left = ULTIMATE.level * 64;
    rect.right = rect.left + 64;
    Movie_FindClip(movie, "mc_level_box_1", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipClut(movie, &ref, 1);
    {
        char name[TYPES][255] = { "mc_type_text_normal", "mc_type_text_custom", "mc_type_text_evoz" };
        MovieRef anim;

        for (i = 0; i < SIDES; i++) {
            movie = &gUltimateChara->movie[4 + i];
            Movie_SetPos(movie, 0, 0xA6);
            Movie_FindClip(movie, "mc_type_text_onanime", &anim);
            Movie_SetClipPos(movie, &anim, 0, gUltimateChara->type[i] * 22);
            Movie_FindClip(movie, name[gUltimateChara->type[i]], &ref);
            Movie_SetClipAlpha(movie, &anim, Movie_GetClipAlpha(movie, &ref));
            rect.top = gUltimateChara->type[i] * 32;
            rect.left = 0;
            rect.right = 0x100;
            rect.bottom = rect.top + 32;
            Movie_FindClip(movie, "type_text_on", &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (i == 0) {
                Movie_FindClip(movie, "mc_type_plate_turn", &ref);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
            }
            for (j = 0; j < TYPES; j++) {
                rect.top = j * 32;
                rect.bottom = j * 32 + 32;
                rect.left = 0;
                rect.right = 0x100;
                Movie_FindClip(movie, name[j], &ref);
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
    }
    {
        MovieRect color[COLORS] = { { 0, 0, 0x20, 0x20 },    { 0x20, 0, 0x40, 0x20 },    { 0x40, 0, 0x60, 0x20 },
                                    { 0, 0x20, 0x20, 0x40 }, { 0x20, 0x20, 0x40, 0x40 }, { 0x40, 0x20, 0x60, 0x40 } };
        UltimatePos pos;
        char name[128];
        MovieRef on;

        for (i = 0; i < SIDES; i++) {
            pos.x = CharaList_GetColorNum(gUltimateChara->loaded[i]) < 3 ? 25 : 0;
            pos.y = CharaList_GetColorNum(gUltimateChara->loaded[i]) < 4 ? 14 : 0;
            movie = &gUltimateChara->movie[4 + i];
            Movie_FindClip(movie, "mc_select_color_on", &on);
            Movie_SetClipPos(movie, &on, pos.x + gUltimateChara->color[i] % COLOR_COLUMNS * 50,
                             pos.y + gUltimateChara->color[i] / COLOR_COLUMNS * 28);
            Movie_SetClipRect(movie, &on, &color[gUltimateChara->color[i]]);
            for (j = 0; j < COLORS; j++) {
                sprintf(name, "mc_select_color_off_%d", j + 1);
                Movie_FindClip(movie, name, &on);
                Movie_SetClipRect(movie, &on, &color[j]);
                Movie_SetClipPos(movie, &on, pos.x, pos.y);
                if (j < CharaList_GetColorNum(gUltimateChara->loaded[i])) {
                    Movie_ChangeClip(movie, &on, MOVIE_CLIP_SHOW);
                } else {
                    Movie_ChangeClip(movie, &on, MOVIE_CLIP_HIDE);
                }
                if (j == gUltimateChara->color[i]) {
                    f32 alpha = Movie_GetClipAlpha(movie, &on);

                    Movie_FindClip(movie, "mc_select_color_on", &on);
                    Movie_SetClipAlpha(movie, &on, alpha);
                }
            }
        }
    }
    for (i = 0; i < SIDES; i++) {
        s32 state[SIDES] = { 0 };
        MovieRect button;

        if (Movie_GetFlags(&gUltimateChara->movie[2 + i]) & MOVIE_ON) {
            movie = &gUltimateChara->movie[2 + i];
            Movie_SetPos(movie, 0, i ? 0x168 : 0x18);
            if (gUltimateChara->flags & CHARA_TYPE(i)) {
                state[i] = CURSOR_STOPPED;
            }
            if (gUltimateChara->flags & CHARA_READY(i)) {
                state[i] = CURSOR_HIDDEN;
            }
            if (!(gUltimateChara->flags & CHARA_READY(0))) {
                state[1] = CURSOR_HIDDEN;
            }
            Movie_FindClip(movie, "mc_chara_cursor", &ref);
            Movie_SetClipPos(movie, &ref, gUltimateChara->column[i] * 60, 0);
            if (state[i] == CURSOR_STOPPED) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
            } else if (state[i] == CURSOR_HIDDEN) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY | MOVIE_CLIP_SHOW);
            }
            button.top = 0;
            button.bottom = 0x20;
            button.left = 0x20;
            button.right = 0x40;
            Movie_FindClip(movie, "mc_r_button", &ref);
            Movie_SetClipRect(movie, &ref, &button);
            Movie_FindClip(movie, "mc_lr_buttonanime", &ref);
            Movie_SetClipPos(movie, &ref, gUltimateChara->column[i] * 60, 0);
            if (state[i] == CURSOR_STOPPED) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
            } else if (state[i] == CURSOR_HIDDEN) {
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
            if (state[i] == CURSOR_STOPPED) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
            } else if (state[i] == CURSOR_HIDDEN) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY | MOVIE_CLIP_SHOW);
            }
            {
                MovieRect down = { 0, 0x20, 0x20, 0x40 };

                Movie_FindClip(movie, "mc_chara_select_yazurushi_down", &ref);
                Movie_SetClipRect(movie, &ref, &down);
            }
        }
    }
    for (i = 0; i < CHARA_MOVIES; i++) {
        Movie_Draw(&gUltimateChara->movie[i]);
    }
}

void UltimateChara_Step(void) {
    s32 i;

    for (i = 0; i < CHARA_MOVIES; i++) {
        Movie_Step(&gUltimateChara->movie[i]);
    }
}

/* The last words when the player goes back. */
void UltimateChara_Talk(void) {
    if (gUltimateChara->talk == 0) {
        return;
    }
    switch (gUltimateChara->talk) {
        case 1:
            gUltimateChara->talk = 2;
            PLAY_LINE(NULL, 0x10);
            break;
        case 2:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gUltimateChara->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gUltimateChara->talk = 3;
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gUltimateChara->talk = 3;
                PLAY_SE(SE_BACK);
            }
            break;
        case 3:
            ScreenFade_Out(0, 0, 0);
            gUltimateChara->talk = 0;
            break;
    }
}

#define COLOR gUltimateChara->color[SIDE]
#define COLOR_NUM CharaList_GetColorNum(gUltimateChara->loaded[SIDE])
#define TYPE gUltimateChara->type[SIDE]
#define FORM gUltimateChara->form[SIDE]
#define LAST_FORM gUltimateChara->lastForm[SIDE][LIST_IDX(SIDE)]
#define HAS_FLAG(FLAG) (gUltimateChara->flags & FLAG(SIDE))

void UltimateChara_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gUltimateChara->movie[1])) {
        return;
    }
    if ((gPad[0].repeat & PAD_LEFT) && !HAS_FLAG(CHARA_READY)) {
        if (HAS_FLAG(CHARA_TYPE)) {
            if (HAS_FLAG(CHARA_COLOR)) {
                s32 column = COLOR % COLOR_COLUMNS - 1;

                if (column < 0) {
                    column = COLOR_COLUMNS - 1;
                }
                COLOR = COLOR - COLOR % COLOR_COLUMNS + column;
                if (COLOR >= COLOR_NUM) {
                    COLOR = COLOR_NUM - 1;
                }
                PLAY_SE(SE_MOVE);
            }
        } else {
            UltimateChara_Change(SIDE);
            LAST_FORM = FORM;
            CharaList_MoveLeft(gUltimateChara->list[SIDE], &gUltimateChara->column[SIDE], gUltimateChara->row[SIDE]);
            FORM = LAST_FORM;
            PLAY_SE(SE_COLUMN);
        }
    } else if ((gPad[0].repeat & PAD_RIGHT) && !HAS_FLAG(CHARA_READY)) {
        if (HAS_FLAG(CHARA_TYPE)) {
            if (HAS_FLAG(CHARA_COLOR)) {
                COLOR = COLOR - COLOR % COLOR_COLUMNS + (COLOR % COLOR_COLUMNS + 1) % COLOR_COLUMNS;
                if (COLOR >= COLOR_NUM) {
                    COLOR = COLOR - COLOR % COLOR_COLUMNS;
                }
                PLAY_SE(SE_MOVE);
            }
        } else {
            UltimateChara_Change(SIDE);
            LAST_FORM = FORM;
            CharaList_MoveRight(gUltimateChara->list[SIDE], &gUltimateChara->column[SIDE], gUltimateChara->row[SIDE]);
            FORM = LAST_FORM;
            PLAY_SE(SE_COLUMN);
        }
    } else if ((gPad[0].repeat & PAD_UP) && !HAS_FLAG(CHARA_READY)) {
        if (HAS_FLAG(CHARA_TYPE)) {
            if (HAS_FLAG(CHARA_COLOR)) {
                COLOR -= COLOR_COLUMNS;
                if (COLOR < 0) {
                    COLOR += COLORS;
                    while (COLOR >= COLOR_NUM) {
                        COLOR -= COLOR_COLUMNS;
                    }
                }
                if (COLOR_NUM > COLOR_COLUMNS) {
                    PLAY_SE(SE_MOVE);
                }
            } else {
                TYPE--;
                if (TYPE < 0) {
                    TYPE = TYPES - 1;
                }
                PLAY_SE(SE_MOVE);
            }
        } else {
            UltimateChara_Change(SIDE);
            LAST_FORM = FORM;
            CharaList_MoveUp(gUltimateChara->list[SIDE], &gUltimateChara->column[SIDE], &gUltimateChara->row[SIDE],
                             gUltimateChara->rows);
            FORM = LAST_FORM;
            UltimateChara_SetFaces(SIDE);
            Movie_GotoLabel(&gUltimateChara->movie[2 + SIDE], "fr_reel_up");
            Sound_Play(1, SE_BACK, 0x40, 0x40, 1);
        }
    } else if ((gPad[0].repeat & PAD_DOWN) && !HAS_FLAG(CHARA_READY)) {
        if (HAS_FLAG(CHARA_TYPE)) {
            if (HAS_FLAG(CHARA_COLOR)) {
                COLOR += COLOR_COLUMNS;
                if (COLOR >= COLOR_NUM) {
                    COLOR %= COLOR_COLUMNS;
                }
                if (COLOR_NUM > COLOR_COLUMNS) {
                    PLAY_SE(SE_MOVE);
                }
            } else {
                TYPE++;
                if (TYPE >= TYPES) {
                    TYPE = 0;
                }
                PLAY_SE(SE_MOVE);
            }
        } else {
            UltimateChara_Change(SIDE);
            LAST_FORM = FORM;
            CharaList_MoveDown(gUltimateChara->list[SIDE], &gUltimateChara->column[SIDE], &gUltimateChara->row[SIDE],
                               gUltimateChara->rows);
            FORM = LAST_FORM;
            UltimateChara_SetFaces(SIDE);
            Movie_GotoLabel(&gUltimateChara->movie[2 + SIDE], "fr_reel_down");
            Sound_Play(1, SE_BACK, 0x40, 0x40, 1);
        }
    } else if ((gPad[0].repeat & PAD_L1) && !HAS_FLAG(CHARA_READY)) {
        if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
            UltimateChara_Change(SIDE);
            FORM--;
            if (FORM < 0) {
                FORM = ENTRY(SIDE).num - 1;
            }
            UltimateChara_SetForm(SIDE);
            PLAY_SE(SE_MOVE);
        }
    } else if ((gPad[0].repeat & PAD_R1) && !HAS_FLAG(CHARA_READY)) {
        if (!HAS_FLAG(CHARA_TYPE) && ENTRY(SIDE).num) {
            UltimateChara_Change(SIDE);
            FORM++;
            if (FORM > ENTRY(SIDE).num - 1) {
                FORM = 0;
            }
            UltimateChara_SetForm(SIDE);
            PLAY_SE(SE_MOVE);
        }
    } else if ((gPad[0].pressed & PAD_CROSS) && !HAS_FLAG(CHARA_READY)) {
        if (HAS_FLAG(CHARA_TYPE)) {
            if (HAS_FLAG(CHARA_COLOR)) {
                PLAY_SE(SE_OK);
                gUltimateChara->flags |= CHARA_READY(SIDE);
                gUltimateChara->flags |= CHARA_DONE(SIDE);
                gUltimateChara->flags |= CHARA_COLOR(SIDE);
                gUltimateChara->time = MENU_LEAVE_TIME;
                Movie_GotoLabel(&gUltimateChara->movie[4 + SIDE], "fr_color_select_out");
                gUltimateChara->flags &= ~0x1000 << SIDE;
                gUltimateChara->flags &= ~0x800000 << SIDE;
                gUltimateChara->colorSet[SIDE] = COLOR;
                if (SIDE == 0 && COURSE.kind == COURSE_PAIR) {
                    SIDE = 1;
                    Movie_GotoLabel(&gUltimateChara->movie[1], "fr_partnerselect");
                    Movie_SetRate(&gUltimateChara->movie[3], 60);
                    Movie_Reset(&gUltimateChara->movie[3]);
                    PLAY_LINE(NULL, 0xE);
                }
            } else {
                switch (TYPE) {
                    case TYPE_CUSTOM:
                        gUltimateChara->flags |= CHARA_ITEMS(SIDE);
                    case TYPE_NORMAL:
                        PLAY_SE(SE_OK);
                        gUltimateChara->flags |= CHARA_COLOR(SIDE);
                        Movie_GotoLabel(&gUltimateChara->movie[4 + SIDE], "fr_color_select");
                        COLOR = gUltimateChara->colorSet[SIDE];
                        if (COLOR >= COLOR_NUM) {
                            COLOR = COLOR_NUM - 1;
                        }
                        break;
                    case TYPE_EVOLUTION:
                        if (!(gUltimateChara->flags & CHARA_ANY_EDIT)) {
                            gUltimateChara->flags |= CHARA_EDIT(SIDE);
                            PLAY_SE(SE_OK);
                        }
                        break;
                }
            }
        } else {
            gUltimateChara->flags |= CHARA_TYPE(SIDE);
            if (COURSE.kind == COURSE_GIVEN) {
                gUltimateChara->flags |= CHARA_READY(SIDE);
                gUltimateChara->flags |= CHARA_DONE(SIDE);
                gUltimateChara->time = MENU_LEAVE_TIME;
                PLAY_SE(SE_OK);
                if (SIDE == 0 && COURSE.kind == COURSE_PAIR) {
                    SIDE = 1;
                    Movie_GotoLabel(&gUltimateChara->movie[1], "fr_partnerselect");
                    Movie_SetRate(&gUltimateChara->movie[3], 60);
                    Movie_Reset(&gUltimateChara->movie[3]);
                    PLAY_LINE(NULL, 0xE);
                }
            } else {
                Movie_GotoLabel(&gUltimateChara->movie[4 + SIDE], "fr_type_in");
                Sound_Play(1, SE_MOVE, 0x40, 0x40, 1);
            }
        }
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        if (HAS_FLAG(CHARA_TYPE)) {
            if (HAS_FLAG(CHARA_ITEMS)) {
                gUltimateChara->flags ^= CHARA_ITEMS(SIDE);
            }
            if (HAS_FLAG(CHARA_READY)) {
                gUltimateChara->flags ^= CHARA_READY(SIDE);
            }
            if (HAS_FLAG(CHARA_DONE)) {
                gUltimateChara->flags ^= CHARA_DONE(SIDE);
            }
            PLAY_SE(SE_BACK);
            if (HAS_FLAG(CHARA_COLOR)) {
                Movie_GotoLabel(&gUltimateChara->movie[4 + SIDE], "fr_color_select_out");
            } else {
                Movie_GotoLabel(&gUltimateChara->movie[4 + SIDE], "fr_type_out");
            }
            gUltimateChara->flags &= ~0x1000 << SIDE;
            gUltimateChara->flags &= ~0x800000 << SIDE;
        } else {
            SIDE = 0;
            if (HAS_FLAG(CHARA_DONE)) {
                Movie_GotoLabel(&gUltimateChara->movie[1], "fr_partnerselect_out");
                Movie_GotoLabel(&gUltimateChara->movie[3], "fr_out");
                if (HAS_FLAG(CHARA_TYPE)) {
                    gUltimateChara->flags ^= CHARA_TYPE(SIDE);
                }
                if (HAS_FLAG(CHARA_ITEMS)) {
                    gUltimateChara->flags ^= CHARA_ITEMS(SIDE);
                }
                if (HAS_FLAG(CHARA_READY)) {
                    gUltimateChara->flags ^= CHARA_READY(SIDE);
                }
                if (HAS_FLAG(CHARA_DONE)) {
                    gUltimateChara->flags ^= CHARA_DONE(SIDE);
                }
                PLAY_SE(SE_BACK);
            } else if (gUltimateChara->loadState == LOAD_DONE) {
                gUltimateChara->talk = 1;
                *isOn = 0;
                PLAY_SE(SE_BACK);
            }
        }
    }
}

/* The screens for a character's items. */
void UltimateChara_Edit(void) {
    s32 isOpen = 1;
    s32 kind;

    if (!(gUltimateChara->flags & CHARA_EDIT_LOAD)) {
        gUltimateChara->flags |= CHARA_EDIT_LOAD;
        File_LoadStep(gGameWork->fileBase + 0xE, 0, 1);
        ScreenFade_Out(0, 0, 0);
    } else if (!(gUltimateChara->flags & CHARA_EDIT_OPEN)) {
        gFileLoadStep = (s32)File_LoadStep(0, 0, 0);
        if (gFileLoadStep != 0) {
            gUltimateChara->flags |= CHARA_EDIT_OPEN;
            gGameWork->edit.idx = gUltimateChara->column[SIDE] + gUltimateChara->row[SIDE] * LIST_COLUMNS;
            kind = gGameWork->unk1C;
            gGameWork->unk1C = SCREEN_KIND_37;
            while (isOpen) {
                switch (gGameWork->unk1C) {
                    case SCREEN_KIND_37:
                        if (CharaEdit_Run(1)) {
                            gGameWork->unk1C = SCREEN_KIND_38;
                        } else {
                            isOpen = 0;
                        }
                        break;
                    case SCREEN_KIND_38:
                        ItemList_Run(2);
                        gGameWork->unk1C = SCREEN_KIND_37;
                        break;
                }
            }
            gGameWork->unk1C = kind;
            if (gUltimateChara->flags & CHARA_EDIT(0)) {
                gUltimateChara->flags ^= CHARA_EDIT(0);
            } else if (gUltimateChara->flags & CHARA_EDIT(1)) {
                gUltimateChara->flags ^= CHARA_EDIT(1);
            }
            gUltimateChara->flags &= ~CHARA_EDIT_LOAD;
            gUltimateChara->flags &= ~CHARA_EDIT_OPEN;
            gGameWork->edit.flags &= ~GAME_EDIT_PAD_2;
            gGameWork->edit.flags &= ~GAME_EDIT_SIDE_2;
            ScreenFade_In(0, 0, 0);
            Mem_Free((void *)gFileLoadStep);
            gFileLoadStep = 0;
        }
    }
}

s32 UltimateChara_Run(s32 part) {
    s32 isOn = 1;

    UltimateChara_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        UltimateChara_Load();
        VifList_Send();
        Pad_UpdateSlow();
        Sound_Update();
        ScreenFade_Update();
        UltimateChara_Talk();
        UltimateChara_Step();
        UltimateChara_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gUltimateChara->isBegun && !Movie_TakesPad(&gUltimateChara->movie[1])) {
            gUltimateChara->isBegun = 1;
            PLAY_LINE(NULL, 0xC);
        }
        if (gUltimateChara->flags & CHARA_ANY_EDIT) {
            if (gUltimateChara->loadState == LOAD_DONE) {
                UltimateChara_Edit();
            }
        } else if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            if (gUltimateChara->loadState != LOAD_DONE) {
                continue;
            }
            break;
        } else if ((gUltimateChara->flags & CHARA_BOTH_DONE) == CHARA_BOTH_DONE) {
            if (gUltimateChara->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                ULTIMATE_GAME->idx[0][0] = gUltimateChara->column[0] + gUltimateChara->row[0] * LIST_COLUMNS;
                ULTIMATE_GAME->idx[1][0] = gUltimateChara->column[1] + gUltimateChara->row[1] * LIST_COLUMNS;
                ULTIMATE_GAME->form[0][0] = gUltimateChara->form[0];
                ULTIMATE_GAME->form[1][0] = gUltimateChara->form[1];
                ULTIMATE_GAME->color[0][0] = gUltimateChara->color[0];
                ULTIMATE_GAME->color[1][0] = gUltimateChara->color[1];
            }
        } else if (gUltimateChara->talk == 0) {
            UltimateChara_Control(&isOn);
        }
    }
    if (isOn) {
        ULTIMATE.flags &= ~ULTIMATE_ITEMS(0);
        ULTIMATE.flags &= ~ULTIMATE_ITEMS(1);
        if (COURSE.kind == COURSE_PAIR) {
            ULTIMATE.chara[0] = ENTRY(0).id;
            ULTIMATE.chara[1] = ENTRY(1).id;
            ULTIMATE.idx[0] = gUltimateChara->column[0] + gUltimateChara->row[0] * LIST_COLUMNS;
            ULTIMATE.idx[1] = gUltimateChara->column[1] + gUltimateChara->row[1] * LIST_COLUMNS;
            ULTIMATE.color[0] = gUltimateChara->color[0];
            ULTIMATE.color[1] = gUltimateChara->color[1];
            ULTIMATE.num = 2;
        } else {
            ULTIMATE.chara[0] = ENTRY(0).id;
            ULTIMATE.chara[1] = -1;
            ULTIMATE.idx[0] = gUltimateChara->column[0] + gUltimateChara->row[0] * LIST_COLUMNS;
            ULTIMATE.idx[1] = -1;
            ULTIMATE.color[0] = gUltimateChara->color[0];
            ULTIMATE.color[1] = gUltimateChara->color[1];
            ULTIMATE.num = 1;
        }
        if (gUltimateChara->flags & CHARA_ITEMS(0)) {
            ULTIMATE.flags |= ULTIMATE_ITEMS(0);
        }
        if (gUltimateChara->flags & CHARA_ITEMS(1)) {
            ULTIMATE.flags |= ULTIMATE_ITEMS(1);
        }
        ULTIMATE.stage = COURSE.stage - 1;
        ULTIMATE_SAVE.seen |= 2 << ULTIMATE.course;
    }
    UltimateChara_Term();
    VifList_Reset();
    return isOn;
}
