#ifndef MENU_PASS_SCREEN_H
#define MENU_PASS_SCREEN_H

#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/text.h"
#include "menu/menu_files.h"
#include "screen/screen_list.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/mc.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/*
 * The part of the menu for passwords: a menu (pass_menu.c), the entry of a password (pass_input.c) and the list of the
 * characters that came from passwords (pass_list.c). One original file.
 */

/* Values of game's unk1C. */
#define PASS_KIND_MENU MENU_MODE_DATA
#define PASS_KIND_INPUT 0x27
#define PASS_KIND_LIST 0x28

/* Inside game's unk4B4: what the three screens tell each other. */
#define PASS_FLAGS (*(s32 *)&gGameWork->unk4B4[0])
#define PASS_CURSOR (*(s32 *)&gGameWork->unk4B4[4]) /* the menu's line */
#define PASS_GUIDE_2 1 /* the other person speaks */

/* The characters from passwords are the last ten of the save data. */
#define PASS_CHARA_FIRST 74
#define PASS_CHARAS 10
#define PASS_LINES 3 /* of the list on the screen */
#define PASS_CHARA(idx) gSaveData->chara[PASS_CHARA_FIRST + (idx)]

#define PASS_BGM 0x3E2D
#define PASS_VOICE 0x33E9
#define PASS_VOICE_2 0x3802

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_SAVED 6
#define SE_NO 7
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

/* "DBZ-BUDOKAI-TENKAICHI2" in the wide letters of Shift JIS. */
#define SAVE_TITLE                                                                               \
    "\202c\202a\202y\201|\202a\202t\202c\202n\202j\202`\202h\201|\202s\202d\202m\202j\202`\202h" \
    "\202b\202g\202h\202Q"
#define SAVE_TITLE_BREAK 24
#define SAVE_SIZE 0x4000
#define SAVE_ICON_SIZE 0xD74E
#define SAVE_CLUSTERS 75 /* what a new save needs */

/* What saving is doing. */
#define SAVE_OVER 0
#define SAVE_NO_CARD 4
#define SAVE_NO_SPACE 5
#define SAVE_STATE_6 6
#define SAVE_FIND 7
#define SAVE_CLOSE 8
#define SAVE_CLOSING 9
#define SAVE_ASK 10
#define SAVE_CHECK 11
#define SAVE_ASK_OVERWRITE 12
#define SAVE_CREATE 13
#define SAVE_WRITE 14
#define SAVE_WRITTEN 15
#define SAVE_FAILED 16
#define SAVE_ASK_FORMAT 17
#define SAVE_FORMAT 18
#define SAVE_FORMATTED 19
#define SAVE_NOT_FORMATTED 20
#define SAVE_CHANGED 21 /* another card */
#define SAVE_ASK_LEAVE 22
#define SAVE_NEEDED 23
#define SAVE_ASK_REPAIR 24 /* guess */

#define SAVE_WAIT 120
#define SAVE_WAIT_ERROR 180
#define SAVE_WAIT_ANSWER 12

#define CARD_PS2 2

extern s32 gFileLoadStep; /* a file of the character screen */

char *strcpy(char *dst, const char *src);
s32 func_00325B74(const char *a, const char *b); /* strcmp */
s32 sprintf(char *dst, const char *format, ...); /* sprintf */
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenVoice_Stop(void);
void ScreenEye_Update(Movie *anim, MovieRef *part, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *anim, MovieRef *part, s32 *frame, s32 first);
void ScreenMouth_Reset(Movie *anim, MovieRef *part, s32 first);
void ScreenText_DrawLines(Movie *anim, MovieRef *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
s32 Voice_GetStat(void);
void Voice_FadeOut(void);
void SaveChara_Clear(SaveChara *chara);
void SaveData_AddZeni(s32 zeni);

/* Is the place of the save data taken? */
static inline u16 SaveChara_IsUsed(SaveChara *chara) {
    return chara->flags & 1;
}

s32 PassInput_Run(s32 part);
s32 PassMenu_Run(s32 part);

#endif
