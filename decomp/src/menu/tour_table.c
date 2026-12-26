#include "common.h"
#include "battle/battle_work.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/movie.h"
#include "menu/tour.h"
#include "menu/tour_table.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"

/*
 * The table of a tournament's matches, for tour_bracket.c: what is said between them, the drawing, the loading, and who
 * fights whom.
 */

#define SE_OK 1
#define VOICE_IS_OVER 5 /* Voice_GetStat */
#define PORTRAITS 0x86
#define CHARA_FILE 0x56B /* the big pictures of the characters */
#define GUEST 12         /* the place of the last opponent */

#define ENTRIES 73       /* of the list that can be drawn by lot */
#define PAIR_OVER 1
#define OUT_BRIGHT 0.6f
#define MOVIE_CLIP_40 0x40
#define TOUR_FILE 4 /* archives, one for each tournament */
#define CHARA_98 98
#define CHARA_122 122
#define CHARA_123 123
#define CHARA_124 124
#define CHARA_130 130

/* TourBracket.loadStep */
#define LOAD_START 1
#define LOAD_WAIT 2
#define LOAD_UNPACK 3

#define PAIR(idx) work->pairs.pair[idx]
#define ENTRANT(idx) work->entrants.entrant[idx]
#define MATCH PAIR(work->match)

#define FILE(idx) (&work->archive[work->archive[idx] >> 2])
#define PORTRAIT(idx) ((ScreenTex *)&work->portraits[work->portraits[(idx) + 1] >> 2])
#define FIX_TEX() TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)
#define LOAD_TEX(idx)               \
    tex = (ScreenTex *)FILE(idx);   \
    FIX_TEX()

s32 sprintf(char *dst, const char *format, ...); /* sprintf */
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenVoice_Stop(void);
void ScreenEye_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_UpdateHidden(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Reset(Movie *movie, MovieRef *ref, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
s32 Voice_GetStat(void);
void Voice_FadeOut(void);

static inline u16 HasFlag(u16 flags, s32 flag) {
    return flags & flag;
}

/* The voices and the text with a character's name. */
void TourTalk_GetName(s32 chara, s32 *voice, s32 *voice2, s32 *line) {
    s32 n = 0;

    switch (chara) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 75:
        case 85:
            n = 0;
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 47:
        case 48:
        case 49:
        case 51:
        case 126:
            n = 1;
            break;
        case 8:
            n = 2;
            break;
        case 9:
            n = 3;
            break;
        case 10:
            n = 4;
            break;
        case 11:
            n = 5;
            break;
        case 12:
            n = 6;
            break;
        case 13:
        case 107:
            n = 7;
            break;
        case 14:
            n = 8;
            break;
        case 15:
        case 108:
            n = 9;
            break;
        case 16:
        case 17:
        case 18:
        case 67:
        case 70:
        case 76:
        case 79:
        case 80:
        case 127:
        case 128:
            n = 10;
            break;
        case 19:
        case 20:
            n = 11;
            break;
        case 21:
            n = 12;
            break;
        case 22:
            n = 13;
            break;
        case 23:
            n = 14;
            break;
        case 24:
            n = 15;
            break;
        case 25:
            n = 16;
            break;
        case 26:
            n = 17;
            break;
        case 27:
        case 28:
        case 29:
        case 30:
        case 31:
            n = 18;
            break;
        case 32:
            n = 19;
            break;
        case 33:
        case 34:
        case 35:
        case 54:
        case 55:
        case 81:
        case 82:
            n = 20;
            break;
        case 36:
            n = 21;
            break;
        case 37:
            n = 22;
            break;
        case 38:
            n = 23;
            break;
        case 39:
            n = 24;
            break;
        case 40:
            n = 25;
            break;
        case 41:
        case 42:
        case 43:
        case 44:
            n = 26;
            break;
        case 45:
            n = 27;
            break;
        case 46:
            n = 28;
            break;
        case 50:
            n = 29;
            break;
        case 52:
        case 53:
            n = 30;
            break;
        case 56:
        case 57:
        case 58:
            n = 31;
            break;
        case 59:
            n = 32;
            break;
        case 60:
            n = 33;
            break;
        case 61:
        case 62:
        case 63:
        case 64:
        case 86:
        case 87:
            n = 34;
            break;
        case 65:
        case 66:
            n = 35;
            break;
        case 68:
        case 77:
            n = 37;
            break;
        case 69:
            n = 39;
            break;
        case 71:
        case 101:
        case 102:
            n = 40;
            break;
        case 72:
        case 103:
            n = 41;
            break;
        case 73:
        case 93:
            n = 42;
            break;
        case 74:
        case 104:
            n = 43;
            break;
        case 78:
        case 109:
            n = 44;
            break;
        case 83:
            n = 46;
            break;
        case 84:
        case 105:
        case 106:
        case 129:
            n = 47;
            break;
        case 88:
        case 95:
            n = 48;
            break;
        case 89:
            n = 49;
            break;
        case 90:
        case 91:
            n = 50;
            break;
        case 92:
            n = 51;
            break;
        case 94:
            n = 52;
            break;
        case 96:
        case 97:
            n = 53;
            break;
        case 99:
            n = 54;
            break;
        case 100:
            n = 55;
            break;
        case 110:
            n = 56;
            break;
        case 111:
            n = 57;
            break;
        case 112:
            n = 58;
            break;
        case 113:
            n = 59;
            break;
        case 114:
        case 115:
            n = 60;
            break;
        case 116:
        case 117:
            n = 61;
            break;
        case 118:
        case 119:
            n = 62;
            break;
        case 120:
        case 121:
            n = 63;
            break;
        case 122:
        case 123:
            n = 64;
            break;
        case 124:
            n = 65;
            break;
        case 125:
            n = 66;
            break;
    }
    if (TOUR->kind == TOUR_TENKAICHI) {
        *voice = 0x3440;
        *voice2 = 0x3859;
        *line = n * 2 + 0x41;
    } else if (TOUR->kind == TOUR_CELL) {
        *voice = 0x35B4;
        *voice2 = 0x39CD;
        *line = n * 2 + 0x38;
    } else {
        *voice = 0x3507;
        *voice2 = 0x3920;
        *line = n * 2 + 0x25;
    }
}

/*
 * The talks, by TourBracket.text: from 1 before a match, from 51 the greeting, from 101 the start of a round, from 151
 * the winner of a match, from 251 the winner of the tournament, from 301 the same for two players.
 */
#define SAY(voice, voice2, idx) ScreenVoice_Play(NULL, voice, voice2, 0, idx)
#define SAY_FILE(voice, voice2, idx) ScreenVoice_Play(work->voiceTexts, voice, voice2, 0, idx)

#define SKIP_TO(n)                                \
    if (gPad[0].pressed & PAD_CROSS) {            \
        work->text = (n);                         \
        Sound_Play(0, SE_OK, 0x40, 0x40, 1);      \
    }
#define SKIP_LOADED(n)                                                               \
    if ((gPad[0].pressed & PAD_CROSS) && (work->flags & BRACKET_LOADED)) {           \
        work->text = (n);                                                            \
        Sound_Play(0, SE_OK, 0x40, 0x40, 1);                                         \
    }
#define WAIT_VOICE()                          \
    if (Voice_GetStat() == VOICE_IS_OVER) {   \
        work->text++;                         \
    }
#define WAIT_OR_SKIP()                               \
    if (Voice_GetStat() == VOICE_IS_OVER) {          \
        work->text++;                                \
    } else if (gPad[0].pressed & PAD_CROSS) {        \
        work->text++;                                \
        Sound_Play(0, SE_OK, 0x40, 0x40, 1);         \
    }
#define END_TALK()                                  \
    if (!(gPad[0].pressed & PAD_CROSS)) {           \
        if (Voice_GetStat() != VOICE_IS_OVER) {     \
            break;                                  \
        }                                           \
    } else {                                        \
        Sound_Play(0, SE_OK, 0x40, 0x40, 1);        \
    }                                               \
    work->time = 0;                                 \
    work->text = 0
#define ROUND_IS_NAMED()                                 \
    if (Voice_GetStat() == VOICE_IS_OVER) {              \
        work->text = 0;                                  \
        work->flags &= ~BRACKET_100;                     \
    }                                                    \
    if (gPad[0].pressed & PAD_CROSS) {                   \
        work->text = 0;                                  \
        Sound_Play(0, SE_OK, 0x40, 0x40, 1);             \
        ScreenVoice_Stop();                              \
        work->line = -1;                                 \
        work->flags &= ~BRACKET_100;                     \
    }
#define LEAVE_TO_BATTLE()                    \
    work->flags &= ~BRACKET_NO_TEXT;         \
    work->line = -1;                         \
    work->time = 0;                          \
    work->text = 0;                          \
    work->flags |= BRACKET_LEAVE;            \
    gGameWork->flags |= GAME_FLAG_TOUR_20
#define SHOW_TABLE()                                                \
    work->flags &= ~BRACKET_NO_TEXT;                                \
    work->line = -1;                                                \
    if (work->flags & BRACKET_10) {                                 \
        work->flags ^= BRACKET_10;                                  \
    }                                                               \
    work->text = 0;                                                 \
    if (!(work->flags & BRACKET_4000)) {                            \
        Movie_GotoLabel(&work->movie[ANIM_RESULT], "fr_out");       \
        Movie_GotoLabel(&work->movie[ANIM_TITLE], "fr_out");        \
        Movie_SetRate(&work->movie[ANIM_GUIDE], 60);                \
        Movie_SetRate(&work->movie[ANIM_TABLE], 60);                \
    }
#define NEXT_ROUND_LINE()                    \
    if (work->round == 0) {                  \
        work->line++;                        \
        if (TOUR->state.level == 3) {              \
            work->line++;                    \
        }                                    \
    } else {                                 \
        work->line += (rand() & 1) + 1;      \
    }

#define NAME_OF(idx) \
    TourTalk_GetName(ENTRANT(MATCH.entrant[idx]).chara, &voice, &voice2, &work->line)
#define WINNER ENTRANT(MATCH.entrant[work->winner]).chara

void TourTalk_Tenkaichi(TourBracket *work) {
    s32 voice;
    s32 voice2;

    if (work->text == 0) {
        return;
    }
    voice = 0x3440;
    voice2 = 0x3859;
    switch (work->text) {
        case 1:
            if (Movie_GetFlags(&work->movie[ANIM_NAMES]) & MOVIE_SOUND) {
                Sound_Play(2, 1, 0x40, 0x40, 1);
                work->text++;
            }
            break;
        case 2:
            if (Movie_GetFlags(&work->movie[ANIM_NAMES]) & MOVIE_END) {
                Movie_SetRate(&work->movie[ANIM_TITLE], 60);
                Movie_Reset(&work->movie[ANIM_TITLE]);
                work->text++;
            }
            break;
        case 3:
            work->flags |= BRACKET_NO_TEXT;
            if (gGameWork->flags & GAME_FLAG_TOUR_20) {
                work->text = 9;
                break;
            }
            if (TourTable_IsFinal(work)) {
                work->line = 34;
                SAY(voice, voice2, 34);
            } else if (TourTable_IsSemifinal(work)) {
                work->line = 32;
                SAY(voice, voice2, 32);
            } else {
                work->line = work->round * 2 + 26;
                SAY(voice, voice2, work->line);
            }
            work->text++;
            SKIP_LOADED(15);
            break;
        case 4:
            WAIT_VOICE();
            SKIP_LOADED(15);
            break;
        case 5:
            work->line++;
            SAY(voice, voice2, work->line);
            work->text++;
            SKIP_LOADED(15);
            break;
        case 6:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                if (TourTable_IsFinal(work)) {
                    work->text++;
                } else {
                    work->text += 3;
                }
            }
            SKIP_LOADED(15);
            break;
        case 7:
            work->line++;
            SAY(voice, voice2, work->line);
            work->text++;
            SKIP_LOADED(15);
            break;
        case 8:
            WAIT_VOICE();
            SKIP_LOADED(15);
            break;
        case 9:
            NAME_OF(0);
            SAY(voice, voice2, work->line);
            work->text++;
            SKIP_LOADED(15);
            break;
        case 10:
            WAIT_VOICE();
            SKIP_LOADED(15);
            break;
        case 11:
            NAME_OF(1);
            SAY(voice, voice2, work->line + 1);
            work->text++;
            SKIP_LOADED(15);
            break;
        case 12:
            WAIT_VOICE();
            SKIP_LOADED(15);
            break;
        case 13:
            if (TourTable_IsFinal(work)) {
                work->line = 37;
                SAY(voice, voice2, 37);
            } else {
                work->line = rand() % 14 + 38;
                SAY(voice, voice2, work->line);
            }
            work->text++;
            SKIP_LOADED(15);
            break;
        case 14:
            WAIT_VOICE();
            SKIP_LOADED(15);
            break;
        case 15:
            LEAVE_TO_BATTLE();
            break;
        case 51:
            work->flags &= ~BRACKET_NO_TEXT;
            work->line = (rand() & 1) + 3;
            SAY_FILE(voice, voice2, work->line);
            work->text++;
            SKIP_TO(53);
            break;
        case 52:
            WAIT_VOICE();
            SKIP_TO(53);
            break;
        case 53:
            Movie_GotoLabel(&work->movie[ANIM_GUIDE], "fr_ball_out");
            Movie_SetRate(&work->movie[ANIM_TABLE], 60);
            work->text = 101;
            break;
        case 101:
            work->flags &= ~BRACKET_NO_TEXT;
            work->flags |= BRACKET_100;
            if (TourTable_IsSemifinal(work)) {
                work->line = 18;
                SAY_FILE(voice, voice2, 18);
            } else if (TourTable_IsFinal(work)) {
                work->line = 21;
                SAY_FILE(voice, voice2, 21);
            } else if (work->round == 0) {
                switch (TOUR->state.level) {
                    case 0:
                        work->line = 5;
                        break;
                    case 1:
                        work->line = 7;
                        break;
                    case 2:
                    case 3:
                        work->line = 9;
                        break;
                }
                SAY_FILE(voice, voice2, work->line);
            } else {
                work->line = work->round * 3 + 9;
                SAY_FILE(voice, voice2, work->line);
            }
            work->text++;
            SKIP_TO(103);
            break;
        case 102:
            WAIT_OR_SKIP();
            break;
        case 103:
            NEXT_ROUND_LINE();
            SAY_FILE(voice, voice2, work->line);
            work->text++;
            break;
        case 104:
            ROUND_IS_NAMED();
            break;
        case 151:
            work->line = 24;
            work->flags |= BRACKET_NO_TEXT;
            SAY(voice, voice2, 24);
            work->text++;
            break;
        case 152:
            WAIT_VOICE();
            break;
        case 153:
            NAME_OF(work->winner);
            SAY_FILE(voice, voice2, work->line + 1);
            work->text++;
            break;
        case 154:
            WAIT_VOICE();
            break;
        case 155:
            SHOW_TABLE();
            break;
        case 251:
            work->line = 52;
            work->flags &= ~BRACKET_NO_TEXT;
            SAY_FILE(voice, voice2, 52);
            work->text++;
            SKIP_TO(253);
            break;
        case 252:
            WAIT_VOICE();
            SKIP_TO(253);
            break;
        case 253:
            work->line++;
            SAY_FILE(voice, voice2, work->line);
            work->text++;
            break;
        case 254:
            END_TALK();
            break;
        case 301:
            work->line = 52;
            work->flags &= ~BRACKET_NO_TEXT;
            SAY_FILE(voice, voice2, 52);
            work->text++;
            break;
        case 302:
            END_TALK();
            break;
        default:
            Voice_FadeOut();
            break;
    }
}

void TourTalk_Cell(TourBracket *work) {
    s32 voice;
    s32 voice2;

    if (work->text == 0) {
        return;
    }
    voice = 0x35B4;
    voice2 = 0x39CD;
    switch (work->text) {
        case 1:
            work->flags |= BRACKET_NO_TEXT;
            if (gGameWork->flags & GAME_FLAG_TOUR_20) {
                work->text = 5;
                break;
            }
            if (TourTable_IsFinal(work)) {
                work->line = 37;
                SAY(voice, voice2, 37);
            } else if (TourTable_IsSemifinal(work)) {
                work->line = 35;
                SAY(voice, voice2, 35);
            } else {
                work->line = work->round * 2 + 29;
                SAY(voice, voice2, work->line);
            }
            work->text++;
            SKIP_LOADED(11);
            break;
        case 2:
            WAIT_VOICE();
            SKIP_LOADED(11);
            break;
        case 3:
            work->line++;
            SAY(voice, voice2, work->line);
            work->text++;
            SKIP_LOADED(11);
            break;
        case 4:
            WAIT_VOICE();
            SKIP_LOADED(11);
            break;
        case 5:
            NAME_OF(0);
            SAY(voice, voice2, work->line);
            work->text++;
            SKIP_LOADED(11);
            break;
        case 6:
            WAIT_VOICE();
            SKIP_LOADED(11);
            break;
        case 7:
            NAME_OF(1);
            SAY(voice, voice2, work->line + 1);
            work->text++;
            SKIP_LOADED(11);
            break;
        case 8:
            WAIT_VOICE();
            SKIP_LOADED(11);
            break;
        case 9:
            if (TourTable_IsFinal(work)) {
                work->line = 39;
                SAY(voice, voice2, 39);
            } else {
                work->line = rand() % 16 + 40;
                if (work->line < 54) {
                    SAY(voice, voice2, work->line);
                } else {
                    work->line -= 52;
                    SAY(0x3672, 0x3A8B, work->line);
                }
            }
            work->text++;
            SKIP_LOADED(11);
            break;
        case 10:
            WAIT_VOICE();
            SKIP_LOADED(11);
            break;
        case 11:
            LEAVE_TO_BATTLE();
            break;
        case 51:
            work->flags &= ~BRACKET_NO_TEXT;
            if (rand() & 1) {
                work->line = 2;
                work->text++;
            } else {
                work->line = 4;
                work->text = 54;
            }
            SAY_FILE(voice, voice2, work->line);
            SKIP_TO(55);
            break;
        case 52:
            WAIT_VOICE();
            SKIP_TO(55);
            break;
        case 53:
            work->line++;
            SAY_FILE(voice, voice2, work->line);
            work->text++;
            SKIP_TO(55);
            break;
        case 54:
            WAIT_VOICE();
            SKIP_TO(55);
            break;
        case 55:
            Movie_SetRate(&work->movie[ANIM_TABLE], 60);
            work->text = 101;
            break;
        case 101:
            work->flags &= ~BRACKET_NO_TEXT;
            work->flags |= BRACKET_100;
            if (TourTable_IsSemifinal(work)) {
                work->line = 18;
                SAY_FILE(voice, voice2, 18);
            } else if (TourTable_IsFinal(work)) {
                work->line = 21;
                SAY_FILE(voice, voice2, 21);
            } else if (work->round == 0) {
                switch (TOUR->state.level) {
                    case 0:
                        work->line = 5;
                        break;
                    case 1:
                        work->line = 7;
                        break;
                    case 2:
                    case 3:
                        work->line = 9;
                        break;
                }
                SAY_FILE(voice, voice2, work->line);
            } else {
                work->line = work->round * 3 + 9;
                SAY_FILE(voice, voice2, work->line);
            }
            work->text++;
            SKIP_TO(103);
            break;
        case 102:
            WAIT_OR_SKIP();
            break;
        case 103:
            NEXT_ROUND_LINE();
            SAY_FILE(voice, voice2, work->line);
            work->text++;
            break;
        case 104:
            ROUND_IS_NAMED();
            break;
        case 151:
            work->line = 24;
            work->flags |= BRACKET_NO_TEXT;
            SAY_FILE(voice, voice2, 24);
            work->text++;
            break;
        case 152:
            WAIT_VOICE();
            break;
        case 153:
            NAME_OF(work->winner);
            SAY_FILE(voice, voice2, work->line + 1);
            work->text++;
            break;
        case 154:
            WAIT_VOICE();
            break;
        case 155:
            SHOW_TABLE();
            break;
        case 251:
            work->line = 54;
            work->flags &= ~BRACKET_NO_TEXT;
            SAY_FILE(voice, voice2, 54);
            work->text++;
            SKIP_TO(253);
            break;
        case 252:
            WAIT_VOICE();
            SKIP_TO(253);
            break;
        case 253:
            work->line++;
            SAY_FILE(voice, voice2, work->line);
            work->text++;
            break;
        case 254:
            END_TALK();
            break;
        case 301:
            work->line = 54;
            work->flags &= ~BRACKET_NO_TEXT;
            SAY_FILE(voice, voice2, 54);
            work->text++;
            break;
        case 302:
            END_TALK();
            break;
        default:
            Voice_FadeOut();
            break;
    }
}

/* Two speak here. */
#define FIRST(idx)           \
    work->speaker = 1;       \
    SAY(voice, voice2, idx)
#define SECOND(idx)          \
    work->speaker = 0;       \
    SAY_FILE(0x3681, 0x3A9A, idx)
#define CHARA_46 46 /* the winner's words are others for him */

void TourTalk_DaiTenkaichi(TourBracket *work) {
    s32 voice;
    s32 voice2;
    s32 chara;

    if (work->text == 0) {
        return;
    }
    voice = 0x3507;
    voice2 = 0x3920;
    switch (work->text) {
        case 1:
            work->flags |= BRACKET_NO_TEXT;
            if (gGameWork->flags & GAME_FLAG_TOUR_20) {
                work->text = 5;
                break;
            }
            if (TourTable_IsFinal(work)) {
                work->line = 16;
                FIRST(16);
            } else if (TourTable_IsSemifinal(work)) {
                work->line = 14;
                FIRST(14);
            } else {
                work->line = work->round * 2 + 8;
                FIRST(work->line);
            }
            work->text++;
            SKIP_LOADED(13);
            break;
        case 2:
            WAIT_VOICE();
            SKIP_LOADED(13);
            break;
        case 3:
            if (TourTable_IsFinal(work)) {
                work->line += 2;
            } else {
                work->line++;
            }
            FIRST(work->line);
            work->text++;
            SKIP_LOADED(13);
            break;
        case 4:
            WAIT_VOICE();
            SKIP_LOADED(13);
            break;
        case 5:
            NAME_OF(0);
            FIRST(work->line);
            work->text++;
            SKIP_LOADED(13);
            break;
        case 6:
            WAIT_VOICE();
            SKIP_LOADED(13);
            break;
        case 7:
            chara = ENTRANT(MATCH.entrant[1]).chara;
            work->speaker = 1;
            TourTalk_GetName(chara, &voice, &voice2, &work->line);
            SAY(voice, voice2, work->line + 1);
            work->text++;
            SKIP_LOADED(13);
            break;
        case 8:
            WAIT_VOICE();
            SKIP_LOADED(13);
            break;
        case 9:
            if (TourTable_IsFinal(work)) {
                work->line = 19;
                FIRST(19);
            } else if (TourTable_IsSemifinal(work)) {
                work->speaker = 0;
                work->line = rand() % 3 + 24;
                SAY(0x3681, 0x3A9A, work->line);
            } else {
                work->line = rand() % 7 + 20;
                FIRST(work->line);
            }
            work->text++;
            SKIP_LOADED(13);
            break;
        case 10:
            WAIT_VOICE();
            SKIP_LOADED(13);
            break;
        case 11:
            work->text++;
            SKIP_LOADED(13);
            break;
        case 12:
            if (--work->time == -1) {
                work->text++;
            }
            SKIP_LOADED(13);
            break;
        case 13:
            LEAVE_TO_BATTLE();
            break;
        case 51:
            work->flags &= ~BRACKET_NO_TEXT;
            work->line = 2;
            FIRST(2);
            work->text++;
            SKIP_TO(53);
            break;
        case 52:
            WAIT_VOICE();
            SKIP_TO(53);
            break;
        case 53:
            work->line = rand() & 1;
            SECOND(work->line);
            work->text++;
            SKIP_TO(55);
            break;
        case 54:
            WAIT_VOICE();
            SKIP_TO(55);
            break;
        case 55:
            Movie_SetRate(&work->movie[ANIM_TABLE], 60);
            work->text = 101;
            break;
        case 101:
            work->flags &= ~BRACKET_NO_TEXT;
            work->flags |= BRACKET_100;
            if (TourTable_IsSemifinal(work)) {
                work->line = 16;
                SECOND(16);
            } else if (TourTable_IsFinal(work)) {
                work->line = 19;
                SECOND(19);
            } else if (work->round == 0) {
                switch (TOUR->state.level) {
                    case 0:
                        work->line = 2;
                        break;
                    case 1:
                        work->line = 4;
                        break;
                    case 2:
                    case 3:
                        work->line = 6;
                        break;
                }
                SECOND(work->line);
            } else {
                work->line = work->round * 3 + 7;
                SECOND(work->line);
            }
            work->text++;
            SKIP_TO(103);
            break;
        case 102:
            WAIT_OR_SKIP();
            break;
        case 103:
            NEXT_ROUND_LINE();
            SECOND(work->line);
            work->text++;
            break;
        case 104:
            ROUND_IS_NAMED();
            break;
        case 151:
            work->flags |= BRACKET_NO_TEXT;
            work->line = 6;
            FIRST(6);
            work->text++;
            break;
        case 152:
            WAIT_VOICE();
            break;
        case 153:
            NAME_OF(work->winner);
            FIRST(work->line + 1);
            work->text++;
            break;
        case 154:
            WAIT_VOICE();
            break;
        case 155:
            SHOW_TABLE();
            break;
        case 251:
            work->flags &= ~BRACKET_NO_TEXT;
            if (WINNER == CHARA_46) {
                work->line = 30;
                SECOND(30);
            } else {
                work->line = 28;
                FIRST(28);
            }
            work->text++;
            SKIP_TO(253);
            break;
        case 252:
            WAIT_VOICE();
            SKIP_TO(253);
            break;
        case 253:
            if (WINNER == CHARA_46) {
                work->line++;
                work->text = 258;
            } else {
                work->line = 27;
                work->text++;
            }
            SECOND(work->line);
            if (gPad[0].pressed & PAD_CROSS) {
                if (WINNER == CHARA_46) {
                    work->text = 258;
                } else {
                    work->text = 255;
                }
                Sound_Play(0, SE_OK, 0x40, 0x40, 1);
            }
            break;
        case 254:
            WAIT_OR_SKIP();
            break;
        case 255:
            work->line++;
            SECOND(work->line);
            work->text++;
            SKIP_TO(257);
            break;
        case 256:
            WAIT_OR_SKIP();
            break;
        case 257:
            work->line++;
            SECOND(work->line);
            work->text++;
            break;
        case 258:
            END_TALK();
            break;
        case 301:
            work->flags &= ~BRACKET_NO_TEXT;
            if (WINNER == CHARA_46) {
                work->line = 30;
                SECOND(30);
            } else {
                work->line = 28;
                FIRST(28);
            }
            work->text++;
            if (gPad[0].pressed & PAD_CROSS) {
                if (WINNER == CHARA_46) {
                    work->text = 307;
                } else {
                    work->text = 303;
                }
                Sound_Play(0, SE_OK, 0x40, 0x40, 1);
            }
            break;
        case 302:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                if (WINNER == CHARA_46) {
                    work->text = 307;
                } else {
                    work->text++;
                }
            } else if (gPad[0].pressed & PAD_CROSS) {
                if (WINNER == CHARA_46) {
                    work->text = 307;
                } else {
                    work->text++;
                }
                Sound_Play(0, SE_OK, 0x40, 0x40, 1);
            }
            break;
        case 303:
            work->line = 27;
            SECOND(27);
            work->text++;
            SKIP_TO(305);
            break;
        case 304:
            WAIT_OR_SKIP();
            break;
        case 305:
            work->line++;
            SECOND(work->line);
            work->text++;
            break;
        case 306:
            END_TALK();
            break;
        default:
            Voice_FadeOut();
            break;
    }
}

#define LOOK(n)                                     \
    Movie_FindClip(movie, "mc_GuideEye", &ref);     \
    ScreenEye_Update(movie, &ref, &work->eye, n)

static inline u16 EntrantHasFlag(TourBracket *work, s32 i, s32 flag) {
    return ENTRANT(i).flags & flag;
}

void TourTable_Draw(TourBracket *work) {
    MovieRef ref;
    MovieRect rect;
    char name[64];
    Movie *movie = &work->movie[ANIM_GUIDE];
    s32 round;
    s32 i;

    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            Movie_FindClip(movie, "mcGuideMouth", &ref);
            ScreenMouth_UpdateHidden(movie, &ref, &work->mouth, 1);
            if (!(work->flags & BRACKET_NO_TEXT)) {
                Movie_FindClip(movie, "mc_textwindow", &ref);
                ScreenText_DrawLines(movie, &ref, 0, 0, work->texts, work->line, 1);
            }
            break;
        case TOUR_CELL:
            LOOK(1);
            Movie_FindClip(movie, "mcGuideMouth", &ref);
            ScreenMouth_Update(movie, &ref, &work->mouth, 3);
            if (!(work->flags & BRACKET_NO_TEXT)) {
                Movie_FindClip(movie, "mc_textwindow", &ref);
                ScreenText_DrawLines(movie, &ref, 0, 0, work->texts, work->line, 0);
            }
            break;
        case TOUR_DAI_TENKAICHI:
            LOOK(1);
            Movie_FindClip(movie, "mcGuideMouth", &ref);
            if (work->speaker == 0) {
                ScreenMouth_Update(movie, &ref, &work->mouth, 3);
            } else {
                ScreenMouth_Reset(movie, &ref, 3);
            }
            if (!(work->flags & BRACKET_NO_TEXT)) {
                u32 *texts = work->speaker == 0 ? work->texts : work->texts2;

                Movie_FindClip(movie, "mc_textwindow", &ref);
                ScreenText_DrawLines(movie, &ref, 0, 0, texts, work->line, 0);
            }
            break;
    }
    if (TourTable_IsFinal(work)) {
        round = 4;
    } else if (TourTable_IsSemifinal(work)) {
        round = 3;
    } else {
        round = work->round;
    }
    rect.top = round * 32;
    rect.left = 0;
    rect.bottom = rect.top + 32;
    rect.right = 256;
    Movie_FindClip(movie, "mc_kaisu", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = TOUR->state.level * 32;
    rect.left = 0;
    rect.bottom = rect.top + 32;
    rect.right = 256;
    Movie_FindClip(movie, "mc_kaiq", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_button_icon", &ref);
    if (gGameWork->flags & GAME_FLAG_TOUR) {
        if (work->flags & BRACKET_READY) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    } else {
        if ((work->flags & BRACKET_READY) || work->line != -1) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    movie = &work->movie[ANIM_TABLE];
    for (i = 0; i < work->entrantNum; i++) {
        sprintf(name, "mc_tournament_frame_%d", i);
        Movie_FindClip(movie, name, &ref);
        if (EntrantHasFlag(work, i, ENTRANT_PLAYER)) {
            MovieRect rect;

            rect.top = ENTRANT(i).player / 4 * 64;
            rect.left = ENTRANT(i).player % 4 * 64;
            rect.bottom = rect.top + 64;
            rect.right = rect.left + 64;
            Movie_SetClipClut(movie, &ref, 1);
            Movie_SetClipRect(movie, &ref, &rect);
        }
        if (ENTRANT(i).flags & ENTRANT_OUT) {
            Movie_SetClipBright(movie, &ref, OUT_BRIGHT);
        }
        sprintf(name, "mc_tournament_chara%d", i);
        Movie_FindClip(movie, name, &ref);
        Movie_SetClipPos(movie, &ref, work->place[ENTRANT(i).place].x, work->place[ENTRANT(i).place].y);
        if (ENTRANT(i).flags & ENTRANT_8) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
        if (ENTRANT(i).flags & ENTRANT_OUT) {
            Movie_SetClipBright(movie, &ref, OUT_BRIGHT);
        }
    }
    if (TOUR->state.level != 0) {
        MovieRect rect = {32, 0, 64, 32, 0};

        Movie_FindClip(movie, "mc_scroll_yazirushi", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        if (work->flags & BRACKET_READY) {
            if ((s32)work->scroll == work->scrollMin) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_40 | MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_40 | MOVIE_CLIP_SHOW);
            }
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_40 | MOVIE_CLIP_HIDE);
        }
        Movie_FindClip(movie, "mc_scroll_yazirushi_l", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_40);
        if (work->flags & BRACKET_READY) {
            if ((s32)work->scroll == 0) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_40 | MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_40 | MOVIE_CLIP_SHOW);
            }
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_40 | MOVIE_CLIP_HIDE);
        }
    }
    Movie_SetPos(movie, work->scroll, 0);
    movie = &work->movie[ANIM_VS];
    if (Movie_GetFlags(movie) & MOVIE_ON) {
        MovieRect rect;

        for (i = 0; i < 2; i++) {
            if (HasFlag(ENTRANT(MATCH.entrant[i]).flags, ENTRANT_PLAYER)) {

                rect.top = ENTRANT(MATCH.entrant[i]).player / 4 * 64;
                rect.left = ENTRANT(MATCH.entrant[i]).player % 4 * 64;
                rect.bottom = rect.top + 64;
                rect.right = rect.left + 64;
                Movie_FindClip(movie, i ? "mc_tournament_frame_1" : "mc_tournament_frame_0", &ref);
                Movie_SetClipClut(movie, &ref, 1);
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
        Movie_SetPos(movie, work->place[ENTRANT(MATCH.entrant[0]).place].x + (s32)work->scroll,
                     work->place[ENTRANT(MATCH.entrant[0]).place].y);
    }
    movie = &work->movie[ANIM_WIN];
    if (Movie_GetFlags(movie) & MOVIE_ON) {
        MovieRect rect;

        for (i = 0; i < 2; i++) {
            if (HasFlag(ENTRANT(MATCH.entrant[i]).flags, ENTRANT_PLAYER)) {

                rect.top = ENTRANT(MATCH.entrant[i]).player / 4 * 64;
                rect.left = ENTRANT(MATCH.entrant[i]).player % 4 * 64;
                rect.bottom = rect.top + 64;
                rect.right = rect.left + 64;
                Movie_FindClip(movie, i ? "mc_tournament_frame_1" : "mc_tournament_frame_0", &ref);
                Movie_SetClipClut(movie, &ref, 1);
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
        Movie_SetPos(movie, work->place[ENTRANT(MATCH.entrant[0]).place].x + (s32)work->scroll,
                     work->place[ENTRANT(MATCH.entrant[0]).place].y);
    }
    movie = &work->movie[ANIM_NAMES];
    if (Movie_GetFlags(movie) & MOVIE_ON) {
        MovieRect rect;
        s32 round;

        for (i = 0; i < 2; i++) {
            s32 chara = ENTRANT(MATCH.entrant[i]).chara;

            if (ENTRANT(MATCH.entrant[i]).listIdx > ENTRIES) {
                chara = CHARA_84;
            } else if (chara == CHARA_122 || chara == CHARA_123) {
                chara = CHARA_LOCKED;
            }
            Movie_FindClip(movie, i ? "mc_name_text_l" : "mc_name_text_r", &ref);
            ScreenText_DrawFit225(movie, &ref, 0, 0, work->names, chara, i ? 0 : 2);
            Movie_FindClip(movie, i ? "mc_form_text_l" : "mc_form_text_r", &ref);
            ScreenText_DrawFit212(movie, &ref, 0, 0, work->forms, chara, i ? 0 : 2);
        }
        Movie_FindClip(movie, "mc_name_plate_turn", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
        if (TourTable_IsFinal(work)) {
            round = 4;
        } else if (TourTable_IsSemifinal(work)) {
            round = 3;
        } else {
            round = work->round;
        }
        rect.top = round * 32;
        rect.left = 0;
        rect.bottom = rect.top + 32;
        rect.right = 256;
        Movie_FindClip(movie, "mc_kaisen", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        for (i = 0; i < 2; i++) {
            if (HasFlag(ENTRANT(MATCH.entrant[i]).flags, ENTRANT_PLAYER)) {
                u32 num = ENTRANT(MATCH.entrant[i]).player;

                rect.top = num / 5 * 64;
                rect.bottom = rect.top + 64;
                rect.left = num % 5 * 96;
                rect.right = rect.left + 96;
            } else {
                rect.top = 64;
                rect.bottom = 128;
                rect.left = 288;
                rect.right = 384;
            }
            Movie_FindClip(movie, i ? "mc_vs_number_r" : "mc_vs_number_l", &ref);
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    movie = &work->movie[ANIM_RESULT];
    if (Movie_GetFlags(movie) & MOVIE_ON) {
        MovieRect rect;

        for (i = 0; i < 2; i++) {
            s32 chara = ENTRANT(MATCH.entrant[i]).chara;

            if (ENTRANT(MATCH.entrant[i]).listIdx > ENTRIES) {
                chara = CHARA_84;
            } else if (chara == CHARA_122 || chara == CHARA_123) {
                chara = CHARA_LOCKED;
            }
            Movie_FindClip(movie, i ? "mc_name_text_l" : "mc_name_text_r", &ref);
            ScreenText_DrawFit225(movie, &ref, 0, 0, work->names, chara, i ? 0 : 2);
            Movie_FindClip(movie, i ? "mc_form_text_l" : "mc_form_text_r", &ref);
            ScreenText_DrawFit212(movie, &ref, 0, 0, work->forms, chara, i ? 0 : 2);
        }
        Movie_FindClip(movie, "mc_name_plate_turn", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
        if (TourTable_IsFinal(work)) {
            round = 4;
        } else if (TourTable_IsSemifinal(work)) {
            round = 3;
        } else {
            round = work->round;
        }
        rect.top = round * 32;
        rect.left = 0;
        rect.bottom = rect.top + 32;
        rect.right = 256;
        Movie_FindClip(movie, "mc_kaisen", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        for (i = 0; i < 2; i++) {
            s32 pic;

            if (TourTable_IsFinal(work)) {
                pic = work->winner == i ? 3 : 2;
            } else {
                pic = work->winner == i;
            }
            rect.top = pic * 64;
            rect.left = 0;
            rect.bottom = rect.top + 64;
            rect.right = 256;
            Movie_FindClip(movie, i ? "mc_victory_or_defeat_r" : "mc_victory_or_defeat_l", &ref);
            Movie_SetClipRect(movie, &ref, &rect);
        }
        for (i = 0; i < 2; i++) {
            if (HasFlag(ENTRANT(MATCH.entrant[i]).flags, ENTRANT_PLAYER)) {
                u32 num = ENTRANT(MATCH.entrant[i]).player;

                rect.top = num / 5 * 64;
                rect.bottom = rect.top + 64;
                rect.left = num % 5 * 96;
                rect.right = rect.left + 96;
            } else {
                rect.top = 64;
                rect.bottom = 128;
                rect.left = 288;
                rect.right = 384;
            }
            Movie_FindClip(movie, i ? "mc_vs_number_r" : "mc_vs_number_l", &ref);
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
}

/* Loads the archive of the tournament and gives the movies their pictures. */
void TourTable_Load(TourBracket *work) {
    ScreenTex *tex = NULL;
    s32 i;

    if (work->file == NULL) {
        File_LoadStep(gGameWork->fileBase + TOUR->kind + TOUR_FILE, NULL, 1);
        do {
            work->file = (void *)File_LoadStep(0, NULL, 0);
        } while (work->file == NULL);
    }
    work->archive = func_002B24C8(work->file, NULL, 0);
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->back[0] = (ScreenTex *)FILE(7);
            break;
        case TOUR_CELL:
            work->back[0] = (ScreenTex *)FILE(7);
            break;
        case TOUR_DAI_TENKAICHI:
            work->back[0] = (ScreenTex *)FILE(7);
            break;
    }
    TexFile_Fix(&work->back[0], (u32 *)work->back[0], (u32 *)work->back[0]);
    {
        s32 pic = 0;

        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                pic = 2;
                tex = (ScreenTex *)FILE(22);
                break;
            case TOUR_CELL:
                pic = 2;
                tex = (ScreenTex *)FILE(22);
                break;
            case TOUR_DAI_TENKAICHI:
                pic = 2;
                tex = (ScreenTex *)FILE(22);
                break;
        }
        FIX_TEX();
        work->guidePic[pic] = TEX_PICTURE(tex, 0);
        work->guidePic[0] = TEX_PICTURE(tex, 1);
    }
    {
        s32 pic = 0;
        s32 picB = 0;

        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                pic = 1;
                picB = 1;
                tex = (ScreenTex *)FILE(23);
                break;
            case TOUR_CELL:
                pic = 1;
                tex = (ScreenTex *)FILE(23);
                break;
            case TOUR_DAI_TENKAICHI:
                pic = 1;
                tex = (ScreenTex *)FILE(23);
                break;
        }
        FIX_TEX();
        if (!(gGameWork->flags & GAME_FLAG_TOUR)) {
            work->guidePic[pic] = TEX_PICTURE(tex, 0);
        }
        work->namePic[picB] = TEX_PICTURE(tex, 0);
        work->resultPic[12] = TEX_PICTURE(tex, 0);
    }
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            tex = (ScreenTex *)FILE(20);
            break;
        case TOUR_CELL:
            tex = (ScreenTex *)FILE(20);
            break;
        case TOUR_DAI_TENKAICHI:
            tex = (ScreenTex *)FILE(20);
            break;
    }
    FIX_TEX();
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->guidePic[3] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_CELL:
            work->guidePic[3] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_DAI_TENKAICHI:
            work->guidePic[3] = TEX_PICTURE(tex, 0);
            break;
    }
    LOAD_TEX(12);
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->guidePic[4] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_CELL:
            work->guidePic[4] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_DAI_TENKAICHI:
            work->guidePic[4] = TEX_PICTURE(tex, 0);
            break;
    }
    LOAD_TEX(19);
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->guidePic[10] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_CELL:
            work->guidePic[9] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_DAI_TENKAICHI:
            work->guidePic[9] = TEX_PICTURE(tex, 0);
            break;
    }
    if (TOUR->kind == TOUR_TENKAICHI && !(gGameWork->flags & GAME_FLAG_TOUR)) {
        LOAD_TEX(46);
        work->guidePic[9] = TEX_PICTURE(tex, 0);
        work->guidePic[7] = TEX_PICTURE(tex, 1);
    }
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            tex = (ScreenTex *)FILE(11);
            break;
        case TOUR_CELL:
            work->back[1] = (ScreenTex *)FILE(11);
            work->back[2] = (ScreenTex *)FILE(46);
            tex = work->back[1];
            break;
        case TOUR_DAI_TENKAICHI:
            work->back[1] = (ScreenTex *)FILE(11);
            work->back[2] = (ScreenTex *)FILE(46);
            tex = work->back[1];
            break;
    }
    FIX_TEX();
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->guidePic[5] = TEX_PICTURE(tex, 0);
            work->guidePic[6] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_CELL:
        case TOUR_DAI_TENKAICHI:
            work->guidePic[6] = TEX_PICTURE(tex, 0);
            work->guidePic[7] = TEX_PICTURE(tex, 0);
            work->guidePic[8] = TEX_PICTURE(tex, 0);
            break;
    }
    LOAD_TEX(40);
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->guidePic[8] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_CELL:
            work->guidePic[5] = TEX_PICTURE(tex, 0);
            break;
        case TOUR_DAI_TENKAICHI:
            work->guidePic[5] = TEX_PICTURE(tex, 0);
            break;
    }
    {
        u32 *data = NULL;

        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                data = FILE(21);
                break;
            case TOUR_CELL:
                data = FILE(21);
                break;
            case TOUR_DAI_TENKAICHI:
                data = FILE(21);
                break;
        }
        Movie_Open(&work->movie[ANIM_GUIDE], (u8 *)data, work->guidePic);
    }
    if (!(gGameWork->flags & GAME_FLAG_TOUR)) {
        Movie_SetRate(&work->movie[ANIM_GUIDE], 60);
    }
    LOAD_TEX(9);
    work->pic4[0] = TEX_PICTURE(tex, 0);
    work->pic4[1] = TEX_PICTURE(tex, 1);
    Movie_Open(&work->movie[ANIM_4], (u8 *)FILE(10), work->pic4);
    Movie_SetRate(&work->movie[ANIM_4], 60);
    switch (TOUR->state.level) {
        case 0:
            tex = (ScreenTex *)FILE(16);
            break;
        case 1:
            tex = (ScreenTex *)FILE(18);
            break;
        case 2:
        case 3:
            tex = (ScreenTex *)FILE(17);
            break;
    }
    FIX_TEX();
    switch (TOUR->state.level) {
        case 0:
            work->tablePic[0] = TEX_PICTURE(tex, 0);
            work->tablePic[1] = TEX_PICTURE(tex, 1);
            break;
        case 1:
            work->tablePic[0] = TEX_PICTURE(tex, 0);
            work->tablePic[1] = TEX_PICTURE(tex, 1);
            work->tablePic[2] = TEX_PICTURE(tex, 2);
            work->tablePic[3] = TEX_PICTURE(tex, 3);
            break;
        case 2:
        case 3:
            work->tablePic[0] = TEX_PICTURE(tex, 0);
            work->tablePic[1] = TEX_PICTURE(tex, 1);
            work->tablePic[2] = TEX_PICTURE(tex, 2);
            break;
    }
    LOAD_TEX(39);
    switch (TOUR->state.level) {
        case 0:
            work->tablePic[2] = TEX_PICTURE(tex, 0);
            break;
        case 1:
            work->tablePic[4] = TEX_PICTURE(tex, 0);
            break;
        case 2:
        case 3:
            work->tablePic[3] = TEX_PICTURE(tex, 0);
            break;
    }
    LOAD_TEX(8);
    switch (TOUR->state.level) {
        case 0:
            work->tablePic[5] = TEX_PICTURE(tex, 0);
            break;
        case 1:
            work->tablePic[7] = TEX_PICTURE(tex, 0);
            break;
        case 2:
        case 3:
            work->tablePic[6] = TEX_PICTURE(tex, 0);
            break;
    }
    work->vsPic[3] = TEX_PICTURE(tex, 0);
    work->winPic[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(35);
    switch (TOUR->state.level) {
        case 0:
            work->tablePic[4] = TEX_PICTURE(tex, 0);
            break;
        case 1:
            work->tablePic[6] = TEX_PICTURE(tex, 0);
            break;
        case 2:
        case 3:
            work->tablePic[5] = TEX_PICTURE(tex, 0);
            break;
    }
    work->vsPic[2] = TEX_PICTURE(tex, 0);
    work->winPic[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    switch (TOUR->state.level) {
        case 0:
            work->tablePic[5] = TEX_PICTURE(tex, 0);
            break;
        case 1:
            work->tablePic[7] = TEX_PICTURE(tex, 0);
            break;
        case 2:
        case 3:
            work->tablePic[6] = TEX_PICTURE(tex, 0);
            break;
    }
    work->vsPic[3] = TEX_PICTURE(tex, 0);
    work->winPic[3] = TEX_PICTURE(tex, 0);
    if (TOUR->state.level != 0) {
        LOAD_TEX(6);
        if (TOUR->state.level == 1) {
            work->tablePic[23] = TEX_PICTURE(tex, 0);
        } else {
            work->tablePic[19] = TEX_PICTURE(tex, 0);
        }
    }
    {
        u32 *data = NULL;

        switch (TOUR->state.level) {
            case 0:
                data = FILE(13);
                break;
            case 1:
                data = FILE(15);
                break;
            case 2:
            case 3:
                data = FILE(14);
                break;
        }
        Movie_Open(&work->movie[ANIM_TABLE], (u8 *)data, work->tablePic);
    }
    LOAD_TEX(5);
    work->vsPic[0] = TEX_PICTURE(tex, 0);
    work->vsPic[5] = TEX_PICTURE(tex, 1);
    work->winPic[0] = TEX_PICTURE(tex, 0);
    work->winPic[5] = TEX_PICTURE(tex, 2);
    Movie_Open(&work->movie[ANIM_VS], (u8 *)FILE(24), work->vsPic);
    Movie_Open(&work->movie[ANIM_WIN], (u8 *)FILE(25), work->winPic);
    LOAD_TEX(36);
    work->titlePic[0] = TEX_PICTURE(tex, 0);
    Movie_Open(&work->movie[ANIM_TITLE], (u8 *)FILE(37), work->titlePic);
    if (gGameWork->flags & GAME_FLAG_TOUR) {
        Movie_SetRate(&work->movie[ANIM_TITLE], 60);
        Movie_GotoLabel(&work->movie[ANIM_TITLE], "fr_victory_or_defeat");
    }
    if (TOUR->kind == TOUR_TENKAICHI) {
        LOAD_TEX(47);
        work->namePic[0] = TEX_PICTURE(tex, 0);
        work->namePic[3] = TEX_PICTURE(tex, 1);
        work->namePic[2] = TEX_PICTURE(tex, 2);
    }
    {
        s32 pic = 0;

        LOAD_TEX(38);
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                pic = 10;
                break;
            case TOUR_CELL:
            case TOUR_DAI_TENKAICHI:
                pic = 7;
                break;
        }
        work->namePic[pic] = TEX_PICTURE(tex, 0);
        work->resultPic[6] = TEX_PICTURE(tex, 0);
    }
    {
        s32 pic = 0;

        LOAD_TEX(26);
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                pic = 6;
                break;
            case TOUR_CELL:
            case TOUR_DAI_TENKAICHI:
                pic = 3;
                break;
        }
        work->namePic[pic] = TEX_PICTURE(tex, 0);
        work->resultPic[2] = TEX_PICTURE(tex, 0);
    }
    {
        s32 pic = 0;
        s32 picB = 0;

        LOAD_TEX(28);
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                pic = 9;
                picB = 15;
                break;
            case TOUR_CELL:
            case TOUR_DAI_TENKAICHI:
                pic = 6;
                picB = 12;
                break;
        }
        work->namePic[pic] = TEX_PICTURE(tex, 0);
        work->namePic[picB] = TEX_PICTURE(tex, 1);
        work->resultPic[3] = TEX_PICTURE(tex, 0);
        work->resultPic[10] = TEX_PICTURE(tex, 1);
    }
    {
        s32 pic = 0;

        LOAD_TEX(27);
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                pic = 16;
                break;
            case TOUR_CELL:
            case TOUR_DAI_TENKAICHI:
                pic = 13;
                break;
        }
        work->namePic[pic] = TEX_PICTURE(tex, 0);
        work->resultPic[11] = TEX_PICTURE(tex, 0);
        work->resultPic[9] = TEX_PICTURE(tex, 1);
    }
    {
        s32 pic[2] = {0, 0};

        LOAD_TEX(31);
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                pic[0] = 5;
                pic[1] = 4;
                break;
            case TOUR_CELL:
            case TOUR_DAI_TENKAICHI:
                pic[0] = 2;
                pic[1] = 1;
                break;
        }
        work->namePic[pic[0]] = TEX_PICTURE(tex, 0);
        work->namePic[pic[1]] = TEX_PICTURE(tex, 1);
    }
    {
        u32 *data = NULL;

        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                data = FILE(30);
                break;
            case TOUR_CELL:
                data = FILE(30);
                break;
            case TOUR_DAI_TENKAICHI:
                data = FILE(30);
                break;
        }
        Movie_Open(&work->movie[ANIM_NAMES], (u8 *)data, work->namePic);
    }
    Movie_Open(&work->movie[ANIM_RESULT], (u8 *)FILE(29), work->resultPic);
    if (gGameWork->flags & GAME_FLAG_TOUR) {
        Movie_SetRate(&work->movie[ANIM_RESULT], 60);
    }
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->voiceTexts = FILE(45);
            work->texts = FILE(44);
            break;
        case TOUR_CELL:
            work->voiceTexts = FILE(45);
            work->texts = FILE(44);
            break;
        case TOUR_DAI_TENKAICHI:
            work->voiceTexts = FILE(45);
            work->texts = FILE(44);
            work->texts2 = FILE(47);
            break;
    }
    work->names = FILE(1);
    work->forms = FILE(2);
    work->portraits = func_002B24C8(FILE(3), NULL, 0);
    for (i = 0; i < PORTRAITS; i++) {
        tex = PORTRAIT(i);
        FIX_TEX();
    }
    switch (TOUR->state.level) {
        case 0:
            work->place = (TourPlace *)(FILE(32) + 1);
            work->placeNum = *FILE(32);
            break;
        case 1:
            work->place = (TourPlace *)(FILE(34) + 1);
            work->placeNum = *FILE(34);
            break;
        case 2:
        case 3:
            work->place = (TourPlace *)(FILE(33) + 1);
            work->placeNum = *FILE(33);
            break;
    }
    work->src = (CharaEntry *)(FILE(4) + 1);
    work->srcNum = *FILE(4);
    work->item = (Item *)(FILE(43) + 1);
    work->param = (ItemParam *)(FILE(42) + 1);
    work->enemy = (TourEnemy *)(FILE(41) + 1);
}

/* Finds the winner of a match without a player by chance. */
void TourTable_DecidePair(TourBracket *work, s32 idx) {
    s32 winner = 0;

    if (!HasFlag(PAIR(idx).flags, PAIR_OVER) && !HasFlag(ENTRANT(PAIR(idx).entrant[0]).flags, ENTRANT_PLAYER) &&
        !HasFlag(ENTRANT(PAIR(idx).entrant[1]).flags, ENTRANT_PLAYER)) {
        if (ENTRANT(PAIR(idx).entrant[0]).flags & ENTRANT_OUT) {
        } else if (ENTRANT(PAIR(idx).entrant[1]).flags & ENTRANT_OUT) {
            winner = 1;
        } else {
            winner = rand() & 1;
            ENTRANT(PAIR(idx).entrant[winner ^ 1]).flags |= ENTRANT_OUT;
        }
        ENTRANT(PAIR(idx).entrant[winner]).place = PAIR(idx).place;
        if (PAIR(idx).flags & PAIR_TO_FIRST) {
            PAIR(PAIR(idx).next).entrant[0] = PAIR(idx).entrant[winner];
        } else if (PAIR(idx).flags & PAIR_TO_SECOND) {
            PAIR(PAIR(idx).next).entrant[1] = PAIR(idx).entrant[winner];
        }
        PAIR(idx).flags |= PAIR_OVER;
    }
}

/* How far the table is moved to the left for a match. */
s32 TourTable_GetScroll(s32 kind) {
    switch (kind) {
        case 0:
            return 0;
        case 1:
            return 80;
        case 2:
            return 196;
        case 3:
            return 312;
        case 4:
            return 428;
        case 5:
            return 512;
        case 6:
            return 138;
        case 7:
            return 370;
        case 8:
            return 22;
        case 9:
            return 484;
        case 10:
            return 256;
        case 11:
            return 66;
        case 12:
            return 182;
        case 13:
            return 124;
    }
    return 0;
}

#define SET_ENTRANTS(idx, a, b)  \
    PAIR(idx).entrant[0] = (a);  \
    PAIR(idx).entrant[1] = (b)
#define SET_LAST(idx, f, p, vs, x, win) \
    PAIR(idx).flags = (f);              \
    PAIR(idx).place = (p);              \
    PAIR(idx).vsMove = (vs);            \
    PAIR(idx).scroll = (x);             \
    PAIR(idx).winMove = (win)
#define SET_PAIR(idx, f, n, p, vs, x, win) \
    PAIR(idx).flags = (f);                 \
    PAIR(idx).next = (n);                  \
    PAIR(idx).place = (p);                 \
    PAIR(idx).vsMove = (vs);               \
    PAIR(idx).scroll = (x);                \
    PAIR(idx).winMove = (win)

/* The table of matches of each level. */
void TourTable_SetPairs(TourBracket *work) {
    memset(&work->pairs, 0, sizeof(TourPairs));
    switch (TOUR->state.level) {
        case 0:
            SET_ENTRANTS(0, 0, 1);
            SET_ENTRANTS(1, 2, 3);
            SET_ENTRANTS(2, 4, 5);
            SET_ENTRANTS(3, 6, 7);
            SET_PAIR(0, PAIR_TO_FIRST, 4, 8, 0, 0, 0);
            SET_PAIR(1, PAIR_TO_SECOND, 4, 9, 0, 0, 0);
            SET_PAIR(2, PAIR_TO_FIRST, 5, 10, 0, 0, 0);
            SET_PAIR(3, PAIR_TO_SECOND | PAIR_ROUND_END, 5, 11, 0, 0, 0);
            SET_PAIR(4, PAIR_TO_FIRST, 6, 12, 1, 0, 1);
            SET_PAIR(5, PAIR_TO_SECOND | PAIR_ROUND_END, 6, 13, 1, 0, 1);
            SET_LAST(6, PAIR_FINAL | PAIR_ROUND_END, 14, 2, 0, 2);
            break;
        case 1:
            SET_ENTRANTS(0, 0, 1);
            SET_ENTRANTS(1, 2, 3);
            SET_ENTRANTS(2, 4, 5);
            SET_ENTRANTS(3, 6, 7);
            SET_ENTRANTS(4, 8, 9);
            SET_ENTRANTS(5, 10, 11);
            SET_ENTRANTS(6, 12, 13);
            SET_ENTRANTS(7, 14, 15);
            SET_PAIR(0, PAIR_TO_FIRST, 8, 16, 0, 0, 0);
            SET_PAIR(1, PAIR_TO_SECOND, 8, 17, 0, 0, 0);
            SET_PAIR(2, PAIR_TO_FIRST, 9, 18, 0, 1, 0);
            SET_PAIR(3, PAIR_TO_SECOND, 9, 19, 0, 2, 0);
            SET_PAIR(4, PAIR_TO_FIRST, 10, 20, 0, 3, 0);
            SET_PAIR(5, PAIR_TO_SECOND, 10, 21, 0, 4, 0);
            SET_PAIR(6, PAIR_TO_FIRST, 11, 22, 0, 5, 0);
            SET_PAIR(7, PAIR_TO_SECOND | PAIR_ROUND_END, 11, 23, 0, 5, 0);
            SET_PAIR(8, PAIR_TO_FIRST, 12, 24, 1, 0, 1);
            SET_PAIR(9, PAIR_TO_SECOND, 12, 25, 1, 6, 1);
            SET_PAIR(10, PAIR_TO_FIRST, 13, 26, 1, 7, 1);
            SET_PAIR(11, PAIR_TO_SECOND | PAIR_ROUND_END, 13, 27, 1, 5, 1);
            SET_PAIR(12, PAIR_TO_FIRST, 14, 28, 2, 8, 2);
            SET_PAIR(13, PAIR_TO_SECOND | PAIR_ROUND_END, 14, 29, 2, 9, 2);
            SET_LAST(14, PAIR_FINAL | PAIR_ROUND_END, 30, 3, 10, 3);
            break;
        case 2:
        case 3:
            SET_ENTRANTS(0, 0, 1);
            SET_ENTRANTS(1, 2, 3);
            SET_ENTRANTS(2, 4, 5);
            SET_ENTRANTS(3, 6, 7);
            SET_ENTRANTS(4, 8, 9);
            SET_ENTRANTS(5, 10, 11);
            PAIR(11).entrant[0] = GUEST;
            SET_PAIR(0, PAIR_TO_FIRST, 6, 12, 0, 0, 0);
            SET_PAIR(1, PAIR_TO_SECOND, 6, 13, 0, 0, 0);
            SET_PAIR(2, PAIR_TO_FIRST, 7, 14, 0, 11, 0);
            SET_PAIR(3, PAIR_TO_SECOND, 7, 15, 0, 12, 0);
            SET_PAIR(4, PAIR_TO_FIRST, 8, 16, 0, 10, 0);
            SET_PAIR(5, PAIR_TO_SECOND | PAIR_ROUND_END, 8, 17, 0, 10, 0);
            SET_PAIR(6, PAIR_TO_FIRST, 9, 18, 1, 0, 1);
            SET_PAIR(7, PAIR_TO_SECOND, 9, 19, 1, 13, 1);
            SET_PAIR(8, PAIR_TO_SECOND | PAIR_ROUND_END, 10, 20, 1, 10, 1);
            SET_PAIR(9, PAIR_TO_FIRST | PAIR_ROUND_END, 10, 21, 2, 0, 2);
            SET_PAIR(10, PAIR_TO_SECOND | PAIR_ROUND_END, 11, 23, 4, 12, 4);
            SET_LAST(11, PAIR_FINAL | PAIR_ROUND_END, 24, 5, 0, 5);
            break;
    }
}

/* Whether no player is left. */
s32 TourTable_AreAllOut(TourBracket *work) {
    s32 i;

    for (i = 0; i < work->entrantNum; i++) {
        if (HasFlag(ENTRANT(i).flags, ENTRANT_PLAYER) && !(ENTRANT(i).flags & ENTRANT_OUT)) {
            break;
        }
    }
    return i == work->entrantNum;
}

/* Fills the places that the players leave free. */
void TourTable_ChooseEntrants(TourBracket *work) {
    s32 guest = -1;
    s32 guestEntry = -1;
    s32 i;
    s32 j;

    if (TOUR->state.level == 2) {
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                guest = rand() & 1 ? 8 : 11;
                guestEntry = guest == 8 ? 5 : 8;
                break;
            case TOUR_CELL:
                guest = 43;
                guestEntry = 40;
                break;
            case TOUR_DAI_TENKAICHI:
                guest = 99;
                guestEntry = 55;
                break;
        }
    } else if (TOUR->state.level == 3) {
        switch (TOUR->kind) {
            case TOUR_TENKAICHI:
                guest = rand() & 1 ? 85 : 88;
                guestEntry = guest == 85 ? 70 : 71;
                break;
            case TOUR_CELL:
                guest = 44;
                guestEntry = 40;
                break;
            case TOUR_DAI_TENKAICHI:
                guest = 103;
                guestEntry = 56;
                break;
        }
    } else {
        guest = -1;
    }
    for (i = 0; i < work->entrantNum; i++) {
        if (i < TOUR->state.players) {
            ENTRANT(i) = TOUR->state.entrants.entrant[i];
        } else {
            s32 entry;
            s32 chara;

            while (1) {
                entry = rand() % work->srcNum;
                if (entry >= ENTRIES) {
                    continue;
                }
                chara = work->src[entry].id;
                if (work->src[entry].num != 0) {
                    chara = work->src[entry].list[rand() % work->src[entry].num];
                }
                if (chara == CHARA_NONE || chara == CHARA_84 || chara == CHARA_98 || chara == CHARA_130 ||
                    chara == CHARA_LOCKED) {
                    continue;
                }
                break;
            }
            if (i > 0) {
                for (j = 0; j < i; j++) {
                    if (ENTRANT(j).chara == chara) {
                        break;
                    }
                }
                if (j != i) {
                    i--;
                    continue;
                }
            }
            if (TOUR->kind == TOUR_TENKAICHI && chara == CHARA_124) {
                i--;
            } else if (guest != -1 && guest == chara) {
                i--;
            } else {
                ENTRANT(i).chara = chara;
                ENTRANT(i).listIdx = entry;
            }
        }
    }
    if (guest != -1) {
        ENTRANT(GUEST).flags |= ENTRANT_4;
        ENTRANT(GUEST).chara = guest;
        ENTRANT(GUEST).listIdx = guestEntry;
        ENTRANT(GUEST).place = 22;
    }
}

/* Mixes the fighters; of two who meet first, a player stands on the left. */
void TourTable_Shuffle(TourBracket *work) {
    s32 num = work->entrantNum - (work->entrantNum == GUEST + 1);
    s32 i;

    for (i = 0; i < num; i++) {
        s32 other = rand() % num;
        TourEntrant entrant = ENTRANT(other);

        ENTRANT(other) = ENTRANT(i);
        ENTRANT(i) = entrant;
    }
    for (i = 0; i < num; i += 2) {
        if (!HasFlag(ENTRANT(i).flags, ENTRANT_PLAYER) && HasFlag(ENTRANT(i + 1).flags, ENTRANT_PLAYER)) {
            TourEntrant entrant = ENTRANT(i + 1);

            ENTRANT(i + 1) = ENTRANT(i);
            ENTRANT(i) = entrant;
        }
    }
    for (i = 0; i < num; i++) {
        ENTRANT(i).place = i;
    }
    for (i = 0; i < work->entrantNum; i++) {
    }
    for (i = 0; i < work->entrantNum; i++) {
    }
}

void TourTable_SetPortraits(TourBracket *work) {
    s32 chara;
    ScreenTex *tex;
    s32 i;

    switch (TOUR->state.level) {
        case 0: {
            s32 pic[8] = {3, 6, 7, 8, 9, 10, 11, 12};

            for (i = 0; i < work->entrantNum; i++) {
                chara = ENTRANT(i).chara;
                tex = PORTRAIT(chara);
                work->tablePic[pic[i]] = TEX_PICTURE(tex, 0);
            }
            break;
        }
        case 1: {
            s32 pic[16] = {5, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22};

            for (i = 0; i < work->entrantNum; i++) {
                chara = ENTRANT(i).chara;
                tex = PORTRAIT(chara);
                work->tablePic[pic[i]] = TEX_PICTURE(tex, 0);
            }
            break;
        }
        case 2:
        case 3: {
            s32 pic[13] = {4, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18};

            for (i = 0; i < work->entrantNum; i++) {
                chara = ENTRANT(i).chara;
                tex = PORTRAIT(chara);
                work->tablePic[pic[i]] = TEX_PICTURE(tex, 0);
            }
            break;
        }
    }
}

/* Decides the matches of the rounds up to now that no player takes part in. */
void TourTable_DecideOthers(TourBracket *work) {
    s32 i;
    s32 round = 0;

    for (i = 0; i < TOUR_PAIRS; i++) {
        if (HasFlag(ENTRANT(PAIR(i).entrant[0]).flags, ENTRANT_PLAYER) ||
            HasFlag(ENTRANT(PAIR(i).entrant[1]).flags, ENTRANT_PLAYER)) {
            if (PAIR(i).flags & PAIR_ROUND_END) {
                round++;
                if (work->round < round) {
                    break;
                }
            }
        } else {
            TourTable_DecidePair(work, i);
            if (PAIR(i).flags & PAIR_ROUND_END) {
                round++;
                if (work->round < round) {
                    break;
                }
            }
        }
    }
}

/* Goes on to the next match with a player. */
void TourTable_Next(TourBracket *work) {
    while (1) {
        if (MATCH.flags & PAIR_ROUND_END) {
            gGameWork->flags &= ~GAME_FLAG_TOUR_20;
            work->round++;
            if (work->round < work->rounds) {
                work->text = 101;
            }
        }
        work->match++;
        if (HasFlag(ENTRANT(MATCH.entrant[0]).flags, ENTRANT_PLAYER) ||
            HasFlag(ENTRANT(MATCH.entrant[1]).flags, ENTRANT_PLAYER)) {
            break;
        }
    }
}

void TourTable_DecideLast(TourBracket *work) {
    if (TOUR->state.level < 2) {
        return;
    }
    if (work->match == 8 && !HasFlag(PAIR(9).flags, PAIR_OVER) &&
        !HasFlag(ENTRANT(PAIR(9).entrant[0]).flags, ENTRANT_PLAYER) &&
        !HasFlag(ENTRANT(PAIR(9).entrant[1]).flags, ENTRANT_PLAYER)) {
        TourTable_DecidePair(work, 9);
    }
}

#define SET_WINNER(n, side)                                          \
    ENTRANT(MATCH.entrant[(n) ^ 1]).flags |= ENTRANT_OUT;            \
    work->winner = (n);                                              \
    work->flags |= BRACKET_10;                                       \
    if (TourTable_AreAllOut(work)) {                                 \
        work->flags |= BRACKET_4000;                                 \
    }                                                                \
    ENTRANT(MATCH.entrant[n]).health = result->unk30[side];          \
    ENTRANT(MATCH.entrant[(n) ^ 1]).flags ^= ENTRANT_OUT

/* Takes over how the battle ended; the player's side was the first one there. */
void TourTable_TakeResult(TourBracket *work) {
    BattleResult *result = &gBattle->result;

    if (result->flags & 1) {
        if (HasFlag(ENTRANT(MATCH.entrant[0]).flags, ENTRANT_PLAYER)) {
            SET_WINNER(0, 0);
        } else {
            SET_WINNER(1, 0);
        }
    } else if (result->flags & 2) {
        if (HasFlag(ENTRANT(MATCH.entrant[0]).flags, ENTRANT_PLAYER)) {
            SET_WINNER(1, 1);
        } else {
            SET_WINNER(0, 1);
        }
    }
    ENTRANT(MATCH.entrant[0]).flags &= ~ENTRANT_8;
    ENTRANT(MATCH.entrant[1]).flags &= ~ENTRANT_8;
    MATCH.flags |= PAIR_OVER;
}

/* Starts the movie in which the next two fighters meet. */
void TourTable_ShowVs(TourBracket *work) {
    Movie *movie = &work->movie[ANIM_VS];
    ScreenTex *tex;

    work->loadStep = LOAD_START;
    work->flags |= BRACKET_40;
    tex = PORTRAIT(ENTRANT(MATCH.entrant[0]).chara);
    work->vsPic[1] = TEX_PICTURE(tex, 0);
    tex = PORTRAIT(ENTRANT(MATCH.entrant[1]).chara);
    work->vsPic[4] = TEX_PICTURE(tex, 0);
    if (TOUR->state.level != 0) {
        work->scroll = -(f32)TourTable_GetScroll(MATCH.scroll);
        Movie_SetPos(&work->movie[ANIM_TABLE], work->scroll, 0);
    }
    ENTRANT(MATCH.entrant[0]).flags |= ENTRANT_8;
    ENTRANT(MATCH.entrant[1]).flags |= ENTRANT_8;
    Movie_SetRate(movie, 60);
    switch (MATCH.vsMove) {
        case 0:
            Movie_GotoLabel(movie, "fr_vs_action_1");
            break;
        case 1:
            Movie_GotoLabel(movie, "fr_vs_action_2");
            break;
        case 2:
            Movie_GotoLabel(movie, "fr_vs_action_3");
            break;
        case 3:
            Movie_GotoLabel(movie, "fr_vs_action_4");
            break;
        case 4:
            Movie_GotoLabel(movie, "fr_vs_action_5");
            break;
        case 5:
            Movie_GotoLabel(movie, "fr_vs_action_6");
            break;
    }
    Sound_Play(2, 3, 0x40, 0x40, 1);
    switch (TOUR->kind) {
        case TOUR_TENKAICHI:
            work->guidePic[8] = NULL;
            break;
        case TOUR_CELL:
        case TOUR_DAI_TENKAICHI:
            work->guidePic[5] = NULL;
            break;
    }
}

#define WIN_LABEL(n) \
    Movie_GotoLabel(movie, work->winner != 0 ? "fr_win_action_" n "R" : "fr_win_action_" n "L")

/* Starts the movie in which the winner moves on. */
void TourTable_ShowWin(TourBracket *work) {
    Movie *movie = &work->movie[ANIM_WIN];
    ScreenTex *tex;

    work->flags |= BRACKET_RESULT;
    tex = PORTRAIT(ENTRANT(MATCH.entrant[0]).chara);
    work->winPic[1] = TEX_PICTURE(tex, 0);
    tex = PORTRAIT(ENTRANT(MATCH.entrant[1]).chara);
    work->winPic[4] = TEX_PICTURE(tex, 0);
    if (TOUR->state.level != 0) {
        work->scroll = -(f32)TourTable_GetScroll(MATCH.scroll);
        Movie_SetPos(&work->movie[ANIM_TABLE], work->scroll, 0);
    }
    ENTRANT(MATCH.entrant[0]).flags |= ENTRANT_8;
    ENTRANT(MATCH.entrant[1]).flags |= ENTRANT_8;
    Movie_SetRate(movie, 60);
    switch (MATCH.winMove) {
        case 0:
            WIN_LABEL("1");
            break;
        case 1:
            WIN_LABEL("2");
            break;
        case 2:
            WIN_LABEL("3");
            break;
        case 3:
            WIN_LABEL("4");
            break;
        case 4:
            WIN_LABEL("5");
            break;
        case 5:
            WIN_LABEL("6");
            break;
    }
    Sound_Play(2, 3, 0x40, 0x40, 1);
}

/* Loads the big pictures of the next two fighters while the screen is shown. */
void TourTable_StepLoad(TourBracket *work) {
    s32 chara[2] = {0, 0};
    ScreenTex *tex;

    switch (work->loadStep) {
        case LOAD_START:
            chara[0] = ENTRANT(MATCH.entrant[0]).chara;
            chara[1] = ENTRANT(MATCH.entrant[1]).chara;
            File_QueueAdd(chara[0] + CHARA_FILE, work->unk8, 1);
            File_QueueAdd(chara[1] + CHARA_FILE, work->unkC, 0);
            File_QueueStep(1);
            work->loadStep = LOAD_WAIT;
            break;
        case LOAD_WAIT:
            if (File_QueueStep(0)) {
                work->loadStep = LOAD_UNPACK;
            }
            break;
        case LOAD_UNPACK: {
            s32 left = 0;
            s32 right = 0;

            func_002B24C8(work->unk8, work->unk10, 0);
            func_002B24C8(work->unkC, work->unk14, 0);
            switch (TOUR->kind) {
                case TOUR_TENKAICHI:
                    left = 7;
                    right = 8;
                    break;
                case TOUR_CELL:
                case TOUR_DAI_TENKAICHI:
                    left = 4;
                    right = 5;
                    break;
            }
            tex = work->unk10;
            FIX_TEX();
            work->namePic[left] = TEX_PICTURE(tex, 0);
            tex = work->unk14;
            FIX_TEX();
            work->namePic[right] = TEX_PICTURE(tex, 0);
            work->loadStep = 0;
            work->flags |= BRACKET_LOADED;
            break;
        }
    }
}

/* Loads them at once, for the end of a match. */
void TourTable_LoadPair(TourBracket *work) {
    s32 chara[2] = {0, 0};
    ScreenTex *tex;

    chara[0] = ENTRANT(MATCH.entrant[0]).chara;
    chara[1] = ENTRANT(MATCH.entrant[1]).chara;
    File_QueueAdd(chara[0] + CHARA_FILE, work->unk8, 1);
    File_QueueAdd(chara[1] + CHARA_FILE, work->unkC, 0);
    File_QueueStep(1);
    while (!File_QueueStep(0)) {
    }
    func_002B24C8(work->unk8, work->unk10, 0);
    func_002B24C8(work->unkC, work->unk14, 0);
    tex = work->unk10;
    FIX_TEX();
    work->resultPic[0] = TEX_PICTURE(tex, 0);
    tex = work->unk14;
    FIX_TEX();
    work->resultPic[1] = TEX_PICTURE(tex, 0);
}

s32 TourTable_IsFinal(TourBracket *work) {
    if ((TOUR->state.level == 0 && work->round == 2) || (TOUR->state.level == 1 && work->round == 3) ||
        (TOUR->state.level == 2 && work->round == 4) || (TOUR->state.level == 3 && work->round == 4)) {
        return 1;
    }
    return 0;
}

s32 TourTable_IsSemifinal(TourBracket *work) {
    if ((TOUR->state.level == 0 && work->round == 1) || (TOUR->state.level == 1 && work->round == 2) ||
        (TOUR->state.level == 2 && work->round == 3) || (TOUR->state.level == 3 && work->round == 3)) {
        return 1;
    }
    return 0;
}
