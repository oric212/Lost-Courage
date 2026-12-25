#ifndef MENU_OPTION_SCREENS_H
#define MENU_OPTION_SCREENS_H

#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "gfx/text.h"
#include "menu/menu_files.h"
#include "screen/screen_list.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/*
 * The options: their menu, where the game is also saved and loaded (option_menu.c), the buttons (option_button.c), the
 * screen (option_screen.c) and the sound (option_sound.c).
 */

/* Values of game's unk1C. */
#define OPTION_KIND_MENU 0x30
#define OPTION_KIND_BUTTON 0x31 /* game's unk1C */
#define OPTION_KIND_SCREEN 0x32
#define OPTION_KIND_SOUND 0x33

/* What the screens change, a part of the save data from its `flags` on. */
typedef struct {
    s32 flags; /* OPTION_VOICE_2 */
    u8 unk4[0x88];
    struct {
        s32 type; /* 0 to 2, each with a picture of the screen */
        s32 vibration; /* 0 or 1 */
        s32 x; /* the picture's place on the television */
        s32 y;
    } screen; /* 0x8C */
    struct {
        s32 mono;
        s32 bgm; /* volumes: 0 to 9 */
        s32 voice;
        s32 se;
    } sound; /* 0x9C */
} Option; /* 0xAC */

#define OPTION_VOICE_2 1 /* the second voice language */

#define SAVED_OPTION ((Option *)&gSaveData->flags)

/* gGameWork->flags: an option was changed and is not saved yet. */
#define GAME_FLAG_UNSAVED 1

/* The state of a screen's window with a question. */
#define ASK_OVER 0
#define ASK_OPEN 1
#define ASK_CLOSE 2
#define ASK_CLOSING 3

#define ASK_WAIT 120
#define ASK_WAIT_ANSWER 12

#define MSG_DEFAULTS 0x23 /* back to the values at the start? */

#define OPTION_VOICE 0x36EF
#define OPTION_VOICE_2ND 0x3B08

#define VOICE_IS_OVER 5 /* Voice_GetStat */

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

s32 sprintf(char *dst, const char *format, ...); /* sprintf */
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenVoice_Stop(void);
void ScreenEye_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
void ScreenOption_Apply(void);
void Bgm_UpdateVolume(void);
s32 Voice_GetStat(void);
void Voice_FadeOut(void);

/* Each returns 0 if the player goes back. */
s32 OptionMenu_Run(s32 part);
s32 OptionScreen_Run(s32 part);
s32 OptionSound_Run(s32 part);

#endif
