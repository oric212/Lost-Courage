#include "common.h"
#include "menu/option_screens.h"

/* The options of the sound: stereo or mono, three volumes and the language of the voices. */

#define TEXTURES 13
#define ENTRIES 6
#define ICONS 5
#define VOLUME_MAX 9
#define VOLUME_COLUMNS 5 /* of the small numbers in their picture */

/* OptionSound.cursor, and in `last` the entry that was open last */
#define ENTRY_SPEAKER 0
#define ENTRY_BGM 1
#define ENTRY_VOICE 2
#define ENTRY_SE 3
#define ENTRY_LANGUAGE 4
#define ENTRY_DEFAULTS 5

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    Movie movie;              /* 0x10 */
    ScreenTex *tex[TEXTURES]; /* 0x38 */
    MoviePic *picture[22];    /* 0x6C */
    s32 text;                 /* 0xC4 */
    s32 flags;
    s32 cursor;
    s32 choice; /* 0xD0: the value of the open entry */
    s32 last;
    s32 iconTime;
    s32 iconCell;
    s32 eye; /* 0xE0 */
    s32 mouth;
    Option option;   /* 0xE8 */
    u8 unk194[0x154]; /* as if the copy was meant to be larger */
    s32 isGreeted;   /* 0x2E8 */
    s32 ask;         /* ASK_* */
    s32 wait;        /* 0x2F0 */
    s32 answer;
} OptionSound; /* 0x2F8 */

/* OptionSound.flags */
#define SOUND_SPEAKER 1
#define SOUND_BGM 2
#define SOUND_VOICE 4
#define SOUND_SE 8
#define SOUND_LANGUAGE 0x10
#define SOUND_VOLUME (SOUND_BGM | SOUND_VOICE | SOUND_SE)
#define SOUND_OPEN (SOUND_SPEAKER | SOUND_VOLUME | SOUND_LANGUAGE)
#define SOUND_ASKS 0x20

OptionSound *gOptionSound = NULL;

/* Shows and speaks the text of the entry. */
void OptionSound_Say(void) {
    if (!(gOptionSound->flags & SOUND_OPEN)) {
        switch (gOptionSound->cursor) {
            case ENTRY_SPEAKER:
                gOptionSound->text = 0x1C;
                break;
            case ENTRY_BGM:
                gOptionSound->text = 0x1D;
                break;
            case ENTRY_VOICE:
                gOptionSound->text = 0x1E;
                break;
            case ENTRY_SE:
                gOptionSound->text = 0x20;
                break;
            case ENTRY_LANGUAGE:
                gOptionSound->text = 0x21;
                break;
            case ENTRY_DEFAULTS:
                gOptionSound->text = 0xC;
                break;
        }
    } else if (gOptionSound->flags & SOUND_VOICE) {
        gOptionSound->text = 0x1F;
    }
    ScreenVoice_Play(gOptionSound->voiceTexts, OPTION_VOICE, OPTION_VOICE_2ND, 0, gOptionSound->text);
}

#define SET_PICTURE(idx, texture, clut) gOptionSound->picture[idx] = TEX_PICTURE(gOptionSound->tex[texture], clut)

void OptionSound_Init(s32 part) {
    s32 i;

    gOptionSound = Mem_Alloc(sizeof(OptionSound));
    memset(gOptionSound, 0, sizeof(OptionSound));
    gOptionSound->file = ARCHIVE_PART(gOptionFile, part);
    gOptionSound->archive = func_002B24C8(gOptionSound->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 10, 1, 2, 3, 4, 5, 6, 9, 13, 8, 11, 12, 16 };

        TexFile_Fix(&gOptionSound->tex[i], ARCHIVE_PART(gOptionSound->archive, parts[i]),
                    ARCHIVE_PART(gOptionSound->archive, parts[i]));
    }
    SET_PICTURE(0, 7, 0);
    SET_PICTURE(1, 7, 0);
    SET_PICTURE(2, 7, 0);
    SET_PICTURE(3, 8, 0);
    SET_PICTURE(4, 8, 1);
    SET_PICTURE(5, 9, 0);
    SET_PICTURE(6, 5, 0);
    SET_PICTURE(7, 10, 0);
    SET_PICTURE(8, 1, 0);
    SET_PICTURE(9, 2, 0);
    SET_PICTURE(10, 10, 1);
    SET_PICTURE(11, 2, 1);
    SET_PICTURE(12, 3, 1);
    SET_PICTURE(13, 3, 0);
    SET_PICTURE(14, 11, 0);
    SET_PICTURE(15, 12, 0);
    SET_PICTURE(16, 4, 0);
    SET_PICTURE(17, 11, 1);
    SET_PICTURE(18, 4, 1);
    SET_PICTURE(19, 6, 2);
    SET_PICTURE(20, 6, 0);
    SET_PICTURE(21, 6, 1);
    Movie_Open(&gOptionSound->movie, (u8 *)ARCHIVE_PART(gOptionSound->archive, 7), gOptionSound->picture);
    Movie_SetRate(&gOptionSound->movie, 60);
    gOptionSound->texts = ARCHIVE_PART(gOptionSound->archive, 14);
    gOptionSound->voiceTexts = ARCHIVE_PART(gOptionSound->archive, 15);
    YesNo_Init(ARCHIVE_PART(gOptionSound->archive, 17), gOptionSound->texts);
    gOptionSound->option = *SAVED_OPTION;
    gOptionSound->text = -1;
}

void OptionSound_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < 1; i++) {
        Movie_Close(&gOptionSound->movie);
    }
    Mem_Free(gOptionSound->archive);
    Mem_Free(gOptionSound);
}

/* The line of the picture with the values: left and right for the speakers, below them yes and no for the language. */
#define SET_VALUE_TOP(value)                          \
    if (gOptionSound->flags & SOUND_SPEAKER) {        \
        rect.top = (value) * 64;                      \
    } else if (gOptionSound->flags & SOUND_LANGUAGE) { \
        rect.top = (value) == 0 ? 192 : 128;               \
    } else if (gOptionSound->last == ENTRY_SPEAKER) { \
        rect.top = (value) * 64;                      \
    } else if (gOptionSound->last == ENTRY_LANGUAGE) { \
        rect.top = (value) == 0 ? 192 : 128;               \
    }

void OptionSound_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gOptionSound->tex[0], 0, 0x80);
    movie = &gOptionSound->movie;
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gOptionSound->texts, gOptionSound->text, 0);
    Movie_FindClip(movie, "mc_Guide_eye_b", &ref);
    ScreenEye_Update(movie, &ref, &gOptionSound->eye, 1);
    Movie_FindClip(movie, "mc_Guide_mouth_b", &ref);
    ScreenMouth_Update(movie, &ref, &gOptionSound->mouth, 3);
    for (i = 0; i < ENTRIES; i++) {
        char name[32];

        sprintf(name, "mc_text_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        rect.left = 0;
        rect.top = i * 32;
        rect.right = 512;
        rect.bottom = rect.top + 32;
        Movie_SetClipRect(movie, &ref, &rect);
        if (gOptionSound->cursor == i) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    }
    {
        char icons[ICONS][32] = { "mc_icon_speaker", "mc_icon_bgm", "mc_icon_voice", "mc_icon_se", "mc_icon_jp" };

        for (i = 0; i < ICONS; i++) {
            Movie_FindClip(movie, icons[i], &ref);
            rect.left = 0;
            rect.top = i * 64;
            rect.right = 64;
            rect.bottom = rect.top + 64;
            if (!(gOptionSound->flags & SOUND_OPEN) && gOptionSound->cursor == i) {
                Movie_StepClipRect(movie, &ref, &gOptionSound->iconTime, &gOptionSound->iconCell, &rect, 4, 1, 6);
            } else {
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
    }
    {
        s32 x[ENTRIES] = { 0, -42, 0, 42, 0, 64 };
        s32 y[ENTRIES] = { 0, 38, 76, 114, 152, 218 };

        rect.left = 0;
        rect.top = gOptionSound->cursor * 32;
        rect.right = 512;
        rect.bottom = rect.top + 32;
        Movie_FindClip(movie, "mc_menu_text_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_menu_on", &ref);
        Movie_SetClipPos(movie, &ref, x[gOptionSound->cursor], y[gOptionSound->cursor]);
        if (gOptionSound->flags & SOUND_OPEN) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
        }
    }
    {
        /* The first name ends in a wide "l" (Shift JIS). */
        char names[2][32] = { "mc_smonoff_off_text_\202\214", "mc_smonoff_off_text_r" };

        for (i = 0; i < 2; i++) {
            rect.left = 0;
            SET_VALUE_TOP(i);
            rect.right = rect.left + 256;
            rect.bottom = rect.top + 64;
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (gOptionSound->choice == i) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    rect.left = 0;
    SET_VALUE_TOP(gOptionSound->choice);
    rect.right = rect.left + 256;
    rect.bottom = rect.top + 64;
    Movie_FindClip(movie, "mc_smonoff_on_text", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_smonoff_on", &ref);
    Movie_SetClipPos(movie, &ref, gOptionSound->choice * 182, 0);
    {
        s32 volume = 0;

        if (gOptionSound->flags & SOUND_VOLUME) {
            volume = gOptionSound->choice;
        } else if (gOptionSound->last == ENTRY_BGM) {
            volume = gOptionSound->option.sound.bgm;
        } else if (gOptionSound->last == ENTRY_VOICE) {
            volume = gOptionSound->option.sound.voice;
        } else if (gOptionSound->last == ENTRY_SE) {
            volume = gOptionSound->option.sound.se;
        }
        Movie_FindClip(movie, "mc_volume_dial", &ref);
        Movie_SetClipPos(movie, &ref, volume * 32, 0);
        rect.left = volume % 8 * 16;
        rect.top = volume / 8 * 32;
        rect.right = rect.left + 16;
        rect.bottom = rect.top + 32;
        Movie_FindClip(movie, "mc_volume_number", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_SetClipPos(movie, &ref, volume * 32, 0);
    }
    rect.left = 0;
    rect.top = gOptionSound->option.sound.mono ? 32 : 0;
    rect.right = 128;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_miniicon_speaker", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = 0;
    rect.top = gOptionSound->option.flags & OPTION_VOICE_2 ? 96 : 64;
    rect.right = 128;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_miniicon_jp", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = gOptionSound->option.sound.bgm % VOLUME_COLUMNS * 48;
    rect.top = gOptionSound->option.sound.bgm / VOLUME_COLUMNS * 32;
    rect.right = rect.left + 48;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_miniicon_bgm", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = gOptionSound->option.sound.voice % VOLUME_COLUMNS * 48;
    rect.top = gOptionSound->option.sound.voice / VOLUME_COLUMNS * 32 + 64;
    rect.right = rect.left + 48;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_miniicon_voice", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = gOptionSound->option.sound.se % VOLUME_COLUMNS * 48;
    rect.top = gOptionSound->option.sound.se / VOLUME_COLUMNS * 32;
    rect.right = rect.left + 48;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_miniicon_se", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    for (i = 0; i < 1; i++) {
        Movie_Draw(&gOptionSound->movie);
    }
}

void OptionSound_Step(void) {
    s32 i;

    for (i = 0; i < 1; i++) {
        Movie_Step(&gOptionSound->movie);
    }
}

#define CLOSE_ENTRY(bit, entry, label, se)                  \
    gOptionSound->flags &= ~(bit);                          \
    PLAY_SE(se);                                            \
    Movie_GotoLabel(&gOptionSound->movie, label);           \
    gOptionSound->last = (entry)

void OptionSound_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gOptionSound->movie)) {
        return;
    }
    if (gOptionSound->flags & SOUND_ASKS) {
        if (gOptionSound->ask != ASK_OVER) {
            return;
        }
        if (gOptionSound->answer > 0) {
            gOptionSound->option.sound.mono = 0;
            gOptionSound->option.sound.bgm = VOLUME_MAX;
            gOptionSound->option.sound.voice = VOLUME_MAX;
            gOptionSound->option.sound.se = VOLUME_MAX;
            gOptionSound->option.flags |= OPTION_VOICE_2;
            SAVED_OPTION->sound = gOptionSound->option.sound;
            SAVED_OPTION->flags = gOptionSound->option.flags;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            ScreenOption_Apply();
            gOptionSound->flags ^= SOUND_ASKS;
        } else {
            gOptionSound->flags ^= SOUND_ASKS;
        }
    } else if (gOptionSound->flags & SOUND_SPEAKER) {
        if (gPad[0].repeat & PAD_RIGHT) {
            if (++gOptionSound->choice >= 2) {
                gOptionSound->choice = 0;
            }
            PLAY_SE(SE_MOVE);
            SAVED_OPTION->sound.mono = gOptionSound->choice;
            Sound_SetStereo(SAVED_OPTION->sound.mono ^ 1);
        } else if (gPad[0].repeat & PAD_LEFT) {
            if (--gOptionSound->choice < 0) {
                gOptionSound->choice = 1;
            }
            PLAY_SE(SE_MOVE);
            SAVED_OPTION->sound.mono = gOptionSound->choice;
            Sound_SetStereo(SAVED_OPTION->sound.mono ^ 1);
        } else if (gPad[0].pressed & PAD_CROSS) {
            gOptionSound->option.sound.mono = gOptionSound->choice;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            CLOSE_ENTRY(SOUND_SPEAKER, ENTRY_SPEAKER, "fr_speaker_out", SE_OK);
            SAVED_OPTION->sound.mono = gOptionSound->choice;
            Sound_SetStereo(SAVED_OPTION->sound.mono ^ 1);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            CLOSE_ENTRY(SOUND_SPEAKER, ENTRY_SPEAKER, "fr_speaker_out", SE_BACK);
            SAVED_OPTION->sound.mono = gOptionSound->option.sound.mono;
            gOptionSound->choice = gOptionSound->option.sound.mono;
            Sound_SetStereo(SAVED_OPTION->sound.mono ^ 1);
        }
    } else if (gOptionSound->flags & SOUND_BGM) {
        if (gPad[0].repeat & PAD_RIGHT) {
            if (++gOptionSound->choice > VOLUME_MAX) {
                gOptionSound->choice = VOLUME_MAX;
            } else {
                PLAY_SE(SE_MOVE);
            }
            SAVED_OPTION->sound.bgm = gOptionSound->choice;
            Bgm_UpdateVolume();
        } else if (gPad[0].repeat & PAD_LEFT) {
            if (--gOptionSound->choice < 0) {
                gOptionSound->choice = 0;
            } else {
                PLAY_SE(SE_MOVE);
            }
            SAVED_OPTION->sound.bgm = gOptionSound->choice;
            Bgm_UpdateVolume();
        } else if (gPad[0].pressed & PAD_CROSS) {
            gOptionSound->option.sound.bgm = gOptionSound->choice;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            CLOSE_ENTRY(SOUND_BGM, ENTRY_BGM, "fr_volume_out", SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            CLOSE_ENTRY(SOUND_BGM, ENTRY_BGM, "fr_volume_out", SE_BACK);
            SAVED_OPTION->sound.bgm = gOptionSound->option.sound.bgm;
            Bgm_UpdateVolume();
        }
    } else if (gOptionSound->flags & SOUND_VOICE) {
        if (gPad[0].repeat & PAD_RIGHT) {
            if (++gOptionSound->choice > VOLUME_MAX) {
                gOptionSound->choice = VOLUME_MAX;
            } else {
                PLAY_SE(SE_MOVE);
                SAVED_OPTION->sound.voice = gOptionSound->choice;
                OptionSound_Say();
            }
        } else if (gPad[0].repeat & PAD_LEFT) {
            if (--gOptionSound->choice < 0) {
                gOptionSound->choice = 0;
            } else {
                PLAY_SE(SE_MOVE);
                SAVED_OPTION->sound.voice = gOptionSound->choice;
                OptionSound_Say();
            }
        } else if (gPad[0].pressed & PAD_CROSS) {
            gOptionSound->option.sound.voice = gOptionSound->choice;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            CLOSE_ENTRY(SOUND_VOICE, ENTRY_VOICE, "fr_volume_out", SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            CLOSE_ENTRY(SOUND_VOICE, ENTRY_VOICE, "fr_volume_out", SE_BACK);
            SAVED_OPTION->sound.voice = gOptionSound->option.sound.voice;
        }
    } else if (gOptionSound->flags & SOUND_SE) {
        if (gPad[0].repeat & PAD_RIGHT) {
            if (++gOptionSound->choice > VOLUME_MAX) {
                gOptionSound->choice = VOLUME_MAX;
            } else {
                PLAY_SE(SE_MOVE);
            }
            SAVED_OPTION->sound.se = gOptionSound->choice;
        } else if (gPad[0].repeat & PAD_LEFT) {
            if (--gOptionSound->choice < 0) {
                gOptionSound->choice = 0;
            } else {
                PLAY_SE(SE_MOVE);
            }
            SAVED_OPTION->sound.se = gOptionSound->choice;
        } else if (gPad[0].pressed & PAD_CROSS) {
            gOptionSound->option.sound.se = gOptionSound->choice;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            CLOSE_ENTRY(SOUND_SE, ENTRY_SE, "fr_volume_out", SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gOptionSound->flags &= ~SOUND_SE;
            SAVED_OPTION->sound.se = gOptionSound->option.sound.se;
            PLAY_SE(SE_BACK);
            Movie_GotoLabel(&gOptionSound->movie, "fr_volume_out");
            gOptionSound->last = ENTRY_SE;
        }
    } else if (gOptionSound->flags & SOUND_LANGUAGE) {
        if (gPad[0].repeat & (PAD_LEFT | PAD_RIGHT)) {
            if (gOptionSound->choice) {
                gOptionSound->choice = 0;
            } else {
                gOptionSound->choice = 1;
            }
            if (gOptionSound->choice) {
                SAVED_OPTION->flags &= ~OPTION_VOICE_2;
            } else {
                SAVED_OPTION->flags |= OPTION_VOICE_2;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            if (gOptionSound->choice) {
                gOptionSound->option.flags &= ~OPTION_VOICE_2;
            } else {
                gOptionSound->option.flags |= OPTION_VOICE_2;
            }
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            CLOSE_ENTRY(SOUND_LANGUAGE, ENTRY_LANGUAGE, "fr_jpvoice_out", SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gOptionSound->flags &= ~SOUND_LANGUAGE;
            PLAY_SE(SE_BACK);
            SAVED_OPTION->flags = gOptionSound->option.flags;
            Movie_GotoLabel(&gOptionSound->movie, "fr_jpvoice_out");
            gOptionSound->last = ENTRY_LANGUAGE;
        }
    } else if (gPad[0].repeat & PAD_UP) {
        if (--gOptionSound->cursor < 0) {
            gOptionSound->cursor = ENTRIES - 1;
        }
        PLAY_SE(SE_MOVE);
        OptionSound_Say();
    } else if (gPad[0].repeat & PAD_DOWN) {
        if (++gOptionSound->cursor >= ENTRIES) {
            gOptionSound->cursor = 0;
        }
        PLAY_SE(SE_MOVE);
        OptionSound_Say();
    } else if (gPad[0].pressed & PAD_CROSS) {
        switch (gOptionSound->cursor) {
            case ENTRY_SPEAKER:
                gOptionSound->flags |= SOUND_SPEAKER;
                gOptionSound->choice = gOptionSound->option.sound.mono;
                Movie_GotoLabel(&gOptionSound->movie, "fr_speaker_in");
                break;
            case ENTRY_BGM:
                gOptionSound->flags |= SOUND_BGM;
                gOptionSound->choice = gOptionSound->option.sound.bgm;
                Movie_GotoLabel(&gOptionSound->movie, "fr_volume_in");
                break;
            case ENTRY_VOICE:
                gOptionSound->flags |= SOUND_VOICE;
                gOptionSound->choice = gOptionSound->option.sound.voice;
                Movie_GotoLabel(&gOptionSound->movie, "fr_volume_in");
                OptionSound_Say();
                break;
            case ENTRY_SE:
                gOptionSound->flags |= SOUND_SE;
                gOptionSound->choice = gOptionSound->option.sound.se;
                Movie_GotoLabel(&gOptionSound->movie, "fr_volume_in");
                break;
            case ENTRY_LANGUAGE:
                gOptionSound->flags |= SOUND_LANGUAGE;
                gOptionSound->choice = !(gOptionSound->option.flags & OPTION_VOICE_2);
                Movie_GotoLabel(&gOptionSound->movie, "fr_jpvoice_in");
                break;
            case ENTRY_DEFAULTS:
                gOptionSound->flags |= SOUND_ASKS;
                gOptionSound->ask = ASK_OPEN;
                YesNo_SetSmall(0);
                YesNo_Move(0);
                YesNo_SetChoice(1);
                gOptionSound->answer = 0;
                break;
        }
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        *SAVED_OPTION = gOptionSound->option;
        *isOn = 0;
        ScreenFade_Out(0, 0, 0);
        PLAY_SE(SE_BACK);
    }
}

/* The question whether to go back to the values at the start. */
void OptionSound_Ask(void) {
    if (gOptionSound->ask == ASK_OVER) {
        return;
    }
    switch (gOptionSound->ask) {
        case ASK_OPEN:
            YesNo_SetQuestion(1);
            YesNo_Move(0);
            if (gOptionSound->answer > 0) {
                if (--gOptionSound->wait < 0) {
                    gOptionSound->wait = ASK_WAIT;
                    gOptionSound->ask = ASK_CLOSE;
                }
            } else if (gOptionSound->answer < 0) {
                YesNo_SetChoice(1);
                gOptionSound->wait = ASK_WAIT;
                gOptionSound->ask = ASK_CLOSE;
            } else {
                gOptionSound->answer = YesNo_Control(0);
                gOptionSound->wait = ASK_WAIT_ANSWER;
            }
            break;
        case ASK_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            YesNo_Control(0);
            gOptionSound->ask = ASK_CLOSING;
            break;
        case ASK_CLOSING:
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gOptionSound->ask = ASK_OVER;
            }
            break;
    }
    YesNo_SetMessage(MSG_DEFAULTS);
    YesNo_Draw(1);
}

s32 OptionSound_Run(s32 part) {
    s32 isOn = 1;

    OptionSound_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        OptionSound_Step();
        OptionSound_Draw();
        Text_Draw();
        OptionSound_Ask();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && gOptionSound->isGreeted == 0 && Movie_TakesPad(&gOptionSound->movie)) {
            gOptionSound->isGreeted = 1;
            OptionSound_Say();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gOptionSound->ask == ASK_OVER) {
            OptionSound_Control(&isOn);
        }
    }
    OptionSound_Term();
    VifList_Reset();
    return isOn;
}
