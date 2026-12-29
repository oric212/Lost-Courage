#include "common.h"
#include "sys/hw.h"
#include "sys/line_timer.h"
#ifdef BT2_PC
#include "game/story.h"
#include "pc_settings.h"
#endif

/* Counts lines of the television picture with the processor's timer 1. */

#define T1_COUNT 0x10000800
#define T1_MODE 0x10000810

#define MODE_LINES 3 /* counts horizontal blanks */
#define MODE_RUN 0x80
#define FRAME_LINES 400

void LineTimer_Init(void) {
    HW_WRITE32(T1_MODE, MODE_LINES);
}

void LineTimer_Start(void) {
    HW_WRITE32(T1_MODE, HW_READ32(T1_MODE) | MODE_RUN);
}

/* Waits until 400 lines have passed since the start. */
void LineTimer_Wait(void) {
#ifdef BT2_PC
    Pc_WaitStep(PC_SETTINGS->stepKind, PC_SETTINGS->stepKind == PC_STEP_FIGHT || gStory.windows.isMapOpen);
#endif
    while (HW_READ32(T1_COUNT) < FRAME_LINES) {
    }
    HW_WRITE32(T1_MODE, HW_READ32(T1_MODE) & ~MODE_RUN);
    HW_WRITE32(T1_COUNT, 0);
}
