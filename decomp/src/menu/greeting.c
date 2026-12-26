#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "screen/screen_list.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/vif_list.h"

/* A greeting: somebody says five lines. */

#define LINES 5
#define LINE_STEPS 5
#define TEXT_FIRST 0x165

typedef struct {
    void *file;
    u32 *archive;
    u32 *texts;
    Movie movie;
    ScreenTex *font;        /* 0x34 */
    MoviePic *picture[15];  /* 0x38 */
    s32 flags;              /* 0x74 */
    s32 unk78;
    s32 line; /* 0x7C */
    s32 time;
    s32 unk84;
    s32 step; /* 0x88: 0: nothing more to say, else five for each line */
} Greeting; /* 0x8C */

/* Greeting.flags */
#define GREETING_START 1 /* guess */
#define GREETING_LEAVE 2

#define SE_OK 1
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

extern u32 *gStoryFile;

Greeting *gGreeting = NULL;

void Text_Draw(void);
void Sound_Update(void);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e);
void Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenVoice_Stop(void);
s32 Greeting_Run(s32 a);

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gGreeting->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void Greeting_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;

    gGreeting = Mem_Alloc(sizeof(Greeting));
    memset(gGreeting, 0, sizeof(Greeting));
    gGreeting->file = ARCHIVE_PART(gStoryFile, part);
    gGreeting->archive = func_002B24C8(gGreeting->file, NULL, 0);
    LOAD_TEX(2);
    gGreeting->font = tex;
    LOAD_TEX(3);
    gGreeting->picture[2] = TEX_PICTURE(tex, 0);
    gGreeting->picture[1] = TEX_PICTURE(tex, 1);
    gGreeting->picture[4] = TEX_PICTURE(tex, 2);
    gGreeting->picture[3] = TEX_PICTURE(tex, 3);
    LOAD_TEX(4);
    gGreeting->picture[5] = TEX_PICTURE(tex, 0);
    gGreeting->picture[6] = TEX_PICTURE(tex, 1);
    gGreeting->picture[7] = TEX_PICTURE(tex, 2);
    gGreeting->picture[8] = TEX_PICTURE(tex, 3);
    gGreeting->picture[9] = TEX_PICTURE(tex, 4);
    gGreeting->picture[10] = TEX_PICTURE(tex, 5);
    gGreeting->picture[11] = TEX_PICTURE(tex, 6);
    gGreeting->picture[12] = TEX_PICTURE(tex, 7);
    gGreeting->picture[13] = TEX_PICTURE(tex, 8);
    LOAD_TEX(5);
    gGreeting->picture[14] = TEX_PICTURE(tex, 0);
    movie = &gGreeting->movie;
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gGreeting->archive, 1), gGreeting->picture);
    Movie_SetRate(movie, 60);
    gGreeting->texts = ARCHIVE_PART(gGreeting->archive, 6);
    gGreeting->step = 1;
}

void Greeting_Term(void) {
    s32 i;

    for (i = 0; i < 1; i++) {
        Movie_Close(&gGreeting->movie);
    }
    Mem_Free(gGreeting->archive);
    Mem_Free(gGreeting);
}

void Greeting_Draw(void) {
    MovieRef ref;
    Movie *movie;

    Picture_Draw(gGreeting->font, 0, 0x80);
    movie = &gGreeting->movie;
    Movie_FindClip(movie, "mc_sys_font", &ref);
    ScreenText_Draw(movie, &ref, 0, 0, gGreeting->texts, gGreeting->line + TEXT_FIRST, 1);
    Movie_Draw(&gGreeting->movie);
}

#define LINE_CASE(n) case (n) + 1: case (n) + 6: case (n) + 11: case (n) + 16: case (n) + 21

void Greeting_Speak(void) {
    if (gGreeting->step == 0) {
        return;
    }
    switch (gGreeting->step) {
        LINE_CASE(0):
            if (Movie_GetFlags(&gGreeting->movie) & 8) {
                gGreeting->step++;
            }
            break;
        LINE_CASE(1):
            ScreenVoice_Play(0, 0x1FCF, 0x33C5, 0, gGreeting->line);
            gGreeting->step++;
            break;
        LINE_CASE(2):
            if (Voice_GetStat() == 5) {
                gGreeting->step++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                ScreenVoice_Stop();
                gGreeting->step++;
                PLAY_SE(SE_OK);
            }
            break;
        LINE_CASE(3):
            Movie_StepBy(&gGreeting->movie, 1);
            gGreeting->step++;
            break;
        LINE_CASE(4):
            if (Movie_GetFlags(&gGreeting->movie) & 0x200) {
                if (gGreeting->line < LINES - 1) {
                    gGreeting->line++;
                    gGreeting->step++;
                } else {
                    gGreeting->flags |= GREETING_START;
                    gGreeting->flags |= GREETING_LEAVE;
                    gGreeting->time = MENU_LEAVE_TIME;
                    gGreeting->step = 0;
                }
            }
            break;
    }
}

void Greeting_Step(void) {
    s32 i;

    for (i = 0; i < 1; i++) {
        Movie_Step(&gGreeting->movie);
    }
}

void Greeting_Control(s32 *isOn) {
    if (gPad[0].pressed & PAD_START) {
        gGreeting->flags |= GREETING_START;
        gGreeting->flags |= GREETING_LEAVE;
        gGreeting->time = MENU_LEAVE_TIME;
        PLAY_SE(SE_OK);
    }
}

s32 Greeting_Run(s32 part) {
    s32 isOn = 1;

    Greeting_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        Greeting_Speak();
        Greeting_Step();
        Greeting_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gGreeting->flags & GREETING_LEAVE) {
            if (gGreeting->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            Greeting_Control(&isOn);
        }
    }
    gGameWork->unk2C.unk0 |= 0x2000000;
    Greeting_Term();
    VifList_Reset();
    return isOn;
}
