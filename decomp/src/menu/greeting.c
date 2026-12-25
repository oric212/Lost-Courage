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
#include "sys/spu_mem.h"
#include "sys/vif_list.h"

/* A mode of the menu whose first screen is a greeting: somebody says five lines. */

#define LINES 5
#define LINE_STEPS 5
#define TEXT_FIRST 0x165

/* Values of game's unk1C. */
#define PHASE_GREETING 6
#define PHASE_7 7
#define PHASE_8 8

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

extern u32 *D_004213AC;

Greeting *gGreeting = NULL;

s32 func_0041F880(s32 a);
s32 SceneIntro_Run(s32 part);
void func_002A0800(void);
void func_00298158(s32 a);
void Sound_Update(void);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e);
void Sound_LoadBank(s32 id, s32 a);
void Sound_FreeBank(void);
s32 Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);
void ScreenVoice_Play(s32 a, s32 b, s32 c, s32 d, s32 line);
void ScreenVoice_Stop(void);
s32 Greeting_Run(s32 a);

#ifdef NON_MATCHING
s32 GreetingMode_Run(void) {
    s32 isDone = 0;
    s32 ret = 1;

    if (D_004213AC == NULL) {
        File_LoadStep(gGameWork->fileBase + 0xF, 0, 1);
        while ((D_004213AC = (u32 *)File_LoadStep(0, 0, 0)) == NULL) {
        }
    }
    func_00298158(0);
    SpuMem_Push();
    Sound_LoadBank(0x33CC, 0);
    while (!isDone) {
        switch (gGameWork->unk1C) {
            case PHASE_GREETING:
                Bgm_Play(0x3E40);
                Greeting_Run(3);
                Adx_StopAll();
                gGameWork->unk1C = PHASE_7;
                break;
            case PHASE_7:
                Bgm_Play(0x3E1F);
                if (func_0041F880(1)) {
                    Adx_StopAll();
                    if (gGameWork->flags & GAME_FLAG_200) {
                        isDone = 1;
                    } else {
                        gGameWork->unk1C = PHASE_8;
                    }
                } else {
                    Adx_StopAll();
                    ret = 0;
                    gGameWork->unk1C = 4;
                    isDone = 1;
                }
                break;
            case PHASE_8: {
                s32 bgm[25] = { 33, 33, 33, 18, 33, 33, 33, 33, 32, 33, 33, 33, 32,
                                33, 34, 34, 20, 34, 35, 35, 35, 33, 33, 33, 34 };

                Bgm_Play(bgm[gGameWork->unk2C.story] + 0x3E1F);
                SceneIntro_Run(2);
                Adx_StopAll();
                gGameWork->flags |= GAME_FLAG_200;
                gGameWork->unk1C = PHASE_7;
                isDone = 1;
                break;
            }
        }
    }
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(D_004213AC);
    D_004213AC = NULL;
    return ret;
}
#else
INCLUDE_ASM("asm/nonmatchings/menu/greeting", GreetingMode_Run);
#endif

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gGreeting->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void Greeting_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;

    gGreeting = Mem_Alloc(sizeof(Greeting));
    memset(gGreeting, 0, sizeof(Greeting));
    gGreeting->file = ARCHIVE_PART(D_004213AC, part);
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
                    gGreeting->time = 15;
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
        gGreeting->time = 15;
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
        func_002A0800();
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
