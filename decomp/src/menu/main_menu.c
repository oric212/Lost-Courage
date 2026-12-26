#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "menu/main_menu.h"
#include "menu/menu_files.h"
#include "screen/screen_line.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The main menu: a wheel of ten entries, five of them on the screen, and two guides who speak in turn. */

#define ENTRIES 10
#define LINES 5
#define GUIDES 2

/* The moving pictures. */
enum { ANIM_BACK, ANIM_MENU, ANIM_GUIDE, ANIMS };

/* Texts of the guide; behind the greeting one for each entry. */
#define TEXT_GREETING 8
#define TEXT_ENTRY 9

typedef struct {
    void *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    Movie movie[ANIMS];         /* 0x10 */
    MoviePic *pictureMenu[7];   /* 0x88 */
    MoviePic *pictureBack[8];   /* 0xA4 */
    MoviePic *pictureGuide[8];  /* 0xC4 */
    s32 flags;                  /* 0xE4 */
    s32 cursor;                 /* 0xE8 */
    s32 text;
    s32 top;                    /* 0xF0: the first entry on the screen, two before the chosen one */
    s32 guide;                  /* who speaks */
    s32 time;
    s32 isGreeted;
    s32 iconTime;               /* 0x100: the chosen entry's icon moves */
    s32 iconCell;
    f32 scroll[2];              /* 0x108: of the background's two layers */
    s32 eye[GUIDES];            /* 0x110 */
    s32 mouth[GUIDES];
} MainMenu; /* 0x120 */

/* MainMenu.flags */
#define MENU_CHOSEN 1 /* guess */
#define MENU_LEAVE 2

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

MainMenu *gMainMenu = NULL;

s64 func_00339410(void);
void Text_Draw(void);
void Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenEye_Init(s32 *frame);
void ScreenEye_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Reset(Movie *movie, MovieRef *ref, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gMainMenu->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

#define SAY() ScreenVoice_Play(gMainMenu->voiceTexts, 0x36DC, 0x3AF5, 0, gMainMenu->text)

/* The guides take turns with the entries. */
#define SAY_ENTRY()                                        \
    gMainMenu->text = gMainMenu->cursor + TEXT_ENTRY;      \
    gMainMenu->guide = !(gMainMenu->cursor & 1);           \
    SAY()

#define SET_TOP()                              \
    gMainMenu->top = gMainMenu->cursor - 2;    \
    if (gMainMenu->top < 0) {                  \
        gMainMenu->top += ENTRIES;             \
    }

void MainMenu_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    s32 i;

    if (gMenuFile == NULL) {
        File_LoadStep(gGameWork->fileBase + 1, NULL, 1);
        while ((gMenuFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    gMainMenu = Mem_Alloc(sizeof(MainMenu));
    memset(gMainMenu, 0, sizeof(MainMenu));
    gMainMenu->file = ARCHIVE_PART(gMenuFile, part);
    gMainMenu->archive = func_002B24C8(gMainMenu->file, NULL, 0);
    srand((s32)func_00339410());
    LOAD_TEX(20);
    ScreenLine_Init(ARCHIVE_PART(gMainMenu->archive, 23), TEX_PICTURE(tex, 0));
    LOAD_TEX(14);
    gMainMenu->pictureMenu[1] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureMenu[2] = TEX_PICTURE(tex, 1);
    LOAD_TEX(13);
    gMainMenu->pictureMenu[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gMainMenu->pictureMenu[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gMainMenu->pictureMenu[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(10);
    gMainMenu->pictureMenu[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(2);
    gMainMenu->pictureMenu[6] = TEX_PICTURE(tex, 0);
    movie = &gMainMenu->movie[ANIM_MENU];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gMainMenu->archive, 1), gMainMenu->pictureMenu);
    Movie_SetRate(movie, 60);
    LOAD_TEX(22);
    gMainMenu->pictureGuide[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gMainMenu->pictureGuide[7] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureGuide[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(17);
    gMainMenu->pictureGuide[2] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureGuide[3] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureGuide[4] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureGuide[5] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureGuide[6] = TEX_PICTURE(tex, 0);
    movie = &gMainMenu->movie[ANIM_GUIDE];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gMainMenu->archive, 18), gMainMenu->pictureGuide);
    Movie_SetRate(movie, 60);
    LOAD_TEX(4);
    gMainMenu->pictureBack[1] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureBack[5] = TEX_PICTURE(tex, 1);
    LOAD_TEX(5);
    gMainMenu->pictureBack[6] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureBack[7] = TEX_PICTURE(tex, 1);
    LOAD_TEX(6);
    gMainMenu->pictureBack[2] = TEX_PICTURE(tex, 2);
    gMainMenu->pictureBack[3] = TEX_PICTURE(tex, 0);
    gMainMenu->pictureBack[4] = TEX_PICTURE(tex, 1);
    LOAD_TEX(7);
    gMainMenu->pictureBack[0] = TEX_PICTURE(tex, 0);
    movie = &gMainMenu->movie[ANIM_BACK];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gMainMenu->archive, 3), gMainMenu->pictureBack);
    Movie_SetRate(movie, 60);
    gMainMenu->voiceTexts = ARCHIVE_PART(gMainMenu->archive, 16);
    gMainMenu->texts = ARCHIVE_PART(gMainMenu->archive, 19);
    gMainMenu->cursor = gGameWork->unk28;
    SET_TOP();
    gMainMenu->text = TEXT_GREETING;
    gMainMenu->guide = 0;
    for (i = 0; i < GUIDES; i++) {
        ScreenEye_Init(&gMainMenu->eye[i]);
    }
}

void MainMenu_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gMainMenu->movie[i]);
    }
    Mem_Free(gMainMenu->archive);
    Mem_Free(gMainMenu);
}

void MainMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 line;
    s32 i;

    movie = &gMainMenu->movie[ANIM_MENU];
    rect = (MovieRect){ 0, 0, 64, 64, 0 };
    {
        s32 cells[ENTRIES] = { 5, 4, 5, 3, 7, 8, 4, 6, 8, 7 };

        Movie_FindClip(movie, "mc_menuicon_onanime", &ref);
        Movie_SetClipClut(movie, &ref, gMainMenu->cursor);
        if (gMainMenu->cursor == 3) {
            Movie_StepClipRect(movie, &ref, &gMainMenu->iconTime, &gMainMenu->iconCell, &rect, cells[3], 1, 7);
        } else {
            Movie_StepClipRect(movie, &ref, &gMainMenu->iconTime, &gMainMenu->iconCell, &rect,
                               cells[gMainMenu->cursor], 1, 6);
        }
    }
    rect = (MovieRect){ 0, 0, 512, 64, 0 };
    line = gMainMenu->cursor % 4;
    rect.top = line * 64;
    rect.bottom = rect.top + 64;
    Movie_FindClip(movie, "mc_menutext_onanime", &ref);
    Movie_SetClipClut(movie, &ref, gMainMenu->cursor / 4);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        MovieRect other = { 0, 32, 32, 64, 0 };

        Movie_FindClip(movie, "mc_yaji_down", &ref);
        Movie_SetClipRect(movie, &ref, &other);
        {
            char names[LINES][0x80] = { "mc_menu_off_up2", "mc_menu_off_up1", "mc_menu_off_center", "mc_menu_off_down1",
                                        "mc_menu_off_down2" };

            rect = (MovieRect){ 0, 0, 512, 64, 0 };
            for (i = 0; i < LINES; i++) {
                s32 entry = (gMainMenu->top + i) % ENTRIES;
                s32 clut;

                line = entry % 4;
                clut = entry / 4;
                rect.top = line * 64;
                rect.bottom = rect.top + 64;
                Movie_FindClip(movie, names[i], &ref);
                Movie_SetClipClut(movie, &ref, clut);
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
        movie = &gMainMenu->movie[ANIM_GUIDE];
        Movie_FindClip(movie, "mcGuideEye", &ref);
        ScreenEye_Update(movie, &ref, &gMainMenu->eye[0], 1);
        Movie_FindClip(movie, "mcGuideMouth", &ref);
        if (gMainMenu->guide == 0) {
            ScreenMouth_Update(movie, &ref, &gMainMenu->mouth[0], 3);
        } else {
            ScreenMouth_Reset(movie, &ref, 3);
        }
        Movie_FindClip(movie, "mcGuideEye_gohan", &ref);
        ScreenEye_Update(movie, &ref, &gMainMenu->eye[1], 5);
        Movie_FindClip(movie, "mcGuideMouth_gohan", &ref);
        if (gMainMenu->guide == 1) {
            ScreenMouth_Update(movie, &ref, &gMainMenu->mouth[1], 7);
        } else {
            ScreenMouth_Reset(movie, &ref, 7);
        }
        Movie_FindClip(movie, "mc_textwindow", &ref);
        ScreenText_DrawLines(movie, &ref, 0, 0, gMainMenu->texts, gMainMenu->text, 0);
        movie = &gMainMenu->movie[ANIM_BACK];
        other = (MovieRect){ 0, 0, 512, 256, 0 };
        {
            f32 step[2] = { -1.0f, -7.5f };

            for (i = 0; i < 2; i++) {
                Movie_FindClip(movie, i == 0 ? "mc_bg10" : "mc_bg30", &ref);
                Movie_ScrollClipRect(movie, &ref, &other, &gMainMenu->scroll[i], NULL, step[i], 0.0f);
            }
        }
    }
    for (i = 0; i < ANIMS; i++) {
        if (i == ANIM_GUIDE) {
            ScreenLine_Step();
        }
        Movie_Draw(&gMainMenu->movie[i]);
    }
}

/* Shows and speaks the text of the chosen entry. */
void MainMenu_Say(void) {
    gMainMenu->iconTime = 0;
    gMainMenu->iconCell = 0;
    SAY_ENTRY();
}

void MainMenu_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gMainMenu->movie[i]);
    }
    if (gMainMenu->text == TEXT_GREETING && gMainMenu->isGreeted && Voice_GetStat() == 5) {
        SAY_ENTRY();
    }
}

void MainMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gMainMenu->movie[ANIM_MENU])) {
        return;
    }
    if (gPad[0].repeat & PAD_UP) {
        SET_TOP();
        gMainMenu->cursor--;
        if (gMainMenu->cursor < 0) {
            gMainMenu->cursor = ENTRIES - 1;
        }
        MainMenu_Say();
        Movie_GotoLabel(&gMainMenu->movie[ANIM_MENU], "fr_menu_down");
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        SET_TOP();
        gMainMenu->cursor++;
        if (gMainMenu->cursor >= ENTRIES) {
            gMainMenu->cursor = 0;
        }
        MainMenu_Say();
        Movie_GotoLabel(&gMainMenu->movie[ANIM_MENU], "fr_menu_up");
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_CROSS) {
        switch (gMainMenu->cursor) {
        case 0:
            if (gGameWork->unk2C.unk0 & 0x2000000) {
                gGameWork->unk1C = MENU_MODE_STORY;
            } else {
                gGameWork->unk1C = MENU_MODE_GREETING;
            }
            break;
        case 1:
            gGameWork->unk1C = 0xA;
            break;
        case 2:
            gGameWork->unk1C = 0x18;
            break;
        case 3:
            gGameWork->unk1C = 0x1E;
            break;
        case 4:
            gGameWork->unk1C = 0x3D;
            break;
        case 5:
            gGameWork->unk1C = 0x35;
            break;
        case 6:
            gGameWork->unk1C = MENU_MODE_SHOP;
            break;
        case 7:
            gGameWork->unk1C = 0x26;
            break;
        case 8:
            gGameWork->unk1C = 0x30;
            break;
        case 9:
            gGameWork->unk1C = 0x2B;
            break;
        default:
            return;
        }
        SET_TOP();
        gMainMenu->flags |= MENU_CHOSEN;
        gMainMenu->flags |= MENU_LEAVE;
        gMainMenu->time = MENU_LEAVE_TIME;
        Movie_GotoLabel(&gMainMenu->movie[ANIM_MENU], "fr_menu_next");
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        ScreenFade_Out(0, 0, 0);
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

s32 MainMenu_Run(s32 part) {
    s32 isOn = 1;

    MainMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        MainMenu_Step();
        MainMenu_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gMainMenu->isGreeted && Movie_TakesPad(&gMainMenu->movie[ANIM_MENU])) {
            gMainMenu->isGreeted = 1;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gMainMenu->flags & MENU_LEAVE) {
            if (gMainMenu->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                gGameWork->unk28 = gMainMenu->cursor;
            }
        } else {
            MainMenu_Control(&isOn);
        }
    }
    MainMenu_Term();
    VifList_Reset();
    return isOn;
}
