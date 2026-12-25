#include "common.h"
#include "battle/battle_main.h"
#include "menu/ultimate.h"
#include "menu/ultimate_fight.h"

/*
 * Ultimate Battle: the tower before each fight. After a won one it moves down by a floor; sometimes somebody comes in
 * between. It sets up the fight.
 */

#define CLIMB_MOVIES 6
#define ROWS 3 /* floors that are seen at the same time */
#define ROW_NOBODY (-1) /* the floor under the first one */
#define PACKED_SIZE 0xB000
#define PORTRAIT_SIZE 0x10560
#define INTRUDER_PACKED_SIZE 0xB800
#define FILE_PORTRAIT 0x5EE /* of the first character */
#define FILE_INTRUDER 0x6A3
#define LEAVE_WAIT 15
#define SHOW_TIME 180

/* UltimateClimb.movie */
enum { MOVIE_CLOUD, MOVIE_TOWER, MOVIE_RANK, MOVIE_CLOUD_2, MOVIE_MAIN, MOVIE_INTRUDER };

typedef struct {
    void *file;
    u32 *archive;
    void *packed[2]; /* 8 */
    u32 *portrait[2]; /* 0x10 */
    u32 *faces; /* 0x18 */
    void *intruderPacked;
    u32 *intruderPortrait; /* 0x20 */
    u32 *names;
    u32 *forms; /* 0x28 */
    Movie movie[CLIMB_MOVIES]; /* 0x2C */
    PictureTex *back; /* 0x11C */
    ScreenTex *rankTex; /* 0x120 */
    MoviePic *picture[19]; /* 0x124: [11] and [8] are the opponents */
    MoviePic *cloudPicture[1]; /* 0x170 */
    MoviePic *towerPicture[16]; /* 0x174: from [2] on the faces: PLATE */
    MoviePic *intruderPicture[11]; /* 0x1B4 */
    MoviePic *rankPicture[10]; /* 0x1E0: the plate that is turned over */
    s32 flags; /* 0x208 */
    s32 unk20C[2];
    s32 wait; /* 0x214: until the screen gets dark */
    s32 isReady;
    s32 unk21C;
    s32 step; /* 0x220: STEP_* */
    s32 time;
    s32 loadState; /* 0x228: LOAD_* */
    s32 unk22C;
    s32 left; /* 0x230: floors to go */
    s32 fight;
    s32 exp; /* 0x238 */
    s32 floor;
    s32 row; /* 0x240: the first one that is seen */
    s32 nextRow[2]; /* 0x244: the one that comes next and the one behind it */
    f32 cloud[2]; /* 0x24C */
    f32 effect[2]; /* 0x254 */
    f32 intruderEffect[2]; /* 0x25C */
    f32 alpha[2]; /* 0x264: of the opponents */
    Item *item; /* 0x26C */
    ItemParam *param;
    UltimateCourse *course; /* 0x274 */
    UltimateFighters *fighters;
    UltimateTeam *team; /* 0x27C */
    UltimateEnemy *enemy;
    MovieRect *font; /* 0x284 */
} UltimateClimb; /* 0x288 */

/* UltimateClimb.flags; those with a number stand once for each opponent. */
#define CLIMB_CHOSEN 1
#define CLIMB_LEAVE 2
#define CLIMB_LOADS(n) (4 << (n))
#define CLIMB_SHOWN(n) (0x10 << (n))
#define CLIMB_LOAD_AGAIN 0x40
#define CLIMB_LOADED 0x80
#define CLIMB_WON 0x100 /* the floor was won, not only a fight against one who came in between */
#define CLIMB_INTRUDER 0x200

/* UltimateClimb.step: the first one of each part. */
#define STEP_CONTROL 0
#define STEP_FIGHT 1
#define STEP_WON 0x33
#define STEP_INTRUDER 0x65
#define STEP_DOWN 0x97
#define STEP_ALL_DOWN 0xC9 /* courses of kind 1 are done with one fight */
#define STEP_251 0xFB
#define STEP_301 0x12D
#define STEP_TURN 0x15F /* shows who is on the floor */

enum { LOAD_START = 1, LOAD_WAIT, LOAD_UNPACK, LOAD_DONE, LOAD_5, LOAD_AGAIN };

UltimateClimb *gUltimateClimb = NULL;

s64 func_00339410(void);

#define COURSE gUltimateClimb->course[ULTIMATE.course]
#define FIGHTERS gUltimateClimb->fighters[ULTIMATE.course]
#define FACE_TEX(id) ((ScreenTex *)ARCHIVE_PART(gUltimateClimb->faces, (id) + 1))

/* The pictures of the plate `n`. */
#define PLATE(n) gUltimateClimb->towerPicture[2 + (n) * 3]
#define PLATE_LEFT(n) gUltimateClimb->towerPicture[3 + (n) * 3]
#define PLATE_RIGHT(n) gUltimateClimb->towerPicture[4 + (n) * 3]

/* Whether somebody comes in between: in some courses, on the last floor, if the last fight was won in a certain way. */
void UltimateClimb_CheckIntruder(void) {
    if (ULTIMATE_INTRUDER(COURSE)->isThere == 0) {
        ULTIMATE.flags &= ~ULTIMATE_FLAG_20000;
        return;
    }
    if (ULTIMATE.flags & ULTIMATE_FLAG_INTRUDED) {
        ULTIMATE.flags &= ~ULTIMATE_FLAG_20000;
        return;
    }
    switch (ULTIMATE.course) {
        case 0:
            if (gUltimateClimb->floor == 0 && (ULTIMATE.flags & ULTIMATE_FLAG_20000)) {
                gUltimateClimb->flags |= CLIMB_INTRUDER;
            }
            break;
        case 5:
            if (gUltimateClimb->floor == 0 && (ULTIMATE.flags & ULTIMATE_FLAG_20000)) {
                gUltimateClimb->flags |= CLIMB_INTRUDER;
            }
            break;
        case 2:
        case 6:
            if (ULTIMATE.flags & ULTIMATE_FLAG_20000) {
                gUltimateClimb->flags |= CLIMB_INTRUDER;
            }
            break;
        case 7:
            if (gUltimateClimb->floor == 0 && (ULTIMATE.flags & ULTIMATE_FLAG_20000)) {
                gUltimateClimb->flags |= CLIMB_INTRUDER;
            }
            break;
        case 9:
            if (gUltimateClimb->floor == 0 && (ULTIMATE.flags & ULTIMATE_FLAG_20000)) {
                gUltimateClimb->flags |= CLIMB_INTRUDER;
            }
            break;
        case 13:
            if (gUltimateClimb->floor == 0 && (ULTIMATE.flags & ULTIMATE_FLAG_20000)) {
                gUltimateClimb->flags |= CLIMB_INTRUDER;
            }
            break;
        case 14:
            if (gUltimateClimb->floor == 0 && ULTIMATE.level == ULTIMATE_LEVELS - 1) {
                gUltimateClimb->flags |= CLIMB_INTRUDER;
            }
            break;
    }
    ULTIMATE.flags &= ~ULTIMATE_FLAG_20000;
}

/*
 * Puts the faces on the plates. Until the course is done nobody below the player's floor is seen; courses of kind 1 show
 * all.
 */
void UltimateClimb_SetFaces(void) {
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
    for (i = 0; i < ROWS; i++) {
        if (gUltimateClimb->row + i < COURSE.battles && gUltimateClimb->row + i != ROW_NOBODY) {
            if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
                if (ULTIMATE_SAVE.goal[ULTIMATE.course] != 0 || gUltimateClimb->row + i >= gUltimateClimb->floor) {
                    chara[0] = gUltimateClimb->fighters[ULTIMATE.course].chara[0][gUltimateClimb->row + i];
                    chara[1] = gUltimateClimb->fighters[ULTIMATE.course].chara[1][gUltimateClimb->row + i];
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
            } else if (COURSE.kind == COURSE_SINGLE) {
                chara[0] = gUltimateClimb->fighters[ULTIMATE.course].chara[0][gUltimateClimb->row + i];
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
                if (ULTIMATE_SAVE.goal[ULTIMATE.course] != 0 || gUltimateClimb->row + i >= gUltimateClimb->floor) {
                    chara[0] = gUltimateClimb->fighters[ULTIMATE.course].chara[0][gUltimateClimb->row + i];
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
    if (gUltimateClimb->nextRow[0] < COURSE.battles && gUltimateClimb->nextRow[0] != ROW_NOBODY) {
        if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
            if (ULTIMATE_SAVE.goal[ULTIMATE.course] != 0 || gUltimateClimb->nextRow[0] >= gUltimateClimb->floor) {
                chara[0] = gUltimateClimb->fighters[ULTIMATE.course].chara[0][gUltimateClimb->nextRow[0]];
                chara[1] = gUltimateClimb->fighters[ULTIMATE.course].chara[1][gUltimateClimb->nextRow[0]];
            } else {
                chara[1] = CHARA_NONE;
                chara[0] = CHARA_NONE;
            }
            tex[0] = FACE_TEX(chara[0]);
            tex[1] = FACE_TEX(chara[1]);
            PLATE_LEFT(3) = TEX_PICTURE(tex[0], 0);
            PLATE_RIGHT(3) = TEX_PICTURE(tex[1], 0);
        } else if (COURSE.kind == COURSE_SINGLE) {
            chara[0] = gUltimateClimb->fighters[ULTIMATE.course].chara[0][gUltimateClimb->nextRow[0]];
            tex[0] = FACE_TEX(chara[0]);
            PLATE(3) = TEX_PICTURE(tex[0], 0);
        } else {
            if (ULTIMATE_SAVE.goal[ULTIMATE.course] != 0 || gUltimateClimb->nextRow[0] >= gUltimateClimb->floor) {
                chara[0] = gUltimateClimb->fighters[ULTIMATE.course].chara[0][gUltimateClimb->nextRow[0]];
            } else {
                chara[0] = CHARA_NONE;
            }
            tex[0] = FACE_TEX(chara[0]);
            PLATE(3) = TEX_PICTURE(tex[0], 0);
        }
    }
}

void UltimateClimb_GoDown(void) {
    gUltimateClimb->row--;
    gUltimateClimb->nextRow[0] = gUltimateClimb->row + 3;
    gUltimateClimb->nextRow[1] = gUltimateClimb->row + 4;
    Movie_GotoLabel(&gUltimateClimb->movie[MOVIE_TOWER], "fr_down");
    UltimateClimb_SetFaces();
}

/* The middle plate as the one that is turned over. */
void UltimateClimb_CopyPlate(void) {
    gUltimateClimb->rankPicture[1] = PLATE(1);
    gUltimateClimb->rankPicture[2] = PLATE_LEFT(1);
    gUltimateClimb->rankPicture[3] = PLATE_RIGHT(1);
}

/* Loads the large pictures of the opponents, one step in each picture. */
void UltimateClimb_Load(void) {
    s32 i;

    switch (gUltimateClimb->loadState) {
        case LOAD_5:
            gUltimateClimb->loadState = LOAD_AGAIN;
            break;
        case LOAD_AGAIN:
            if (gUltimateClimb->flags & CLIMB_LOAD_AGAIN) {
                gUltimateClimb->flags ^= CLIMB_LOAD_AGAIN;
                gUltimateClimb->flags &= ~CLIMB_LOADS(0);
                gUltimateClimb->flags &= ~CLIMB_LOADS(1);
            }
            gUltimateClimb->loadState = LOAD_START;
            break;
        case LOAD_START: {
            s32 chara[2];

            if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
                chara[0] = FIGHTERS.chara[0][gUltimateClimb->floor];
                chara[1] = FIGHTERS.chara[1][gUltimateClimb->floor];
                gUltimateClimb->flags |= CLIMB_LOADS(0) | CLIMB_LOADS(1);
            } else {
                chara[0] = FIGHTERS.chara[0][gUltimateClimb->floor];
                gUltimateClimb->flags |= CLIMB_LOADS(0);
            }
            for (i = 0; i < 2; i++) {
                if (gUltimateClimb->flags & CLIMB_LOADS(i)) {
                    File_QueueAdd(chara[i] + FILE_PORTRAIT, gUltimateClimb->packed[i], i == 0);
                }
            }
            File_QueueStep(1);
            gUltimateClimb->loadState = LOAD_WAIT;
            break;
        }
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                gUltimateClimb->loadState = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK:
            for (i = 0; i < 2; i++) {
                if (gUltimateClimb->flags & CLIMB_LOADS(i)) {
                    ScreenTex *tex;

                    func_002B24C8(gUltimateClimb->packed[i], gUltimateClimb->portrait[i], 0);
                    tex = (ScreenTex *)gUltimateClimb->portrait[i];
                    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
                    gUltimateClimb->picture[i ? 8 : 11] = TEX_PICTURE(tex, 0);
                    gUltimateClimb->flags |= CLIMB_SHOWN(i);
                } else {
                    gUltimateClimb->picture[i ? 8 : 11] = NULL;
                }
            }
            gUltimateClimb->flags |= CLIMB_LOADED;
            gUltimateClimb->loadState = LOAD_DONE;
            break;
        case LOAD_DONE:
            if (gUltimateClimb->flags & CLIMB_LOAD_AGAIN) {
                gUltimateClimb->loadState = LOAD_AGAIN;
            }
            break;
    }
}

void UltimateClimb_LoadAgain(void) {
    if (gUltimateClimb->flags & CLIMB_LOADED) {
        gUltimateClimb->flags ^= CLIMB_LOADED;
        gUltimateClimb->flags &= ~CLIMB_SHOWN(0);
        gUltimateClimb->flags &= ~CLIMB_SHOWN(1);
    }
    gUltimateClimb->flags |= CLIMB_LOAD_AGAIN;
}

#define LOAD_TEX(part)                                              \
    tex = (ScreenTex *)ARCHIVE_PART(gUltimateClimb->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

#define SET_FLOOR(n)                                           \
    gUltimateClimb->floor = (n);                               \
    gUltimateClimb->row = gUltimateClimb->floor - 1;           \
    gUltimateClimb->nextRow[0] = gUltimateClimb->floor + 2;    \
    gUltimateClimb->nextRow[1] = gUltimateClimb->floor + 3

#define SET_TOP_FLOOR()                              \
    gUltimateClimb->floor = COURSE.battles - 1;      \
    gUltimateClimb->row = gUltimateClimb->floor - 1; \
    gUltimateClimb->nextRow[0] = COURSE.battles + 1; \
    gUltimateClimb->nextRow[1] = COURSE.battles + 2

void UltimateClimb_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    gUltimateClimb = Mem_Alloc(sizeof(UltimateClimb));
    memset(gUltimateClimb, 0, sizeof(UltimateClimb));
    gUltimateClimb->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateClimb->archive = func_002B24C8(gUltimateClimb->file, NULL, 0);
    LOAD_TEX(22);
    gUltimateClimb->back = (PictureTex *)tex;
    gUltimateClimb->course = (UltimateCourse *)(ARCHIVE_PART(gUltimateClimb->archive, 21) + 1);
    gUltimateClimb->fighters = (UltimateFighters *)(ARCHIVE_PART(gUltimateClimb->archive, 30) + 1);
    gUltimateClimb->team = (UltimateTeam *)(ARCHIVE_PART(gUltimateClimb->archive, 35) + 1);
    gUltimateClimb->enemy = (UltimateEnemy *)(ARCHIVE_PART(gUltimateClimb->archive, 36) + 1);
    LOAD_TEX(5);
    gUltimateClimb->picture[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gUltimateClimb->picture[18] = TEX_PICTURE(tex, 0);
    LOAD_TEX(14);
    gUltimateClimb->picture[15] = TEX_PICTURE(tex, 0);
    gUltimateClimb->picture[16] = TEX_PICTURE(tex, 1);
    gUltimateClimb->picture[17] = TEX_PICTURE(tex, 2);
    LOAD_TEX(3);
    gUltimateClimb->picture[14] = TEX_PICTURE(tex, 0);
    LOAD_TEX(4);
    gUltimateClimb->picture[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(2);
    gUltimateClimb->picture[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gUltimateClimb->picture[6] = TEX_PICTURE(tex, 0);
    LOAD_TEX(17);
    gUltimateClimb->picture[12] = TEX_PICTURE(tex, 0);
    gUltimateClimb->picture[13] = TEX_PICTURE(tex, 1);
    LOAD_TEX(26);
    gUltimateClimb->picture[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(27);
    gUltimateClimb->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(16);
    gUltimateClimb->picture[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(28);
    gUltimateClimb->picture[7] = TEX_PICTURE(tex, 0);
    movie = &gUltimateClimb->movie[MOVIE_MAIN];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateClimb->archive, 1), gUltimateClimb->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(9);
    gUltimateClimb->intruderPicture[9] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gUltimateClimb->intruderPicture[5] = TEX_PICTURE(tex, 0);
    gUltimateClimb->intruderPicture[6] = TEX_PICTURE(tex, 1);
    LOAD_TEX(10);
    gUltimateClimb->intruderPicture[0] = TEX_PICTURE(tex, 0);
    gUltimateClimb->intruderPicture[7] = TEX_PICTURE(tex, 1);
    LOAD_TEX(8);
    gUltimateClimb->intruderPicture[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gUltimateClimb->intruderPicture[1] = TEX_PICTURE(tex, 0);
    gUltimateClimb->intruderPicture[2] = TEX_PICTURE(tex, 1);
    gUltimateClimb->intruderPicture[3] = TEX_PICTURE(tex, 2);
    Movie_Open(&gUltimateClimb->movie[MOVIE_INTRUDER], (u8 *)ARCHIVE_PART(gUltimateClimb->archive, 6),
               gUltimateClimb->intruderPicture);
    LOAD_TEX(23);
    gUltimateClimb->cloudPicture[0] = TEX_PICTURE(tex, 0);
    movie = &gUltimateClimb->movie[MOVIE_CLOUD_2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateClimb->archive, 25), gUltimateClimb->cloudPicture);
    Movie_SetRate(movie, 60);
    movie = &gUltimateClimb->movie[MOVIE_CLOUD];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateClimb->archive, 24), gUltimateClimb->cloudPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(34);
    gUltimateClimb->towerPicture[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(33);
    gUltimateClimb->towerPicture[1] = TEX_PICTURE(tex, 0);
    gUltimateClimb->rankTex = tex;
    gUltimateClimb->rankPicture[0] = TEX_PICTURE(tex, 0);
    gUltimateClimb->rankPicture[5] = TEX_PICTURE(tex, 1);
    gUltimateClimb->rankPicture[6] = TEX_PICTURE(tex, 2);
    gUltimateClimb->rankPicture[7] = TEX_PICTURE(tex, 3);
    gUltimateClimb->rankPicture[8] = TEX_PICTURE(tex, 4);
    gUltimateClimb->rankPicture[9] = TEX_PICTURE(tex, 5);
    LOAD_TEX(31);
    gUltimateClimb->towerPicture[14] = TEX_PICTURE(tex, 0);
    gUltimateClimb->rankPicture[4] = TEX_PICTURE(tex, 0);
    movie = &gUltimateClimb->movie[MOVIE_TOWER];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateClimb->archive, 32), gUltimateClimb->towerPicture);
    Movie_SetRate(movie, 60);
    Movie_Open(&gUltimateClimb->movie[MOVIE_RANK], (u8 *)ARCHIVE_PART(gUltimateClimb->archive, 13),
               gUltimateClimb->rankPicture);
    gUltimateClimb->faces = func_002B24C8(ARCHIVE_PART(gUltimateClimb->archive, 20), NULL, 0);
    for (i = 0; i < ULTIMATE_FACES; i++) {
        tex = FACE_TEX(i);
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    }
    gUltimateClimb->names = ARCHIVE_PART(gUltimateClimb->archive, 18);
    gUltimateClimb->forms = ARCHIVE_PART(gUltimateClimb->archive, 19);
    gUltimateClimb->font = (MovieRect *)ARCHIVE_PART(gUltimateClimb->archive, 29);
    gUltimateClimb->item = (Item *)(ARCHIVE_PART(gUltimateClimb->archive, 38) + 1);
    gUltimateClimb->param = (ItemParam *)(ARCHIVE_PART(gUltimateClimb->archive, 37) + 1);
    gUltimateClimb->packed[0] = Mem_Alloc(PACKED_SIZE);
    gUltimateClimb->packed[1] = Mem_Alloc(PACKED_SIZE);
    gUltimateClimb->portrait[0] = Mem_Alloc(PORTRAIT_SIZE);
    gUltimateClimb->portrait[1] = Mem_Alloc(PORTRAIT_SIZE);
    gUltimateClimb->intruderPacked = Mem_Alloc(INTRUDER_PACKED_SIZE);
    gUltimateClimb->intruderPortrait = Mem_Alloc(PORTRAIT_SIZE);
    gUltimateClimb->loadState = LOAD_START;
    if (ULTIMATE_FLOOR != 0) {
        SET_FLOOR(ULTIMATE_FLOOR);
    } else {
        SET_TOP_FLOOR();
    }
    if (ULTIMATE.flags & ULTIMATE_FLAG_10) {
        gUltimateClimb->step = STEP_WON;
        if (!(ULTIMATE.flags & ULTIMATE_FLAG_4)) {
            gUltimateClimb->flags |= CLIMB_WON;
        }
        SET_FLOOR(ULTIMATE_FLOOR);
        UltimateClimb_CheckIntruder();
    } else {
        SET_TOP_FLOOR();
    }
    UltimateClimb_SetFaces();
    if (gUltimateClimb->flags & CLIMB_INTRUDER) {
        File_QueueAdd(ULTIMATE_INTRUDER(COURSE)->file + FILE_INTRUDER, gUltimateClimb->intruderPacked, 1);
        File_QueueStep(1);
        while (!File_QueueStep(0)) {
        }
        func_002B24C8(gUltimateClimb->intruderPacked, gUltimateClimb->intruderPortrait, 0);
        tex = (ScreenTex *)gUltimateClimb->intruderPortrait;
        TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
        gUltimateClimb->intruderPicture[8] = TEX_PICTURE(tex, 0);
    }
    ULTIMATE.flags &= ~ULTIMATE_FLAG_10;
    ULTIMATE.flags &= ~ULTIMATE_FLAG_4;
}

void UltimateClimb_Term(void) {
    s32 i;

    for (i = 0; i < CLIMB_MOVIES; i++) {
        Movie_Close(&gUltimateClimb->movie[i]);
    }
    Mem_Free(gUltimateClimb->faces);
    Mem_Free(gUltimateClimb->intruderPacked);
    Mem_Free(gUltimateClimb->intruderPortrait);
    Mem_Free(gUltimateClimb->packed[0]);
    Mem_Free(gUltimateClimb->packed[1]);
    Mem_Free(gUltimateClimb->portrait[0]);
    Mem_Free(gUltimateClimb->portrait[1]);
    Mem_Free(gUltimateClimb->archive);
    Mem_Free(gUltimateClimb);
}

/* Which look a floor has: the first one has its own, the others change by turns, counted from the top. */
#define FLOOR_CLUT(floor)                                                                \
    (COURSE.battles & 1 ? ((floor) & 1 ? ((floor) ? 0 : 5) : ((floor) == 0 ? 6 : 1)) \
                        : ((floor) & 1 ? ((floor) == 0 ? 6 : 1) : ((floor) ? 0 : 5)))

void UltimateClimb_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 clut;
    s32 i;
    s32 chara;

    Picture_Draw(gUltimateClimb->back, 0, 0x80);
    movie = &gUltimateClimb->movie[MOVIE_MAIN];
    rect.top = 0;
    rect.bottom = 0x80;
    rect.left = 0;
    rect.right = 0x200;
    Movie_FindClip(movie, "mc_effect_1", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateClimb->effect[0], NULL, 18.0f, 0.0f);
    Movie_FindClip(movie, "fr_effect_2", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateClimb->effect[1], NULL, 8.0f, 0.0f);
    for (i = 0; i < 2; i++) {
        if (gUltimateClimb->flags & CLIMB_SHOWN(i)) {
            gUltimateClimb->alpha[i] += 0.075f;
            if (gUltimateClimb->alpha[i] >= 1.0f) {
                gUltimateClimb->alpha[i] = 1.0f;
            }
        } else {
            gUltimateClimb->alpha[i] = 0.0f;
        }
        Movie_FindClip(movie, i ? "mc_tag_chara_r1" : "mc_tag_chara_l1", &ref);
        Movie_SetClipAlpha(movie, &ref, gUltimateClimb->alpha[i]);
    }
    if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
        for (i = 0; i < 2; i++) {
            chara = FIGHTERS.chara[i][gUltimateClimb->floor];
            Movie_FindClip(movie, i ? "mc_name_text_l" : "mc_name_text_t", &ref);
            ScreenText_DrawFit225(movie, &ref, 0, 0, gUltimateClimb->names, chara, 0);
            Movie_FindClip(movie, i ? "mc_form_text_l" : "mc_form_text_t", &ref);
            ScreenText_DrawFit212(movie, &ref, 0, 0, gUltimateClimb->forms, chara, 0);
        }
    } else {
        chara = FIGHTERS.chara[0][gUltimateClimb->floor];
        Movie_FindClip(movie, "mc_name_text_t", &ref);
        ScreenText_DrawFit225(movie, &ref, 0, 0, gUltimateClimb->names, chara, 0);
        Movie_FindClip(movie, "mc_form_text_t", &ref);
        ScreenText_DrawFit212(movie, &ref, 0, 0, gUltimateClimb->forms, chara, 0);
    }
    Movie_FindClip(movie, "mc_chara_effect_turn", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_Y);
    rect.top = ULTIMATE.course % 8 % 4 * 64;
    rect.bottom = rect.top + 64;
    rect.left = ULTIMATE.course % 8 / 4 * 256;
    rect.right = rect.left + 256;
    Movie_FindClip(movie, "mc_couse_name", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipClut(movie, &ref, ULTIMATE.course / 8);
    {
        char name[32];
        MovieRef number[7];
        u8 digit[8];

        for (i = 0; i < 7; i++) {
            sprintf(name, "mc_score_number%d", 7 - i);
            Movie_FindClip(movie, name, &number[i]);
        }
        Digits_Set(digit, ULTIMATE.score * 100, 7);
        Digits_Draw(movie, number, 0, 0, gUltimateClimb->font, digit);
    }
    if (COURSE.kind == COURSE_SINGLE) {
        rect.top = 0x20;
        rect.bottom = 0x40;
        rect.left = 0x100;
        rect.right = 0x200;
    } else {
        rect.top = (COURSE.battles - gUltimateClimb->floor - 1) * 32;
        rect.bottom = rect.top + 32;
        rect.left = 0;
        rect.right = 0x100;
    }
    Movie_FindClip(movie, "mc_battle_n", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = 0;
    rect.bottom = 0x80;
    rect.left = COURSE.kind == COURSE_PAIR ? 0x80 : 0;
    rect.right = rect.left + 0x80;
    Movie_FindClip(movie, "mc_battle_number0", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (COURSE.kind == COURSE_SINGLE) {
        rect.top = 0x80;
        rect.bottom = 0x100;
        rect.left = 0;
        rect.right = 0x80;
    } else if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
        rect.top = 0;
        rect.bottom = 0x80;
        rect.left = 0x80;
        rect.right = 0x100;
    } else {
        rect.top = 0;
        rect.bottom = 0x80;
        rect.left = 0;
        rect.right = 0x80;
    }
    Movie_FindClip(movie, "mc_battle_number1", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = 0;
    rect.bottom = 0x100;
    rect.left = 0;
    rect.right = 0x200;
    for (i = 0; i < 2; i++) {
        UltimateClimb *climb = gUltimateClimb;

        movie = &climb->movie[MOVIE_CLOUD];
        if (i) {
            movie = &climb->movie[MOVIE_CLOUD_2];
        }
        Movie_FindClip(movie, i ? "mc_cloud_1" : "mc_cloud_2", &ref);
        Movie_SetClipClut(movie, &ref, i ^ 1);
        Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateClimb->cloud[i], NULL, i ? -0.5f : -0.2f, 0.0f);
    }
    movie = &gUltimateClimb->movie[MOVIE_TOWER];
    for (i = 0; i < ROWS; i++) {
        char name[32];

        sprintf(name, "mc_tower_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gUltimateClimb->row + i < COURSE.battles) {
            if (gUltimateClimb->row + i == ROW_NOBODY) {
                Movie_SetClipClut(movie, &ref, 2);
            } else {
                clut = FLOOR_CLUT(gUltimateClimb->row + i);
                Movie_SetClipClut(movie, &ref, clut);
            }
        } else if (gUltimateClimb->row + i == COURSE.battles + 1) {
            Movie_SetClipClut(movie, &ref, 3);
        } else {
            Movie_SetClipClut(movie, &ref, 4);
        }
    }
    for (i = 0; i < 2; i++) {
        if (gUltimateClimb->nextRow[i] == COURSE.battles + 1) {
            clut = 3;
        } else if (gUltimateClimb->nextRow[i] == COURSE.battles) {
            clut = 4;
        } else if (gUltimateClimb->nextRow[i] == ROW_NOBODY) {
            clut = 2;
        } else {
            clut = FLOOR_CLUT(gUltimateClimb->nextRow[i]);
        }
        Movie_FindClip(movie, i ? "mc_tower_5" : "mc_tower_4", &ref);
        Movie_SetClipClut(movie, &ref, clut);
    }
    for (i = 0; i < ROWS; i++) {
        char name[32];

        sprintf(name, "mc_charaplate_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gUltimateClimb->row + i < COURSE.battles) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            if (gUltimateClimb->row + i == ROW_NOBODY) {
                Movie_SetClipClut(movie, &ref, 8);
            } else if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
                Movie_SetClipClut(movie, &ref, 6);
            } else {
                Movie_SetClipClut(movie, &ref, 7);
            }
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    Movie_FindClip(movie, "mc_charaplate_4", &ref);
    if (gUltimateClimb->nextRow[0] < COURSE.battles) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        if (gUltimateClimb->nextRow[0] == ROW_NOBODY) {
            Movie_SetClipClut(movie, &ref, 8);
        } else if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
            Movie_SetClipClut(movie, &ref, 6);
        } else {
            Movie_SetClipClut(movie, &ref, 7);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < ROWS; i++) {
        char name[32];

        sprintf(name, "mc_rank_number%d2", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gUltimateClimb->row + i < COURSE.battles) {
            if (gUltimateClimb->row + i == ROW_NOBODY) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                rect.top = (gUltimateClimb->row + i + 1) / 5 * 32;
                rect.bottom = rect.top + 32;
                rect.left = (gUltimateClimb->row + i + 1) % 5 * 16;
                rect.right = rect.left + 16;
                Movie_SetClipRect(movie, &ref, &rect);
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    Movie_FindClip(movie, "mc_rank_number42", &ref);
    if (gUltimateClimb->nextRow[0] < COURSE.battles) {
        if (gUltimateClimb->nextRow[0] == ROW_NOBODY) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            rect.top = (gUltimateClimb->nextRow[0] + 1) / 5 * 32;
            rect.bottom = rect.top + 32;
            rect.left = (gUltimateClimb->nextRow[0] + 1) % 5 * 16;
            rect.right = rect.left + 16;
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    movie = &gUltimateClimb->movie[MOVIE_RANK];
    Movie_SetPos(movie, 0x30, 0xA0);
    rect.top = (gUltimateClimb->row + 2) / 5 * 32;
    rect.bottom = rect.top + 32;
    rect.left = (gUltimateClimb->row + 2) % 5 * 16;
    rect.right = rect.left + 16;
    Movie_FindClip(movie, "mc_rank_number", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    for (i = 0; i < CLIMB_MOVIES; i++) {
        if (i != MOVIE_INTRUDER) {
            Movie_Draw(&gUltimateClimb->movie[i]);
        }
    }
}

/* The one who comes in between, in front of everything. */
void UltimateClimb_DrawIntruder(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 name;

    if (Movie_GetFlags(&gUltimateClimb->movie[MOVIE_INTRUDER]) & MOVIE_ON) {
        movie = &gUltimateClimb->movie[MOVIE_INTRUDER];
        rect.top = 0;
        rect.bottom = 0x80;
        rect.left = 0;
        rect.right = 0x200;
        Movie_FindClip(movie, "mc_effect_1", &ref);
        Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateClimb->intruderEffect[0], NULL, 18.0f, 0.0f);
        Movie_FindClip(movie, "fr_effect_2", &ref);
        Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateClimb->intruderEffect[1], NULL, 8.0f, 0.0f);
        Movie_FindClip(movie, "mc_name", &ref);
        if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {
            name = ULTIMATE_INTRUDER(COURSE)->name[0];
            ScreenText_Draw(movie, &ref, 0, 0, gUltimateClimb->names, name + 1, 1);
            name = ULTIMATE_INTRUDER(COURSE)->name[1];
            ScreenText_Draw(movie, &ref, 0, 24, gUltimateClimb->names, name + 1, 1);
        } else {
            name = ULTIMATE_INTRUDER(COURSE)->name[0];
            ScreenText_Draw(movie, &ref, 0, 12, gUltimateClimb->names, name + 1, 1);
        }
        Movie_Draw(&gUltimateClimb->movie[MOVIE_INTRUDER]);
        Text_Draw();
    }
}

void UltimateClimb_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gUltimateClimb->movie[MOVIE_MAIN])) {
        return;
    }
    if (gPad[0].pressed & PAD_CROSS) {
        gUltimateClimb->step = STEP_FIGHT;
        Sound_Play(2, 9, 0x40, 0x40, 1);
    }
}

void UltimateClimb_Step(void) {
    s32 i;

    for (i = 0; i < CLIMB_MOVIES; i++) {
        Movie_Step(&gUltimateClimb->movie[i]);
    }
    if (Movie_GetFlags(&gUltimateClimb->movie[MOVIE_INTRUDER]) & MOVIE_ON) {
        if (Movie_GetFlags(&gUltimateClimb->movie[MOVIE_INTRUDER]) & MOVIE_SOUND) {
            Sound_Play(2, 2, 0x20, 0x20, 1);
        }
    }
}

#define HAS_ENDED(n) (Movie_GetFlags(&gUltimateClimb->movie[n]) & MOVIE_END)

/* Leaves the screen after a moment. */
#define LEAVE()                            \
    gUltimateClimb->flags |= CLIMB_CHOSEN; \
    gUltimateClimb->flags |= CLIMB_LEAVE;  \
    gUltimateClimb->wait = LEAVE_WAIT

/* Waits for a while or for a button. */
#define WAIT_FOR_BUTTON(n, label)                               \
    if (gPad[0].pressed & PAD_CROSS) {                          \
        gUltimateClimb->time = 0;                               \
        PLAY_SE(SE_OK);                                         \
    }                                                           \
    if (gUltimateClimb->time-- == 0) {                          \
        Movie_GotoLabel(&gUltimateClimb->movie[n], label);      \
        gUltimateClimb->step++;                                 \
    }

#define SET_BACK_OF_PLATE()                                                   \
    if (COURSE.kind == COURSE_PAIR || COURSE.kind == COURSE_4) {              \
        gUltimateClimb->rankPicture[0] = TEX_PICTURE(gUltimateClimb->rankTex, 6); \
    } else {                                                                  \
        gUltimateClimb->rankPicture[0] = TEX_PICTURE(gUltimateClimb->rankTex, 7); \
    }

/* What happens between two fights, one step after the other. */
void UltimateClimb_Play(s32 *isOn) {
    if (gUltimateClimb->step == STEP_CONTROL) {
        return;
    }
    switch (gUltimateClimb->step) {
        case STEP_FIGHT:
            Movie_GotoLabel(&gUltimateClimb->movie[MOVIE_MAIN], "fr_vs_in");
            gUltimateClimb->step++;
            if (gUltimateClimb->floor == 0) {
                ULTIMATE.flags |= ULTIMATE_FLAG_10000;
                PLAY_LINE(NULL, 0x1A);
            } else if (gUltimateClimb->floor == 1) {
                PLAY_LINE(NULL, 0x19);
            } else if (gUltimateClimb->floor == COURSE.battles - 1) {
                PLAY_LINE(NULL, 0x14);
            } else {
                srand((s32)func_00339410());
                switch (rand() % 3) {
                    case 0:
                        PLAY_LINE(NULL, 0x15);
                        break;
                    case 1:
                        PLAY_LINE(NULL, 0x17);
                        break;
                    case 2:
                        PLAY_LINE(NULL, 0x18);
                        break;
                }
            }
        case STEP_FIGHT + 1:
            if (HAS_ENDED(MOVIE_MAIN)) {
                gUltimateClimb->time = SHOW_TIME;
                gUltimateClimb->step++;
            }
            break;
        case STEP_FIGHT + 2:
            WAIT_FOR_BUTTON(MOVIE_MAIN, "fr_out");
            break;
        case STEP_FIGHT + 3:
            if (HAS_ENDED(MOVIE_MAIN)) {
                LEAVE();
                gUltimateClimb->step = STEP_CONTROL;
                gUltimateClimb->fight = ULTIMATE.stage;
            }
            break;
        case STEP_WON:
            Movie_GotoLabel(&gUltimateClimb->movie[MOVIE_MAIN], "fr_win_in");
            gUltimateClimb->step++;
        case STEP_WON + 1:
            if (HAS_ENDED(MOVIE_MAIN)) {
                Sound_Play(2, 3, 0x40, 0x40, 1);
                gUltimateClimb->time = SHOW_TIME;
                gUltimateClimb->step++;
            }
            break;
        case STEP_WON + 2:
            WAIT_FOR_BUTTON(MOVIE_MAIN, "fr_win_out");
            break;
        case STEP_WON + 3:
            if (HAS_ENDED(MOVIE_MAIN)) {
                Movie_Reset(&gUltimateClimb->movie[MOVIE_MAIN]);
                Sound_Play(2, 1, 0x40, 0x40, 1);
                gUltimateClimb->step++;
            }
            break;
        case STEP_WON + 4:
            if (Movie_TakesPad(&gUltimateClimb->movie[MOVIE_MAIN])) {
                gUltimateClimb->step = STEP_CONTROL;
                if (COURSE.kind == COURSE_SINGLE) {
                    gUltimateClimb->step = STEP_ALL_DOWN;
                } else if (gUltimateClimb->floor == 0) {
                    if (gUltimateClimb->flags & CLIMB_INTRUDER) {
                        gUltimateClimb->step = STEP_INTRUDER;
                    } else {
                        if (gUltimateClimb->flags & CLIMB_WON) {
                            LEAVE();
                            *isOn = 0;
                        }
                        gUltimateClimb->step = STEP_CONTROL;
                    }
                } else {
                    if (gUltimateClimb->flags & CLIMB_WON) {
                        gUltimateClimb->step = STEP_DOWN;
                    } else {
                        gUltimateClimb->step = STEP_CONTROL;
                    }
                }
            }
            break;
        case STEP_TURN:
            UltimateClimb_CopyPlate();
            Movie_SetRate(&gUltimateClimb->movie[MOVIE_RANK], 60);
            Movie_Reset(&gUltimateClimb->movie[MOVIE_RANK]);
            Sound_Play(2, 0, 0x40, 0x40, 1);
            SET_BACK_OF_PLATE();
            gUltimateClimb->step++;
        case STEP_TURN + 1:
            if (HAS_ENDED(MOVIE_RANK)) {
                gUltimateClimb->rankPicture[0] = TEX_PICTURE(gUltimateClimb->rankTex, 0);
                gUltimateClimb->step++;
            }
            break;
        case STEP_TURN + 2:
            if (HAS_ENDED(MOVIE_RANK)) {
                gUltimateClimb->floor--;
                UltimateClimb_LoadAgain();
                UltimateClimb_SetFaces();
                UltimateClimb_CopyPlate();
                gUltimateClimb->step++;
            }
            break;
        case STEP_TURN + 3:
            if (HAS_ENDED(MOVIE_RANK)) {
                SET_BACK_OF_PLATE();
                gUltimateClimb->step++;
            }
            break;
        case STEP_TURN + 4:
            if (HAS_ENDED(MOVIE_RANK)) {
                Movie_Reset(&gUltimateClimb->movie[MOVIE_RANK]);
                Movie_Pause(&gUltimateClimb->movie[MOVIE_RANK]);
                if (gUltimateClimb->flags & CLIMB_INTRUDER) {
                    gUltimateClimb->step = STEP_INTRUDER;
                } else {
                    gUltimateClimb->step = STEP_CONTROL;
                }
            }
            break;
        case STEP_INTRUDER:
            gUltimateClimb->fight = COURSE.stage;
            ULTIMATE.flags |= ULTIMATE_FLAG_4;
            ULTIMATE.flags |= ULTIMATE_FLAG_INTRUDED;
            Movie_SetRate(&gUltimateClimb->movie[MOVIE_INTRUDER], 60);
            Movie_Reset(&gUltimateClimb->movie[MOVIE_INTRUDER]);
            gUltimateClimb->step++;
            PLAY_LINE(NULL, 0x1C);
        case STEP_INTRUDER + 1:
            if (HAS_ENDED(MOVIE_INTRUDER)) {
                gUltimateClimb->time = SHOW_TIME;
                gUltimateClimb->step++;
            }
            break;
        case STEP_INTRUDER + 2:
            WAIT_FOR_BUTTON(MOVIE_INTRUDER, "fr_intrude_out");
            break;
        case STEP_INTRUDER + 3:
            if (HAS_ENDED(MOVIE_INTRUDER)) {
                LEAVE();
                gUltimateClimb->step = STEP_CONTROL;
            }
            break;
        case STEP_DOWN:
            UltimateClimb_GoDown();
            gUltimateClimb->step++;
        case STEP_DOWN + 1:
            if (HAS_ENDED(MOVIE_TOWER)) {
                if (ULTIMATE_SAVE.goal[ULTIMATE.course] != 0) {
                    gUltimateClimb->floor--;
                    UltimateClimb_LoadAgain();
                    if (ULTIMATE.stage != 0) {
                        ULTIMATE.stage--;
                    }
                    if (gUltimateClimb->flags & CLIMB_INTRUDER) {
                        gUltimateClimb->step = STEP_INTRUDER;
                    } else {
                        gUltimateClimb->step = STEP_CONTROL;
                    }
                } else {
                    gUltimateClimb->step = STEP_TURN;
                    if (ULTIMATE.stage != 0) {
                        ULTIMATE.stage--;
                    }
                }
            }
            break;
        case STEP_ALL_DOWN:
            gUltimateClimb->left = COURSE.battles - 1;
            UltimateClimb_GoDown();
            gUltimateClimb->step++;
        case STEP_ALL_DOWN + 1:
            if (HAS_ENDED(MOVIE_TOWER)) {
                gUltimateClimb->left--;
                if (gUltimateClimb->left != 0) {
                    UltimateClimb_GoDown();
                    Movie_StepBy(&gUltimateClimb->movie[MOVIE_TOWER], 1);
                } else {
                    LEAVE();
                    *isOn = 0;
                    gUltimateClimb->step = STEP_CONTROL;
                }
                gUltimateClimb->floor--;
                UltimateClimb_LoadAgain();
            }
            break;
        case STEP_251:
            break;
        case STEP_301:
            break;
    }
}

/* Returns 1 if a fight begins. */
s32 UltimateClimb_Run(s32 part) {
    s32 isOn = 1;

    UltimateClimb_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        UltimateClimb_Load();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        UltimateClimb_Play(&isOn);
        UltimateClimb_Step();
        UltimateClimb_Draw();
        Text_Draw();
        UltimateClimb_DrawIntruder();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gUltimateClimb->isReady &&
            Movie_TakesPad(&gUltimateClimb->movie[MOVIE_MAIN])) {
            gUltimateClimb->isReady = 1;
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            if (gUltimateClimb->loadState != LOAD_DONE) {
                continue;
            }
            break;
        } else if (gUltimateClimb->flags & CLIMB_LEAVE) {
            if (gUltimateClimb->loadState == LOAD_DONE) {
                if (gUltimateClimb->wait-- == 0) {
                    ScreenFade_Out(0, 0, 0);
                    ULTIMATE_FLOOR = gUltimateClimb->floor;
                }
            }
        } else if (gUltimateClimb->step == STEP_CONTROL) {
            UltimateClimb_Control(&isOn);
        }
    }
    if (isOn) {
        ULTIMATE_SET_BATTLE(gUltimateClimb, gUltimateClimb->fight);
        ULTIMATE.exp = gUltimateClimb->exp;
    }
    UltimateClimb_Term();
    VifList_Reset();
    return isOn;
}
