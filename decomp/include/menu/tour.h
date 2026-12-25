#ifndef MENU_TOUR_H
#define MENU_TOUR_H

#include "game/game_work.h"
#include "screen/screen_list.h"

/*
 * The world tournament: its menu (tour_menu.c), the choice of the characters (tour_chara.c), the table of the matches
 * (tour_bracket.c) and the result (tour_result.c); tour.c runs them. One original file.
 */

/* Which tournament, after the names of their pictures in the menu. */
#define TOUR_TENKAICHI 0
#define TOUR_CELL 1          /* the Cell Games: a fighter keeps his health from match to match */
#define TOUR_DAI_TENKAICHI 2 /* the great one */

#define TOUR_ENTRANTS 16
#define TOUR_PAIRS 15
#define TOUR_SLOTS 7 /* items of a fighter */

/* A fighter who takes part. */
typedef struct {
    u16 flags;
    u16 chara;
    u16 listIdx; /* in the list of the characters */
    u16 player;  /* its number, for the picture of the frame */
    u16 place;   /* in the table */
    u16 item[TOUR_SLOTS]; /* 0xA */
    u16 color;            /* 0x18 */
    u16 unk1A;
    f32 health; /* 0x1C: per cent that are left (guess) */
} TourEntrant; /* 0x20 */

/* TourEntrant.flags */
#define ENTRANT_PLAYER 1
#define ENTRANT_OUT 2
#define ENTRANT_4 4
#define ENTRANT_8 8
#define ENTRANT_OWN 0x10    /* one that the player has set up (guess) */
#define ENTRANT_ITEMS 0x20  /* carries items */

/* A match of the table. */
typedef struct {
    u16 flags;
    u16 entrant[2];
    u16 next; /* the match that the winner goes on to */
    u16 place;   /* the winner's, a number of TourPlace */
    u16 vsMove;  /* 0xA: which movement the two make before the match */
    u16 scroll;  /* how far the table is moved, for TourTable_GetScroll */
    u16 winMove; /* 0xE: which one the winner makes */
} TourPair; /* 0x10 */

/* TourPair.flags */
#define PAIR_ROUND_END 2 /* the last one of its round */
#define PAIR_TO_FIRST 4  /* the winner's place in the next match */
#define PAIR_TO_SECOND 8
#define PAIR_FINAL 0x10

typedef struct {
    TourEntrant entrant[TOUR_ENTRANTS];
} TourEntrants;

typedef struct {
    TourPair pair[TOUR_PAIRS];
} TourPairs;

typedef struct {
    s32 level; /* 0 to 3 */
    s32 players;
    s32 round; /* these are kept over a battle */
    s32 match;
    TourEntrants entrants; /* 0x10 */
    TourPairs pairs;       /* 0x210 */
} TourState; /* 0x300 */

/* What the screens tell each other, in gGameWork->unk88. */
typedef struct {
    s32 flags;
    s32 kind; /* TOUR_... */
    TourState state;
} TourWork; /* 0x308 */

/* GameWork once more. */
typedef struct {
    u8 unk0[0x88];
    TourWork tour;
} TourGame;

#define TOUR (&((TourGame *)gGameWork)->tour)
#define TOUR_STATE ((TourGame *)gGameWork)->tour.state

/* TourWork.flags */
#define TOUR_WON 2    /* guess */
#define TOUR_SECOND 4 /* guess */

/* What the computer's fighters are like in each round, for one level. */
typedef struct {
    s32 cpu[5];
    s32 item[5][TOUR_SLOTS];
} TourEnemy; /* 0xA0 */

/* GameWork.flags: between two matches. */
#define GAME_FLAG_TOUR 0x10
#define GAME_FLAG_TOUR_20 0x20

/* Values of game's unk1C are MENU_MODE_TOUR and the three behind it. */
#define TOUR_MODE_MENU 0x18
#define TOUR_MODE_CHARA 0x19
#define TOUR_MODE_BRACKET 0x1A
#define TOUR_MODE_RESULT 0x1B

/* What the save data keeps about the tournaments. */
typedef struct {
    s32 won; /* bits: tournament * 4 + level */
    u16 firsts[3];
    u16 seconds[3];
    u32 zeni[3]; /* 0x10: won in each tournament */
    s16 rank;    /* 0x1C: items got for points */
    s16 points;
    u8 unk20[0x1E0];
} SaveTour; /* 0x200 */

#define SAVE_TOUR ((SaveTourData *)gSaveData)->tour

/* The save data once more. */
typedef struct {
    u8 unk0[0x408];
    SaveTour tour;
} SaveTourData;

s32 Tour_Run(void);
s32 TourMenu_Run(s32 part);
s32 TourChara_Run(s32 part);
s32 TourBracket_Run(s32 part);
s32 TourResult_Run(s32 part);

#endif
