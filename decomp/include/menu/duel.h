#ifndef MENU_DUEL_H
#define MENU_DUEL_H

#include "menu/guide.h"

/*
 * The duel: a menu (duel_menu.c), the choice of the characters in three kinds, the choice of the stage
 * (stage_select.c) and the settings of the battle. duel.c runs them. One original file.
 */

/* Values of game's unk1C. */
#define DUEL_STEP_MENU 0x1E
#define DUEL_STEP_SINGLE 0x1F /* one character for each player */
#define DUEL_STEP_TAG 0x20    /* two */
#define DUEL_STEP_TEAM 0x21   /* up to five */
#define DUEL_STEP_STAGE 0x22
#define DUEL_STEP_SETTING 0x23

/* DuelWork.mode, after the names of their pictures in the menu; the menu's last entry are the settings. */
#define DUEL_1P_VS_COM 0
#define DUEL_1P_VS_2P 1
#define DUEL_COM_VS_COM 2
#define DUEL_MODES 3

/* DuelWork.kind */
#define DUEL_SINGLE 0
#define DUEL_TAG 1
#define DUEL_TEAM 2
#define DUEL_KINDS 3

/* What the screens tell each other: GameWork once more. */
typedef struct {
    u8 unk0[0x458];
    s32 mode;
    s32 stage; /* 0x45C: place in the list of the stages */
    s32 bgm;   /* 0: any */
    s32 kind;
} DuelWork;

#define DUEL ((DuelWork *)gGameWork)

/* gGameWork->flags: the second player's save data is read from the other memory card (guess), and it is there. */
#define GAME_FLAG_CARD 0x1000
#define GAME_FLAG_CARD_DONE 0x2000

/* Each returns 0 if the player goes back. */
s32 DuelMenu_Run(s32 part);
s32 TagSelect_Run(s32 part);
s32 StageSelect_Run(s32 part);
s32 SingleSelect_Run(s32 part); /* one character */
s32 DuelChara_Run(s32 part); /* up to five */
s32 DuelRule_Run(s32 part);  /* the settings */

#endif
