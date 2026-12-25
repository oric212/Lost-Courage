#include "common.h"
#include "game/game_work.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/spu_mem.h"

/* The mode of the menu that begins the story: the greeting, the choice of a story, the introduction to its scene. */

/* Values of game's unk1C. */
#define PHASE_GREETING 6
#define PHASE_7 7
#define PHASE_8 8

extern u32 *gStoryFile;

s32 Greeting_Run(s32 part);
s32 StorySelect_Run(s32 a);
s32 SceneIntro_Run(s32 part);
void func_00298158(s32 a);
void Sound_LoadBank(s32 file, u32 *data);
void Sound_FreeBank(void);

s32 GreetingMode_Run(void) {
    s32 isDone = 0;
    s32 ret = 1;
    s32 i;

    if (gStoryFile == NULL) {
        File_LoadStep(gGameWork->fileBase + 0xF, 0, 1);
        while ((gStoryFile = (u32 *)File_LoadStep(0, 0, 0)) == NULL) {
        }
    }
    func_00298158(0);
    SpuMem_Push();
    Sound_LoadBank(0x33CC, 0);
    do {
        switch (gGameWork->unk1C) {
            case PHASE_GREETING:
                Bgm_Play(0x3E40);
                Greeting_Run(3);
                Adx_StopAll();
                gGameWork->unk1C = PHASE_7;
                break;
            case PHASE_7:
                Bgm_Play(0x3E1F);
                if (StorySelect_Run(1)) {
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

                isDone = 1;
                Bgm_Play(bgm[gGameWork->unk2C.story] + 0x3E1F);
                for (i = 0; i < 1; i++) {
                    SceneIntro_Run(2);
                }
                Adx_StopAll();
                gGameWork->flags |= GAME_FLAG_200;
                gGameWork->unk1C = PHASE_7;
                break;
            }
        }
    } while (!isDone);
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gStoryFile);
    gStoryFile = NULL;
    return ret;
}
