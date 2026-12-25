#include "common.h"
#include "menu/ultimate.h"

/*
 * Ultimate Battle: the choice of the course and its level. A tower shows who is waiting on each floor; it moves down to
 * the ground and up again by itself.
 */

#define TOWER_MOVIES 4
#define TOWER_FLOORS 3 /* seen at the same time */
#define TOWER_NOBODY (-1) /* the floor under the first one */
#define TOWER_SPEED 15.0f
#define TOWER_LEFT (-256.0f)
#define TOWER_RIGHT 512.0f
#define TEXT_NAME 0x2F
#define TEXT_ABOUT 0x3E

/* Who is on the floors of a course; in some courses two on each. */
typedef struct {
    s32 chara[2][10];
} UltimateFighters; /* 0x50 */

typedef struct {
    void *file;
    u32 *archive;
    u32 *faces; /* 8 */
    u32 *texts;
    Movie movie[TOWER_MOVIES]; /* 0x10: clouds in front, tower, clouds behind, the texts */
    PictureTex *back; /* 0xB0 */
    MoviePic *picture[17]; /* 0xB4 */
    MoviePic *cloudPicture[1]; /* 0xF8 */
    MoviePic *towerPicture[16]; /* 0xFC: from [2] on the faces: PLATE */
    s32 flags; /* 0x13C */
    s32 cursor;
    s32 level; /* 0x144 */
    s32 line;
    s32 course[ULTIMATE_COURSES]; /* 0x14C: those that are open */
    s32 num; /* 0x188 */
    s32 time;
    s32 isBegun; /* 0x190 */
    s32 talk;
    s32 mode; /* 0x198 */
    s32 floorAbove; /* guess */
    s32 floor; /* 0x1A0: the first one that is seen */
    s32 nextFloor[2]; /* 0x1A4: the one that comes next and the one behind it */
    s32 wait; /* 0x1AC */
    s32 step; /* 0x1B0: of the movement */
    s32 left; /* 0x1B4: floors to go */
    f32 x; /* 0x1B8: of the tower */
    f32 cloud[2]; /* 0x1BC */
    UltimateCourse *info; /* 0x1C4 */
    UltimateFighters *fighters;
    MovieRect *font; /* 0x1CC */
    MovieRect *scoreFont;
} UltimateTower; /* 0x1D4 */

/* UltimateTower.flags */
#define TOWER_FLAG_1 1
#define TOWER_LEAVE 2
#define TOWER_MOVES 4

/* UltimateTower.mode */
enum { MODE_COURSE, MODE_LEVEL };

/* UltimateTower.step: the first one of each movement. */
#define STEP_DOWN 1
#define STEP_UP 21
#define STEP_NEXT 41
#define STEP_LAST 61

UltimateTower *gUltimateTower = NULL;

#define TOWER_COURSE gUltimateTower->course[gUltimateTower->cursor]
#define TOWER_INFO gUltimateTower->info[TOWER_COURSE]
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gUltimateTower->faces, (id) + 1))

/* The pictures of the plate `n`. */
#define PLATE(n) gUltimateTower->towerPicture[2 + (n) * 3]
#define PLATE_LEFT(n) gUltimateTower->towerPicture[3 + (n) * 3]
#define PLATE_RIGHT(n) gUltimateTower->towerPicture[4 + (n) * 3]

/* Puts the faces on the plates. Until the course is done only the one on top is seen; courses of kind 1 show all. */
void UltimateTower_SetPlates(void) {
    ScreenTex *tex[2];
    s32 chara[2];
    s32 i;

    PLATE(0) = NULL;
    PLATE_LEFT(0) = NULL;
    PLATE_RIGHT(0) = NULL;
    PLATE(1) = NULL;
    PLATE_LEFT(1) = NULL;
    PLATE_RIGHT(1) = NULL;
    PLATE(2) = NULL;
    PLATE_LEFT(2) = NULL;
    PLATE_RIGHT(2) = NULL;
    PLATE(3) = NULL;
    PLATE_LEFT(3) = NULL;
    PLATE_RIGHT(3) = NULL;
    for (i = 0; i < TOWER_FLOORS; i++) {
        if (gUltimateTower->floor + i < TOWER_INFO.battles && gUltimateTower->floor + i != TOWER_NOBODY) {
            if (TOWER_INFO.kind == COURSE_PAIR || TOWER_INFO.kind == COURSE_4) {
                if (ULTIMATE_SAVE.goal[TOWER_COURSE] != 0 || gUltimateTower->floor + i == TOWER_INFO.battles - 1) {
                    chara[0] = gUltimateTower->fighters[TOWER_COURSE].chara[0][gUltimateTower->floor + i];
                    chara[1] = gUltimateTower->fighters[TOWER_COURSE].chara[1][gUltimateTower->floor + i];
                } else {
                    chara[1] = CHARA_NONE;
                    chara[0] = CHARA_NONE;
                }
                tex[0] = FACE_TEX(chara[0]);
                tex[1] = FACE_TEX(chara[1]);
                switch (i) {
                    case 0:
                        PLATE_LEFT(0) = TEX_PICTURE(tex[0], 0);
                        PLATE_RIGHT(0) = TEX_PICTURE(tex[1], 0);
                        break;
                    case 1:
                        PLATE_LEFT(1) = TEX_PICTURE(tex[0], 0);
                        PLATE_RIGHT(1) = TEX_PICTURE(tex[1], 0);
                        break;
                    case 2:
                        PLATE_LEFT(2) = TEX_PICTURE(tex[0], 0);
                        PLATE_RIGHT(2) = TEX_PICTURE(tex[1], 0);
                        break;
                }
            } else if (TOWER_INFO.kind == COURSE_SINGLE) {
                chara[0] = gUltimateTower->fighters[TOWER_COURSE].chara[0][gUltimateTower->floor + i];
                tex[0] = FACE_TEX(chara[0]);
                switch (i) {
                    case 0:
                        PLATE(0) = TEX_PICTURE(tex[0], 0);
                        break;
                    case 1:
                        PLATE(1) = TEX_PICTURE(tex[0], 0);
                        break;
                    case 2:
                        PLATE(2) = TEX_PICTURE(tex[0], 0);
                        break;
                }
            } else {
                if (ULTIMATE_SAVE.goal[TOWER_COURSE] != 0 || gUltimateTower->floor + i == TOWER_INFO.battles - 1) {
                    chara[0] = gUltimateTower->fighters[TOWER_COURSE].chara[0][gUltimateTower->floor + i];
                } else {
                    chara[0] = CHARA_NONE;
                }
                tex[0] = FACE_TEX(chara[0]);
                switch (i) {
                    case 0:
                        PLATE(0) = TEX_PICTURE(tex[0], 0);
                        break;
                    case 1:
                        PLATE(1) = TEX_PICTURE(tex[0], 0);
                        break;
                    case 2:
                        PLATE(2) = TEX_PICTURE(tex[0], 0);
                        break;
                }
            }
        }
    }
    if (gUltimateTower->nextFloor[0] < TOWER_INFO.battles && gUltimateTower->nextFloor[0] != TOWER_NOBODY) {
        if (TOWER_INFO.kind == COURSE_PAIR || TOWER_INFO.kind == COURSE_4) {
            if (ULTIMATE_SAVE.goal[TOWER_COURSE] != 0 || gUltimateTower->nextFloor[0] == TOWER_INFO.battles - 1) {
                chara[0] = gUltimateTower->fighters[TOWER_COURSE].chara[0][gUltimateTower->nextFloor[0]];
                chara[1] = gUltimateTower->fighters[TOWER_COURSE].chara[1][gUltimateTower->nextFloor[0]];
            } else {
                chara[1] = CHARA_NONE;
                chara[0] = CHARA_NONE;
            }
            tex[0] = FACE_TEX(chara[0]);
            tex[1] = FACE_TEX(chara[1]);
            PLATE_LEFT(3) = TEX_PICTURE(tex[0], 0);
            PLATE_RIGHT(3) = TEX_PICTURE(tex[1], 0);
        } else if (TOWER_INFO.kind == COURSE_SINGLE) {
            chara[0] = gUltimateTower->fighters[TOWER_COURSE].chara[0][gUltimateTower->nextFloor[0]];
            tex[0] = FACE_TEX(chara[0]);
            PLATE(3) = TEX_PICTURE(tex[0], 0);
        } else {
            if (ULTIMATE_SAVE.goal[TOWER_COURSE] != 0 || gUltimateTower->nextFloor[0] == TOWER_INFO.battles - 1) {
                chara[0] = gUltimateTower->fighters[TOWER_COURSE].chara[0][gUltimateTower->nextFloor[0]];
            } else {
                chara[0] = CHARA_NONE;
            }
            tex[0] = FACE_TEX(chara[0]);
            PLATE(3) = TEX_PICTURE(tex[0], 0);
        }
    }
}

#define SHOW_TOP()                                             \
    gUltimateTower->floorAbove = TOWER_INFO.battles - 1;       \
    gUltimateTower->floor = gUltimateTower->floorAbove - 1; \
    gUltimateTower->nextFloor[0] = TOWER_INFO.battles + 1;         \
    gUltimateTower->nextFloor[1] = TOWER_INFO.battles + 2;         \
    UltimateTower_SetPlates()

void UltimateTower_Reset(void) {
    Movie_Reset(&gUltimateTower->movie[1]);
    SHOW_TOP();
}

void UltimateTower_Down(void) {
    gUltimateTower->floorAbove--;
    gUltimateTower->floor--;
    gUltimateTower->nextFloor[0] = gUltimateTower->floor + 3;
    gUltimateTower->nextFloor[1] = gUltimateTower->floor + 4;
    Movie_GotoLabel(&gUltimateTower->movie[1], "fr_down");
    UltimateTower_SetPlates();
}

void UltimateTower_Up(void) {
    gUltimateTower->floorAbove++;
    gUltimateTower->floor++;
    gUltimateTower->nextFloor[0] = gUltimateTower->floor - 1;
    gUltimateTower->nextFloor[1] = gUltimateTower->floor + 3;
    Movie_GotoLabel(&gUltimateTower->movie[1], "fr_up");
    UltimateTower_SetPlates();
}

#define LOAD_TEX(part)                                              \
    tex = (ScreenTex *)ARCHIVE_PART(gUltimateTower->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void UltimateTower_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    gUltimateTower = Mem_Alloc(sizeof(UltimateTower));
    memset(gUltimateTower, 0, sizeof(UltimateTower));
    gUltimateTower->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateTower->archive = func_002B24C8(gUltimateTower->file, NULL, 0);
    LOAD_TEX(5);
    gUltimateTower->back = (PictureTex *)tex;
    LOAD_TEX(22);
    gUltimateTower->picture[12] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gUltimateTower->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gUltimateTower->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(14);
    gUltimateTower->picture[11] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gUltimateTower->picture[6] = TEX_PICTURE(tex, 0);
    LOAD_TEX(4);
    gUltimateTower->picture[15] = TEX_PICTURE(tex, 0);
    LOAD_TEX(13);
    gUltimateTower->picture[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gUltimateTower->picture[16] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gUltimateTower->picture[0] = TEX_PICTURE(tex, 0);
    gUltimateTower->picture[9] = TEX_PICTURE(tex, 1);
    LOAD_TEX(10);
    gUltimateTower->picture[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gUltimateTower->picture[10] = TEX_PICTURE(tex, 0);
    LOAD_TEX(17);
    gUltimateTower->picture[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(19);
    gUltimateTower->picture[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(18);
    gUltimateTower->picture[3] = TEX_PICTURE(tex, 0);
    movie = &gUltimateTower->movie[3];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateTower->archive, 2), gUltimateTower->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(7);
    gUltimateTower->cloudPicture[0] = TEX_PICTURE(tex, 0);
    movie = &gUltimateTower->movie[2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateTower->archive, 9), gUltimateTower->cloudPicture);
    Movie_SetRate(movie, 60);
    movie = &gUltimateTower->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateTower->archive, 8), gUltimateTower->cloudPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(27);
    gUltimateTower->towerPicture[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(26);
    gUltimateTower->towerPicture[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(24);
    gUltimateTower->towerPicture[14] = TEX_PICTURE(tex, 0);
    movie = &gUltimateTower->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateTower->archive, 25), gUltimateTower->towerPicture);
    Movie_SetRate(movie, 60);
    gUltimateTower->faces = func_002B24C8(ARCHIVE_PART(gUltimateTower->archive, 28), NULL, 0);
    for (i = 0; i < ULTIMATE_FACES; i++) {
        tex = FACE_TEX(i);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gUltimateTower->texts = ARCHIVE_PART(gUltimateTower->archive, 21);
    gUltimateTower->font = (MovieRect *)ARCHIVE_PART(gUltimateTower->archive, 16);
    gUltimateTower->scoreFont = (MovieRect *)ARCHIVE_PART(gUltimateTower->archive, 20);
    gUltimateTower->info = (UltimateCourse *)(ARCHIVE_PART(gUltimateTower->archive, 1) + 1);
    gUltimateTower->fighters = (UltimateFighters *)(ARCHIVE_PART(gUltimateTower->archive, 23) + 1);
    gUltimateTower->level = 1;
    for (i = 0; i < ULTIMATE_COURSES; i++) {
        if (func_0024B598(gUltimateTower->info, i)) {
            if (ULTIMATE.course == i) {
                gUltimateTower->cursor = gUltimateTower->num;
            }
            gUltimateTower->course[gUltimateTower->num++] = i;
        }
    }
    SHOW_TOP();
}

void UltimateTower_Term(void) {
    s32 i;

    for (i = 0; i < TOWER_MOVIES; i++) {
        Movie_Close(&gUltimateTower->movie[i]);
    }
    Mem_Free(gUltimateTower->faces);
    Mem_Free(gUltimateTower->archive);
    Mem_Free(gUltimateTower);
}

/* Which look a floor has: the first one has its own, the others change by turns, counted from the top. */
#define FLOOR_CLUT(floor)                                                           \
    (TOWER_INFO.battles & 1 ? ((floor) & 1 ? ((floor) ? 0 : 5) : ((floor) == 0 ? 6 : 1)) \
                            : ((floor) & 1 ? ((floor) == 0 ? 6 : 1) : ((floor) ? 0 : 5)))

void UltimateTower_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 clut;
    s32 i;

    Picture_Draw(gUltimateTower->back, 0, 0x80);
    movie = &gUltimateTower->movie[3];
    Movie_FindClip(movie, "mc_dummy_text_1", &ref);
    ScreenText_Draw(movie, &ref, 4, 4, gUltimateTower->texts, TOWER_COURSE + TEXT_NAME, 0);
    Movie_FindClip(movie, "mc_dummy_text_2", &ref);
    ScreenText_DrawColor(movie, &ref, 4, 4, gUltimateTower->texts, TOWER_COURSE + TEXT_ABOUT, 0, 0xFF303080,
                         0x20202040);
    rect.top = 0x20;
    rect.bottom = 0x40;
    rect.left = 0;
    rect.right = 0x200;
    Movie_FindClip(movie, "mc_menu_level", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = TOWER_COURSE % 8 % 4 * 64;
    rect.bottom = rect.top + 64;
    rect.left = TOWER_COURSE % 8 / 4 * 256;
    rect.right = rect.left + 256;
    Movie_FindClip(movie, "mc_couse_name", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipClut(movie, &ref, TOWER_COURSE / 8);
    rect.bottom = TOWER_INFO.battles * 32;
    rect.top = rect.bottom - 32;
    rect.left = 0;
    rect.right = 0x100;
    Movie_FindClip(movie, "mc_all_battle_text", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        char name[32];
        MovieRef number[2];
        u8 digit[3];

        for (i = 0; i < 2; i++) {
            sprintf(name, "mc_couse_number%d", 1 - i);
            Movie_FindClip(movie, name, &number[i]);
        }
        Digits_SetZeros(digit, TOWER_COURSE + 1, 2, 1);
        Digits_Draw(movie, number, 0, 0, gUltimateTower->font, digit);
    }
    {
        char name[32];
        MovieRef number[7];
        u8 digit[8];

        for (i = 0; i < 7; i++) {
            sprintf(name, "mc_score_number%d", 7 - i);
            Movie_FindClip(movie, name, &number[i]);
        }
        if (ULTIMATE_SAVE.goal[TOWER_COURSE] != 0) {
            Digits_Set(digit, ULTIMATE_SAVE.record[gUltimateTower->level][TOWER_COURSE].score * 100, 7);
            Digits_Draw(movie, number, 0, 0, gUltimateTower->scoreFont, digit);
        } else {
            digit[0] = DIGIT_DASH;
            digit[1] = DIGIT_DASH;
            digit[2] = DIGIT_DASH;
            digit[3] = DIGIT_DASH;
            digit[4] = DIGIT_DASH;
            digit[5] = DIGIT_DASH;
            digit[6] = DIGIT_DASH;
            digit[7] = DIGIT_END;
            Digits_Draw(movie, number, 0, 0, gUltimateTower->scoreFont, digit);
        }
    }
    if (ULTIMATE_SAVE.goal[TOWER_COURSE] != 0) {
        Movie_FindClip(movie, "mc_clearmark", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        rect.top = (ULTIMATE_SAVE.goal[TOWER_COURSE] - 1) / 2 * 32;
        rect.bottom = rect.top + 32;
        rect.left = (ULTIMATE_SAVE.goal[TOWER_COURSE] - 1) % 2 * 32;
        rect.right = rect.left + 32;
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_new_icon", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_FindClip(movie, "mc_clearmark", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        Movie_FindClip(movie, "mc_new_icon", &ref);
        if (!(ULTIMATE_SAVE.seen & (2 << TOWER_COURSE))) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    for (i = 0; i < ULTIMATE_LEVELS; i++) {
        char name[32];

        sprintf(name, "mc_level_box_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        rect.top = 0;
        rect.bottom = 0x40;
        rect.left = i * 64;
        rect.right = rect.left + 64;
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_SetClipClut(movie, &ref, i == gUltimateTower->level);
    }
    rect.top = 0;
    rect.bottom = 0x20;
    rect.left = 0x10;
    rect.right = 0x20;
    Movie_FindClip(movie, "mc_yazirushi_course_r", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_yazirushi_level_r", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gUltimateTower->mode == MODE_COURSE) {
        Movie_FindClip(movie, "mc_yazirushi_course", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_FindClip(movie, "mc_yazirushi_level", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else if (gUltimateTower->mode == MODE_LEVEL) {
        Movie_FindClip(movie, "mc_yazirushi_course", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        Movie_FindClip(movie, "mc_yazirushi_level", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_FindClip(movie, "mc_yazirushi_course", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        Movie_FindClip(movie, "mc_yazirushi_level", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    rect.top = 0;
    rect.bottom = 0x100;
    rect.left = 0;
    rect.right = 0x200;
    for (i = 0; i < 2; i++) {
        UltimateTower *tower = gUltimateTower;

        movie = &tower->movie[0];
        if (i) {
            movie = &tower->movie[2];
        }
        Movie_FindClip(movie, i ? "mc_cloud_1" : "mc_cloud_2", &ref);
        Movie_SetClipClut(movie, &ref, i ^ 1);
        Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateTower->cloud[i], NULL, i ? -0.5f : -0.2f, 0.0f);
    }
    movie = &gUltimateTower->movie[1];
    Movie_SetPos(movie, gUltimateTower->x, 0);
    for (i = 0; i < TOWER_FLOORS; i++) {
        char name[32];

        sprintf(name, "mc_tower_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gUltimateTower->floor + i < TOWER_INFO.battles) {
            if (gUltimateTower->floor + i == TOWER_NOBODY) {
                Movie_SetClipClut(movie, &ref, 2);
            } else {
                clut = FLOOR_CLUT(gUltimateTower->floor + i);
                Movie_SetClipClut(movie, &ref, clut);
            }
        } else if (gUltimateTower->floor + i == TOWER_INFO.battles + 1) {
            Movie_SetClipClut(movie, &ref, 3);
        } else {
            Movie_SetClipClut(movie, &ref, 4);
        }
    }
    for (i = 0; i < 2; i++) {
        if (gUltimateTower->nextFloor[i] == TOWER_INFO.battles + 1) {
            clut = 3;
        } else if (gUltimateTower->nextFloor[i] == TOWER_INFO.battles) {
            clut = 4;
        } else if (gUltimateTower->nextFloor[i] == TOWER_NOBODY) {
            clut = 2;
        } else {
            clut = FLOOR_CLUT(gUltimateTower->nextFloor[i]);
        }
        Movie_FindClip(movie, i ? "mc_tower_5" : "mc_tower_4", &ref);
        Movie_SetClipClut(movie, &ref, clut);
    }
    for (i = 0; i < TOWER_FLOORS; i++) {
        char name[32];

        sprintf(name, "mc_charaplate_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gUltimateTower->floor + i < TOWER_INFO.battles) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            if (gUltimateTower->floor + i == TOWER_NOBODY) {
                Movie_SetClipClut(movie, &ref, 8);
            } else if (TOWER_INFO.kind == COURSE_PAIR || TOWER_INFO.kind == COURSE_4) {
                Movie_SetClipClut(movie, &ref, 6);
            } else {
                Movie_SetClipClut(movie, &ref, 7);
            }
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    Movie_FindClip(movie, "mc_charaplate_4", &ref);
    if (gUltimateTower->nextFloor[0] < TOWER_INFO.battles) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        if (gUltimateTower->nextFloor[0] == TOWER_NOBODY) {
            Movie_SetClipClut(movie, &ref, 8);
        } else if (TOWER_INFO.kind == COURSE_PAIR || TOWER_INFO.kind == COURSE_4) {
            Movie_SetClipClut(movie, &ref, 6);
        } else {
            Movie_SetClipClut(movie, &ref, 7);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < TOWER_FLOORS; i++) {
        char name[32];

        sprintf(name, "mc_rank_number%d2", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gUltimateTower->floor + i < TOWER_INFO.battles) {
            if (gUltimateTower->floor + i == TOWER_NOBODY) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                rect.top = (gUltimateTower->floor + i + 1) / 5 * 32;
                rect.bottom = rect.top + 32;
                rect.left = (gUltimateTower->floor + i + 1) % 5 * 16;
                rect.right = rect.left + 16;
                Movie_SetClipRect(movie, &ref, &rect);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    Movie_FindClip(movie, "mc_rank_number42", &ref);
    if (gUltimateTower->nextFloor[0] < TOWER_INFO.battles) {
        if (gUltimateTower->nextFloor[0] == TOWER_NOBODY) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.top = (gUltimateTower->nextFloor[0] + 1) / 5 * 32;
            rect.bottom = rect.top + 32;
            rect.left = (gUltimateTower->nextFloor[0] + 1) % 5 * 16;
            rect.right = rect.left + 16;
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < TOWER_MOVIES; i++) {
        Movie_Draw(&gUltimateTower->movie[i]);
    }
}

/* What the guide says when the course is chosen. */
void UltimateTower_Talk(void) {
    if (gUltimateTower->talk == 0) {
        return;
    }
    switch (gUltimateTower->talk) {
        case 1:
            gUltimateTower->line = 0xF;
            gUltimateTower->talk++;
            PLAY_LINE(NULL, gUltimateTower->line);
            break;
        case 2:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gUltimateTower->talk++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gUltimateTower->talk = 3;
                PLAY_SE(SE_OK);
            }
            break;
        case 3:
            gUltimateTower->flags |= TOWER_FLAG_1;
            gUltimateTower->flags |= TOWER_LEAVE;
            gUltimateTower->time = 15;
            gUltimateTower->talk = 0;
            break;
    }
}

void UltimateTower_Move(void) {
    if (gUltimateTower->step == 0) {
        return;
    }
    switch (gUltimateTower->step) {
        case STEP_DOWN:
            gUltimateTower->wait = 0;
            gUltimateTower->step++;
            if (TOWER_INFO.battles < 2) {
                gUltimateTower->step = 0;
                break;
            }
        case STEP_DOWN + 1:
            gUltimateTower->wait++;
            if (gUltimateTower->wait == 180) {
                gUltimateTower->step++;
                gUltimateTower->wait = 0;
            }
            break;
        case STEP_DOWN + 2:
            gUltimateTower->left = TOWER_INFO.battles - 1;
            UltimateTower_Down();
            gUltimateTower->step++;
        case STEP_DOWN + 3:
            if (Movie_GetFlags(&gUltimateTower->movie[1]) & MOVIE_END) {
                gUltimateTower->left--;
                if (gUltimateTower->left) {
                    UltimateTower_Down();
                    Movie_StepBy(&gUltimateTower->movie[1], 1);
                } else {
                    gUltimateTower->step = STEP_UP;
                }
            }
            break;
        case STEP_UP:
            gUltimateTower->wait = 0;
            gUltimateTower->step++;
            if (TOWER_INFO.battles < 2) {
                gUltimateTower->step = 0;
                break;
            }
        case STEP_UP + 1:
            gUltimateTower->wait++;
            if (gUltimateTower->wait == 120) {
                gUltimateTower->step++;
                gUltimateTower->wait = 0;
            }
            break;
        case STEP_UP + 2:
            gUltimateTower->left = TOWER_INFO.battles - 1;
            UltimateTower_Up();
            gUltimateTower->step++;
        case STEP_UP + 3:
            if (Movie_GetFlags(&gUltimateTower->movie[1]) & MOVIE_END) {
                gUltimateTower->left--;
                if (gUltimateTower->left) {
                    UltimateTower_Up();
                    Movie_StepBy(&gUltimateTower->movie[1], 1);
                } else {
                    gUltimateTower->step = STEP_DOWN;
                }
            }
            break;
        case STEP_NEXT:
            gUltimateTower->flags |= TOWER_MOVES;
            gUltimateTower->x -= TOWER_SPEED;
            if (gUltimateTower->x <= TOWER_LEFT) {
                gUltimateTower->cursor++;
                if (gUltimateTower->cursor > gUltimateTower->num - 1) {
                    gUltimateTower->cursor = 0;
                }
                UltimateTower_Reset();
                gUltimateTower->x = TOWER_RIGHT;
                gUltimateTower->step++;
            }
            break;
        case STEP_NEXT + 1:
            gUltimateTower->x -= TOWER_SPEED;
            if (gUltimateTower->x < 0.0f) {
                gUltimateTower->flags &= ~TOWER_MOVES;
                gUltimateTower->x = 0.0f;
                gUltimateTower->step = STEP_DOWN;
            }
            break;
        case STEP_LAST:
            gUltimateTower->flags |= TOWER_MOVES;
            gUltimateTower->x += TOWER_SPEED;
            if (gUltimateTower->x >= TOWER_RIGHT) {
                gUltimateTower->cursor--;
                if (gUltimateTower->cursor < 0) {
                    gUltimateTower->cursor = gUltimateTower->num - 1;
                }
                UltimateTower_Reset();
                gUltimateTower->x = TOWER_LEFT;
                gUltimateTower->step++;
            }
            break;
        case STEP_LAST + 1:
            gUltimateTower->x += TOWER_SPEED;
            if (gUltimateTower->x >= 0.0f) {
                gUltimateTower->flags &= ~TOWER_MOVES;
                gUltimateTower->x = 0.0f;
                gUltimateTower->step = STEP_DOWN;
            }
            break;
    }
}

void UltimateTower_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gUltimateTower->movie[3])) {
        return;
    }
    switch (gUltimateTower->mode) {
        case MODE_COURSE:
            if ((gPad[0].repeat & PAD_LEFT) && !(gUltimateTower->flags & TOWER_MOVES)) {
                gUltimateTower->step = STEP_LAST;
                Sound_Play(2, SE_TURN, 0x40, 0x40, 1);
            } else if ((gPad[0].repeat & PAD_RIGHT) && !(gUltimateTower->flags & TOWER_MOVES)) {
                gUltimateTower->step = STEP_NEXT;
                Sound_Play(2, SE_TURN, 0x40, 0x40, 1);
            } else if ((gPad[0].repeat & (PAD_UP | PAD_DOWN)) && !(gUltimateTower->flags & TOWER_MOVES)) {
                gUltimateTower->mode = MODE_LEVEL;
                PLAY_SE(SE_MOVE);
            } else if ((gPad[0].pressed & PAD_CROSS) && !(gUltimateTower->flags & TOWER_MOVES)) {
                gUltimateTower->talk = 1;
                PLAY_SE(SE_OK);
            } else if ((gPad[0].pressed & PAD_TRIANGLE) && !(gUltimateTower->flags & TOWER_MOVES)) {
                ScreenFade_Out(0, 0, 0);
                *isOn = 0;
                PLAY_SE(SE_BACK);
            }
            break;
        case MODE_LEVEL:
            if (gPad[0].repeat & PAD_LEFT) {
                gUltimateTower->level--;
                if (gUltimateTower->level < 0) {
                    gUltimateTower->level = ULTIMATE_LEVELS - 1;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].repeat & PAD_RIGHT) {
                gUltimateTower->level++;
                if (gUltimateTower->level >= ULTIMATE_LEVELS) {
                    gUltimateTower->level = 0;
                }
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].repeat & (PAD_UP | PAD_DOWN)) {
                gUltimateTower->mode = MODE_COURSE;
                PLAY_SE(SE_MOVE);
            } else if (gPad[0].pressed & PAD_CROSS) {
                gUltimateTower->talk = 1;
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                ScreenFade_Out(0, 0, 0);
                *isOn = 0;
                PLAY_SE(SE_BACK);
            }
            break;
    }
}

void UltimateTower_Step(void) {
    s32 i;

    for (i = 0; i < TOWER_MOVIES; i++) {
        Movie_Step(&gUltimateTower->movie[i]);
    }
}

s32 UltimateTower_Run(s32 part) {
    s32 isOn = 1;

    UltimateTower_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        UltimateTower_Talk();
        UltimateTower_Move();
        UltimateTower_Step();
        UltimateTower_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gUltimateTower->isBegun && Movie_TakesPad(&gUltimateTower->movie[3])) {
            gUltimateTower->isBegun = 1;
            gUltimateTower->step = STEP_DOWN;
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gUltimateTower->flags & TOWER_LEAVE) {
            if (gUltimateTower->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                ULTIMATE.course = TOWER_COURSE;
                ULTIMATE.level = gUltimateTower->level;
            }
        } else if (gUltimateTower->talk == 0) {
            UltimateTower_Control(&isOn);
        }
    }
    UltimateTower_Term();
    VifList_Reset();
    return isOn;
}
