#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A sound that is played several times, with a pause between. Used by the shots. */

#define SE_REPEAT_MAX 5

typedef struct {
    EftGroup *group;
} SeRepeatMain;

typedef struct {
    VuPoint pos; /* not used */
    s32 side;    /* 0x10 */
    s32 se;
    s32 num;
    s32 pause;
    s32 delay; /* 0x20 */
} SeRepeatParam; /* 0x30 */

typedef struct {
    SeRepeatParam param;
    s32 time; /* 0x30 */
    s32 num;  /* played so far */
} SeRepeatWork; /* 0x40 */

s32 BtlScene_IsSideStopped(s32 side);
void Sound_Play(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */

void SeRepeat_Add(SeRepeatParam *param);
void SeRepeatMain_Init(EftTask *task, void *param);
void SeRepeatMain_Term(EftTask *task);
void SeRepeatMain_Update(EftTask *task);
void SeRepeat_Init(EftTask *task, void *param);
void SeRepeat_Term(EftTask *task);
void SeRepeat_Update(EftTask *task);
void SeRepeat_Reset(EftTask *task);

EftClass gSeRepeatMainClass = { SeRepeatMain_Update, SeRepeatMain_Init, SeRepeatMain_Term };
EftClass gSeRepeatClass = { SeRepeat_Update, SeRepeat_Init, SeRepeat_Term, NULL, SeRepeat_Reset };

SeRepeatMain *gSeRepeat = NULL;

void SeRepeat_Add(SeRepeatParam *param) {
    EftTask_Add(gSeRepeat->group, &gSeRepeatClass, param);
}

void SeRepeatMain_Init(EftTask *task, void *param) {
    gSeRepeat = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SeRepeatMain));
    gSeRepeat->group = NULL;
    gSeRepeat->group = EftTask_MakeGroup(task, SE_REPEAT_MAX, sizeof(SeRepeatWork));
}

void SeRepeatMain_Term(EftTask *task) {
    if (gSeRepeat != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gSeRepeat);
        gSeRepeat = NULL;
    }
}

void SeRepeatMain_Update(EftTask *task) {
}

void SeRepeat_Init(EftTask *task, void *param) {
    SeRepeatWork *work = task->work;

    memset(work, 0, sizeof(SeRepeatWork));
    work->param = *(SeRepeatParam *)param;
}

void SeRepeat_Term(EftTask *task) {
}

void SeRepeat_Update(EftTask *task) {
    SeRepeatWork *work = task->work;

    if (BtlScene_IsSideStopped(work->param.side)) {
        return;
    }
    if (--work->param.delay > 0) {
        return;
    }
    work->param.delay = 0;
    if (work->num < work->param.num) {
        if (work->time % work->param.pause == 0) {
            Sound_Play(1, work->param.se, 0x7F, 0x40, 0);
            work->num++;
            work->time = 0;
        }
    }
    work->time++;
    if (work->num >= work->param.num) {
        EftTask_End(task);
    }
}

void SeRepeat_Reset(EftTask *task) {
    EftTask_End(task);
}
