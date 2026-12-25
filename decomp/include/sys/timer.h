#ifndef SYS_TIMER_H
#define SYS_TIMER_H

#include "types.h"

/* Goes from one value to another in a given time. */
typedef struct {
    s32 unk0;
    s32 state; /* -1: does not run */
    f32 frames;
    f32 step;
    f32 value; /* 0x10 */
    f32 end;
} Timer; /* 0x18 */

void Timer_Stop(Timer *timer);
void Timer_Start(Timer *timer, f32 seconds, f32 from, f32 to);
s32 Timer_Step(Timer *timer); /* 1: the time is over */

#endif
