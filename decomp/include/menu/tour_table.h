#ifndef MENU_TOUR_TABLE_H
#define MENU_TOUR_TABLE_H

#include "gfx/movie.h"
#include "menu/tour.h"
#include "screen/screen_list.h"

/*
 * The parts of the tournament's table that tour_bracket.c calls (tour_table.c). The struct is the one of gTourBracket
 * there.
 */

#define ANIMS 8

/* Where a fighter stands in the table. */
typedef struct {
    s32 unk0;
    s32 x;
    s32 y;
} TourPlace; /* 0xC */

/* TourPair of tour.h; what stands in unkA there are three fields. */
typedef struct {
    u16 flags;
    u16 entrant[2];
    u16 next;
    u16 place;    /* the winner's, a number of TourPlace */
    u16 vsMove;   /* 0xA: which movement the two make before the match */
    u16 scroll;   /* how far the table is moved, for TourTable_GetScroll */
    u16 winMove;  /* 0xE: which one the winner makes */
} TourMatch; /* 0x10 */

typedef struct {
    TourMatch pair[TOUR_PAIRS];
} TourMatches;

typedef struct {
    void *file;
    u32 *archive;
    void *unk8; /* the big pictures of the two fighters, packed and unpacked */
    void *unkC;
    void *unk10;
    void *unk14;
    u32 *portraits; /* 0x18: a file with pictures for each character */
    u32 *voiceTexts;
    u32 *texts; /* 0x20: what the first speaker says */
    u32 *names;
    u32 *forms;
    u32 *texts2; /* 0x2C: what the second one says */
    Movie movie[ANIMS]; /* 0x30 */
    ScreenTex *back[3]; /* 0x170: the pictures behind everything, only the first is drawn */
    MoviePic *guidePic[11]; /* 0x17C: the pictures of the movies */
    MoviePic *pic4[2];      /* 0x1A8 */
    MoviePic *tablePic[24]; /* 0x1B0 */
    MoviePic *vsPic[6];     /* 0x210 */
    MoviePic *winPic[6];    /* 0x228 */
    MoviePic *titlePic[1];  /* 0x240 */
    MoviePic *namePic[17];  /* 0x244 */
    MoviePic *resultPic[13]; /* 0x288 */
    s32 flags; /* 0x2BC */
    s32 line; /* 0x2C0: the text that is shown, or -1 */
    s32 unk2C4;
    s32 winner; /* 0x2C8: 0 or 1 */
    s32 speaker; /* 0x2CC: of two, for the great tournament */
    s32 srcNum; /* 0x2D0 */
    CharaEntry *src;
    CharaEntry *unk2D8;
    s32 num;                    /* 0x2DC */
    CharaEntry entry[LIST_MAX]; /* 0x2E0 */
    CharaEntry unk1AF0[LIST_MAX];
    s32 placeNum;
    TourPlace *place; /* 0x3304 */
    s32 time; /* 0x3308 */
    s32 isGreeted;
    s32 text;     /* 0x3310: the step of the talk, 0: no one speaks */
    s32 loadStep; /* 0x3314 */
    s32 rounds;
    s32 entrantNum;
    s32 round; /* 0x3320 */
    s32 match;
    s32 scrollMin;
    s32 scrollStep;
    f32 scroll; /* 0x3330 */
    s32 eye;
    s32 mouth;
    TourEntrants entrants; /* 0x333C */
    TourMatches pairs;     /* 0x353C */
    Item *item;            /* 0x362C */
    ItemParam *param;
    TourEnemy *enemy;
    SaveData *save[2];
} TourBracket; /* 0x3640 */

/* TourBracket.flags */
#define BRACKET_LEAVE 2
#define BRACKET_READY 4 /* takes the buttons */
#define BRACKET_NO_TEXT 8 /* the window of the talk is empty */
#define BRACKET_10 0x10
#define BRACKET_RESULT 0x20
#define BRACKET_40 0x40
#define BRACKET_OVER 0x80
#define BRACKET_100 0x100
#define BRACKET_LOADED 0x200 /* the pictures of the two fighters */
#define BRACKET_SCROLL 0x400
#define BRACKET_WON 0x800
#define BRACKET_SECOND 0x1000
#define BRACKET_LOST 0x2000
#define BRACKET_4000 0x4000
#define BRACKET_BOTH 0x8000 /* the next match: two players, a player on the left, on the right */
#define BRACKET_LEFT 0x10000
#define BRACKET_RIGHT 0x20000

/* The movies */
#define ANIM_TABLE 0
#define ANIM_VS 1  /* the two fighters of the next match move */
#define ANIM_WIN 2 /* the winner moves on */
#define ANIM_TITLE 3
#define ANIM_4 4
#define ANIM_GUIDE 5  /* the speaker, the text, the buttons */
#define ANIM_NAMES 6  /* before a match */
#define ANIM_RESULT 7 /* after it */

void TourTalk_Tenkaichi(TourBracket *work);
void TourTalk_Cell(TourBracket *work);
void TourTalk_DaiTenkaichi(TourBracket *work);
void TourTable_Draw(TourBracket *work);
void TourTable_Load(TourBracket *work);
void TourTable_SetPairs(TourBracket *work);
void TourTable_ChooseEntrants(TourBracket *work);
void TourTable_Shuffle(TourBracket *work);
void TourTable_SetPortraits(TourBracket *work);
void TourTable_DecideOthers(TourBracket *work);
void TourTable_Next(TourBracket *work);
void TourTable_DecideLast(TourBracket *work);
void TourTable_TakeResult(TourBracket *work);
void TourTable_ShowVs(TourBracket *work);
void TourTable_ShowWin(TourBracket *work);
void TourTable_StepLoad(TourBracket *work);
void TourTable_LoadPair(TourBracket *work);
s32 TourTable_IsFinal(TourBracket *work);
s32 TourTable_IsSemifinal(TourBracket *work);

#endif
