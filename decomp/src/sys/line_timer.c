#include "common.h"
#include "sys/line_timer.h"

/* Counts lines of the television picture with the processor's timer 1. */

#define T1_COUNT (*(volatile u32 *)0x10000800)
#define T1_MODE (*(volatile u32 *)0x10000810)

#define MODE_LINES 3 /* counts horizontal blanks */
#define MODE_RUN 0x80
#define FRAME_LINES 400

void LineTimer_Init(void) {
    T1_MODE = MODE_LINES;
}

void LineTimer_Start(void) {
    T1_MODE |= MODE_RUN;
}

/* Waits until 400 lines have passed since the start. */
void LineTimer_Wait(void) {
    while (T1_COUNT < FRAME_LINES) {
    }
    T1_MODE &= ~MODE_RUN;
    T1_COUNT = 0;
}
