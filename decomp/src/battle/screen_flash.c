#include "common.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* A colour over the whole picture that fades in, stays and fades out. */

#define FLASH_NUM 2
#define FRAMES_PER_SECOND 30.0f

/* EftTask.state */
#define STATE_IN 0
#define STATE_HOLD 1
#define STATE_OUT 2

/* ScreenFlash.phase */
#define PHASE_IN 1
#define PHASE_HOLD 2
#define PHASE_OUT 4

typedef struct {
    s64 color[2]; /* four f32, 0 to 255 */
    f32 timeIn;   /* 0x10: in seconds, in the task's work in pictures */
    f32 timeHold;
    f32 timeOut; /* 0x18 */
    f32 unk1C;
} FlashParam; /* 0x20 */

typedef struct {
    s64 color[2];
    s64 time[2];
} FlashCopy;

typedef struct {
    VuVec color;
    f32 timeIn; /* 0x10: how many pictures are left */
    f32 timeHold;
    f32 timeOut; /* 0x18 */
    f32 unk1C;
    f32 rate;      /* 0x20: 0 white and invisible, 1 the colour */
    f32 timeInMax; /* 0x24 */
    f32 timeOutMax;
    u8 isPaused; /* 0x2C */
    s32 phase;   /* 0x30 */
} ScreenFlash; /* 0x40 */

typedef struct {
    EftGroup *group;
} ScreenFlashSet;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    struct {
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } pos[2]; /* 0x30 */
} PacketRect; /* 0x40 */

extern PacketLink *gPacketList;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);

void ScreenFlashSet_Update(EftTask *task);
void ScreenFlashSet_Init(EftTask *task, void *param);
void ScreenFlashSet_Term(EftTask *task);
void ScreenFlash_Update(EftTask *task);
void ScreenFlash_Init(EftTask *task, void *param);
void ScreenFlash_Term(EftTask *task);
void ScreenFlash_Reset(EftTask *task);
void ScreenFlash_Draw(EftTask *task);

EftClass gScreenFlashSetClass = { ScreenFlashSet_Update, ScreenFlashSet_Init, ScreenFlashSet_Term };
EftClass gScreenFlashClass = {
    ScreenFlash_Update, ScreenFlash_Init, ScreenFlash_Term, NULL, ScreenFlash_Reset, ScreenFlash_Draw,
};

ScreenFlashSet *gScreenFlashSet = NULL;

EftTask *ScreenFlash_Add(FlashParam *param) {
    return func_001F3398(gScreenFlashSet->group, &gScreenFlashClass, param);
}

/* 0 if the task is no flash any more. */
s32 ScreenFlash_GetPhase(EftTask *task) {
    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ScreenFlash_Update) {
        return 0;
    }
    if (task->flags & 1) {
        return 0;
    }
    return ((ScreenFlash *)task->work)->phase;
}

void ScreenFlash_SetPaused(EftTask *task, u8 isPaused) {
    if (task != NULL && task->cls->update == ScreenFlash_Update && !(task->flags & 1)) {
        ((ScreenFlash *)task->work)->isPaused = isPaused;
    }
}

void ScreenFlashSet_Init(EftTask *task, void *param) {
    gScreenFlashSet = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ScreenFlashSet));
    gScreenFlashSet->group = NULL;
    gScreenFlashSet->group = func_001F3048(task, FLASH_NUM, sizeof(ScreenFlash));
}

void ScreenFlashSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gScreenFlashSet);
    gScreenFlashSet = NULL;
}

void ScreenFlashSet_Update(EftTask *task) {
}

void ScreenFlash_Init(EftTask *task, void *param) {
    ScreenFlash *flash = task->work;

    memset(flash, 0, sizeof(ScreenFlash));
    *(FlashCopy *)flash = *(FlashCopy *)param;
    flash->timeIn *= FRAMES_PER_SECOND;
    flash->timeHold *= FRAMES_PER_SECOND;
    flash->timeOut *= FRAMES_PER_SECOND;
    flash->timeInMax = flash->timeIn;
    flash->timeOutMax = flash->timeOut;
    flash->phase = PHASE_IN;
}

void ScreenFlash_Term(EftTask *task) {
}

void ScreenFlash_Reset(EftTask *task) {
    func_001F3638(task);
}

void ScreenFlash_Update(EftTask *task) {
    ScreenFlash *flash = task->work;

    if ((gBattle->flags & BATTLE_FLAG_100) || flash->isPaused) {
        return;
    }
    switch (task->state) {
    case STATE_IN:
        flash->phase = PHASE_IN;
        flash->timeIn -= 1.0f;
        flash->rate = flash->timeIn / flash->timeInMax;
        if (flash->timeIn <= 0.0f) {
            flash->timeIn = 0.0f;
            task->state = STATE_HOLD;
        }
        break;
    case STATE_HOLD:
        flash->phase = PHASE_HOLD;
        flash->timeHold -= 1.0f;
        if (flash->timeHold <= 0.0f) {
            flash->timeHold = 0.0f;
            task->state = STATE_OUT;
        }
        break;
    case STATE_OUT:
        flash->phase = PHASE_OUT;
        flash->timeOut -= 1.0f;
        flash->rate = 1.0f - flash->timeOut / flash->timeOutMax;
        if (flash->timeOut <= 0.0f) {
            flash->timeOut = 0.0f;
            func_001F3638(task);
        }
        break;
    }
}

void ScreenFlash_Draw(EftTask *task) {
    ScreenFlash *flash = task->work;
    VuVec color;
    VuVec clear = { 255.0f, 255.0f, 255.0f, 0.0f };
    PacketRect *packet;
    PacketLink *list;
    u8 *cur;

    Vec4_Lerp(color, clear, flash->color, flash->rate);
    cur = gPacketCur;
    packet = (PacketRect *)cur;
    cur += sizeof(PacketRect);
    gPacketCur = cur;
    packet->prim = 0x46;
    packet->tag = PACKET_TAG(3);
    packet->gifTag = 0x4400000000008001;
    packet->gifRegs = 0x4410;
    packet->r = (u32)color[0];
    packet->g = (u32)color[1];
    packet->b = (u32)color[2];
    packet->a = (u32)color[3];
    packet->q = 1.0f;
    packet->pos[0].x = 0x7000;
    packet->pos[0].y = 0x7200;
    packet->pos[1].x = 0x9000;
    packet->pos[1].y = 0x8E00;
    packet->pos[0].z = 0xFFFFFF;
    packet->pos[1].z = 0xFFFFFF;
    packet->pos[0].f = 0xFF;
    packet->pos[1].f = 0xFF;
    list = &gPacketList[1];
    list->next->next = (PacketLink *)packet;
    list->next = (PacketLink *)packet;
}
