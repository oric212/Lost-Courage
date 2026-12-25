#ifndef MENU_GUIDE_H
#define MENU_GUIDE_H

#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "gfx/text.h"
#include "menu/menu_files.h"
#include "screen/screen_list.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/*
 * The part of the menu with things to look up: a menu (guide_menu.c), the characters (chara_guide.c), pages of text
 * (text_guide.c) and the game's music (sound_test.c). One original file.
 */

/* Values of game's unk1C. */
#define GUIDE_KIND_MENU 0x2B
#define GUIDE_KIND_CHARA 0x2C
#define GUIDE_KIND_TEXT 0x2D
#define GUIDE_KIND_SOUND 0x2E
#define GUIDE_KIND_2F 0x2F

#define GUIDE_BGM 0x3E2F
#define GUIDE_VOICE 0x3422
#define GUIDE_VOICE_2 0x383B

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_NO 7
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

#define VOICE_IS_OVER 5 /* Voice_GetStat */

s32 func_00325830(char *dst, const char *format, ...); /* sprintf */
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenVoice_Stop(void);
void ScreenEye_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Reset(Movie *movie, MovieRef *ref, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
s32 Voice_GetStat(void);
void Voice_FadeOut(void);
s32 Bgm_FadeOut(void);

/* Each returns 0 if the player goes back. */
s32 CharaGuide_Run(s32 part);
s32 TextGuide_Run(s32 part);
s32 GuideMenu_Run(s32 part);
s32 SoundTest_Run(s32 part);

#endif
