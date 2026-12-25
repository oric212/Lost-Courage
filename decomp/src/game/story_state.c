#include "common.h"
#include "game/story.h"
#include "sys/lib.h"

/* The story from its start to its end. */

void Story_Loop(void);
s32 Story_Begin(u8 a);
s32 Story_End(void);

s32 Story_Start(u8 a) {
    memset(&gStory, 0, sizeof(gStory));
    return Story_Begin(a);
}

s32 Story_Run(void) {
    return Story_End();
}

static inline void StoryFound_Copy(StoryFound *dst, StoryFound *src) {
    *dst = *src;
}

s32 Story_Main(void) {
    if (Story_Start(0)) {
        StoryScene *scene = &gStory.scene;

        gStory.found = *(StoryFound *)&gSaveData->story.data;
        scene->found = *(StoryFound *)&gSaveData->story.data;
        Story_Loop();
    }
    Story_Run();
    StoryFound_Copy(&gStory.found, &gStory.scene.found);
    StoryFound_Copy((StoryFound *)&gSaveData->story.data, &gStory.found);
    return 1;
}
