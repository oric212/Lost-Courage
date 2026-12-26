#include "common.h"
#include "menu/guide.h"
#include "screen/screen_line.h"
#include "sys/spu_mem.h"

/* The mode with things to look up, and its menu: characters, pages of text, music. */

#define ENTRIES 3
#define MOVIES 2
#define GUIDE_FILE 10   /* number of the archive, counted from gGameWork->fileBase */
#define GUIDE_BANK 0x33CD /* sound effects */

/* The moving pictures. */
enum { MOVIE_BACK, MOVIE_MENU };

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *guideTexts;
    u32 *voiceTexts;
    Movie movie[MOVIES];      /* 0x10 */
    ScreenTex *back;          /* 0x60 */
    MoviePic *picture[12];    /* 0x64 */
    MoviePic *pictureBack[1]; /* 0x94 */
    s32 flags;                /* 0x98 */
    s32 cursor;
    s32 line; /* 0xA0: what the guide says; 0 is the greeting */
    s32 time;
    s32 isGreeted;
    s32 eye;
    s32 mouth;    /* 0xB0 */
    s32 iconTime; /* the chosen entry's icon moves */
    s32 iconCell;
    s32 bgmWait;
} GuideMenu; /* 0xC0 */

/* GuideMenu.flags */
#define MENU_CHOSEN 1 /* guess */
#define MENU_LEAVE 2

s32 GuideMode_Run(void) {
    s32 isOn = 0;
    s32 isDone = 0;
    s32 ret = 1;

    if (gGuideFile == NULL) {
        File_LoadStep(gGameWork->fileBase + GUIDE_FILE, NULL, 1);
        while ((gGuideFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    func_00298158(0);
    Bgm_Play(GUIDE_BGM);
    SpuMem_Push();
    Sound_LoadBank(GUIDE_BANK, NULL);
    do {
        switch (gGameWork->unk1C) {
            case GUIDE_KIND_MENU:
                isOn = GuideMenu_Run(1);
                if (!isOn) {
                    gGameWork->unk1C = MENU_MODE_MAIN;
                    ret = 0;
                    isDone = 1;
                }
                break;
            case GUIDE_KIND_CHARA:
                isOn = CharaGuide_Run(2);
                if (!isOn) {
                    gGameWork->unk1C = GUIDE_KIND_MENU;
                }
                break;
            case GUIDE_KIND_TEXT:
                isOn = TextGuide_Run(3);
                if (!isOn) {
                    gGameWork->unk1C = GUIDE_KIND_MENU;
                }
                break;
            case GUIDE_KIND_SOUND:
                Adx_StopAll();
                isOn = SoundTest_Run(4);
                if (!isOn) {
                    gGameWork->unk1C = GUIDE_KIND_MENU;
                    Bgm_Play(GUIDE_BGM);
                }
                break;
            case GUIDE_KIND_2F:
                if (!isOn) {
                    gGameWork->unk1C = GUIDE_KIND_CHARA;
                }
                break;
        }
    } while (!isDone);
    Adx_StopAll();
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gGuideFile);
    gGuideFile = NULL;
    return ret;
}

GuideMenu *gGuideMenu = NULL;

#define SAY() ScreenVoice_Play(gGuideMenu->voiceTexts, GUIDE_VOICE, GUIDE_VOICE_2, 0, gGuideMenu->line)

#define PART(n) ARCHIVE_PART(gGuideMenu->archive, n)
#define LOAD_TEX(part)             \
    tex = (ScreenTex *)PART(part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void GuideMenu_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;

    gGuideMenu = Mem_Alloc(sizeof(GuideMenu));
    memset(gGuideMenu, 0, sizeof(GuideMenu));
    gGuideMenu->file = ARCHIVE_PART(gGuideFile, part);
    gGuideMenu->archive = func_002B24C8(gGuideMenu->file, NULL, 0);
    LOAD_TEX(2);
    gGuideMenu->back = tex;
    LOAD_TEX(11);
    gGuideMenu->picture[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gGuideMenu->picture[9] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gGuideMenu->picture[7] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gGuideMenu->picture[11] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gGuideMenu->picture[8] = TEX_PICTURE(tex, 0);
    gGuideMenu->picture[10] = TEX_PICTURE(tex, 1);
    LOAD_TEX(10);
    gGuideMenu->picture[6] = TEX_PICTURE(tex, 0);
    LOAD_TEX(13);
    ScreenLine_Init(PART(17), TEX_PICTURE(tex, 0));
    LOAD_TEX(12);
    gGuideMenu->picture[4] = TEX_PICTURE(tex, 0);
    gGuideMenu->picture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(6);
    gGuideMenu->picture[1] = TEX_PICTURE(tex, 0);
    gGuideMenu->picture[2] = TEX_PICTURE(tex, 0);
    gGuideMenu->picture[3] = TEX_PICTURE(tex, 0);
    movie = &gGuideMenu->movie[MOVIE_MENU];
    Movie_Open(movie, (u8 *)PART(1), gGuideMenu->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(4);
    gGuideMenu->pictureBack[0] = TEX_PICTURE(tex, 0);
    movie = &gGuideMenu->movie[MOVIE_BACK];
    Movie_Open(movie, (u8 *)PART(5), gGuideMenu->pictureBack);
    Movie_SetRate(movie, 60);
    gGuideMenu->voiceTexts = PART(16);
    gGuideMenu->guideTexts = PART(15);
    gGuideMenu->line = 0;
    gGuideMenu->cursor = gGameWork->unk4C4;
}

void GuideMenu_Term(void) {
    s32 i;

    ScreenBgm_Stop();
    ScreenLine_Term();
    for (i = 0; i < MOVIES; i++) {
        Movie_Close(&gGuideMenu->movie[i]);
    }
    Mem_Free(gGuideMenu->archive);
    Mem_Free(gGuideMenu);
}

void GuideMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gGuideMenu->back, 0, 0x80);
    movie = &gGuideMenu->movie[MOVIE_MENU];
    Movie_FindClip(movie, "mcGuideEye", &ref);
    ScreenEye_Update(movie, &ref, &gGuideMenu->eye, 1);
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Update(movie, &ref, &gGuideMenu->mouth, 3);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gGuideMenu->guideTexts, gGuideMenu->line, 1);
    {
        char names[ENTRIES][0x40] = { "mc_menutext_off_zukan", "mc_menutext_off_text", "mc_menutext_off_sound" };

        for (i = 0; i < ENTRIES; i++) {
            rect.top = i * 32;
            rect.bottom = rect.top + 32;
            rect.left = 0;
            rect.right = 256;
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (gGuideMenu->cursor == i) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
        rect.top = gGuideMenu->cursor * 64;
        rect.bottom = rect.top + 64;
        rect.left = 0;
        rect.right = 256;
        Movie_FindClip(movie, "mc_menutext_onanime", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        {
            MovieRect icon = { 0, 0, 64, 64, 0 };
            s32 cells[ENTRIES] = { 6, 6, 4 };

            icon.top = gGuideMenu->cursor * 64;
            icon.bottom = icon.top + 64;
            icon.left = 0;
            icon.right = 64;
            Movie_FindClip(movie, "mc_menuicon_onanime", &ref);
            Movie_StepClipRect(movie, &ref, &gGuideMenu->iconTime, &gGuideMenu->iconCell, &icon,
                               cells[gGuideMenu->cursor], 1, 6);
            Movie_FindClip(movie, "mc_menu_on", &ref);
            Movie_SetClipPos(movie, &ref, 0, gGuideMenu->cursor * 58);
            {
                char badges[ENTRIES][0x40] = { "mc_badge_off_zukan", "mc_badge_off_text", "mc_badge_off_sound" };

                for (i = 0; i < ENTRIES; i++) {
                    Movie_FindClip(movie, badges[i], &ref);
                    Movie_ChangeClip(movie, &ref, i == gGuideMenu->cursor ? MOVIE_CLIP_HIDE : MOVIE_CLIP_SHOW);
                }
                {
                    char icons[ENTRIES][0x40] = { "mc_menuicon_off_zukan", "mc_menuicon_off_text",
                                                  "mc_menuicon_off_sound" };

                    for (i = 0; i < ENTRIES; i++) {
                        rect.top = i * 64;
                        rect.bottom = rect.top + 64;
                        rect.left = 0;
                        rect.right = 64;
                        Movie_FindClip(movie, icons[i], &ref);
                        Movie_SetClipRect(movie, &ref, &rect);
                        Movie_ChangeClip(movie, &ref, i == gGuideMenu->cursor ? MOVIE_CLIP_HIDE : MOVIE_CLIP_SHOW);
                    }
                }
            }
        }
    }
    for (i = 0; i < MOVIES; i++) {
        Movie_Draw(&gGuideMenu->movie[i]);
    }
    ScreenLine_Step();
}

/* Shows and speaks the text of the chosen entry. */
void GuideMenu_Say(void) {
    gGuideMenu->line = gGuideMenu->cursor + 1;
    SAY();
    gGuideMenu->iconTime = 0;
    gGuideMenu->iconCell = 0;
}

void GuideMenu_Step(void) {
    s32 i;

    if (gGuideMenu->line == 0 && gGuideMenu->isGreeted && Voice_GetStat() == VOICE_IS_OVER) {
        gGuideMenu->line = gGuideMenu->cursor + 1;
        SAY();
    }
    if (--gGuideMenu->bgmWait < 0) {
        ScreenBgm_Play(4, -80);
        gGuideMenu->bgmWait = rand() % 3600 + 1800;
    }
    for (i = 0; i < MOVIES; i++) {
        Movie_Step(&gGuideMenu->movie[i]);
    }
}

void GuideMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gGuideMenu->movie[MOVIE_MENU])) {
        return;
    }
    if (gPad[0].repeat & PAD_UP) {
        gGuideMenu->cursor--;
        if (gGuideMenu->cursor < 0) {
            gGuideMenu->cursor = ENTRIES - 1;
        }
        GuideMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        gGuideMenu->cursor++;
        if (gGuideMenu->cursor >= ENTRIES) {
            gGuideMenu->cursor = 0;
        }
        GuideMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_CROSS) {
        gGuideMenu->flags |= MENU_CHOSEN;
        gGuideMenu->flags |= MENU_LEAVE;
        gGuideMenu->time = MENU_LEAVE_TIME;
        switch (gGuideMenu->cursor) {
            case 0:
                Movie_GotoLabel(&gGuideMenu->movie[MOVIE_MENU], "fr_menu_chrsel");
                gGameWork->unk1C = GUIDE_KIND_CHARA;
                break;
            case 1:
                Movie_GotoLabel(&gGuideMenu->movie[MOVIE_MENU], "fr_menu_text");
                gGameWork->unk1C = GUIDE_KIND_TEXT;
                break;
            case 2:
                Movie_GotoLabel(&gGuideMenu->movie[MOVIE_MENU], "fr_menu_sound");
                gGameWork->unk1C = GUIDE_KIND_SOUND;
                break;
        }
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        ScreenFade_Out(0, 0, 0);
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

s32 GuideMenu_Run(s32 part) {
    s32 isOn = 1;

    GuideMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        GuideMenu_Step();
        GuideMenu_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gGuideMenu->isGreeted && Movie_TakesPad(&gGuideMenu->movie[MOVIE_MENU])) {
            gGuideMenu->isGreeted = 1;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (!isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gGuideMenu->flags & MENU_LEAVE) {
            if (gGuideMenu->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                gGameWork->unk4C4 = gGuideMenu->cursor;
            }
        } else {
            GuideMenu_Control(&isOn);
        }
    }
    GuideMenu_Term();
    VifList_Reset();
    return isOn;
}
