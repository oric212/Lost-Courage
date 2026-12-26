#include "common.h"
#include "sys/timer.h"

#define TIMER_OFF (-1)
#define FRAMES 30.0f

void Timer_Stop(Timer *timer) {
    timer->state = TIMER_OFF;
}

void Timer_Start(Timer *timer, f32 seconds, f32 from, f32 to) {
    timer->state = 0;
    timer->frames = seconds * FRAMES;
    timer->value = from;
    timer->end = to;
    timer->step = (to - from) / timer->frames;
}

s32 Timer_Step(Timer *timer) {
    if (timer->state == TIMER_OFF) {
        return 1;
    }
    timer->frames -= 1.0f;
    if (timer->frames <= 0.0001f) {
        timer->value = timer->end;
        return 1;
    }
    timer->value += timer->step;
    if (timer->step > 0.0f) {
        if (timer->value > timer->end) {
            timer->value = timer->end;
        }
    } else {
        if (timer->value < timer->end) {
            timer->value = timer->end;
        }
    }
    return 0;
}
