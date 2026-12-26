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

/* DuelGame.mode, after the names of their pictures in the menu; the menu's last entry are the settings. */
#define DUEL_1P_VS_COM 0
#define DUEL_1P_VS_2P 1
#define DUEL_COM_VS_COM 2
#define DUEL_MODES 3

/* DuelGame.kind */
#define DUEL_SINGLE 0
#define DUEL_TAG 1
#define DUEL_TEAM 2
#define DUEL_KINDS 3

#define DUEL_SIDES 2
#define DUEL_MEMBERS 5

/* What the screens tell each other: GameWork once more. */
typedef struct {
    u8 unk0[0x390];
    s32 idx[DUEL_SIDES][DUEL_MEMBERS];   /* the characters' places in the list */
    s32 type[DUEL_SIDES][DUEL_MEMBERS];  /* 0x3B8 */
    s32 chara[DUEL_SIDES][DUEL_MEMBERS]; /* 0x3E0 */
    s32 form[DUEL_SIDES][DUEL_MEMBERS];  /* 0x408 */
    s32 color[DUEL_SIDES][DUEL_MEMBERS]; /* 0x430 */
    s32 mode;                            /* 0x458 */
    s32 stage; /* place in the list of the stages */
    s32 bgm;   /* 0x460: 0: any */
    s32 kind;
    s32 option[DUEL_SIDES][2]; /* 0x468: from both players' save data */
} DuelGame;

typedef struct {
    u8 unk0[0x810];
    s32 level; /* guess: how strong the other side is */
    s32 unk814[DUEL_SIDES];
} DuelSave;

#define DUEL ((DuelGame *)gGameWork)
#define DUEL_SAVE ((DuelSave *)gSaveData)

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
