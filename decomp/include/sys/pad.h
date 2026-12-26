#ifndef SYS_PAD_H
#define SYS_PAD_H

#include "types.h"

/* One controller. */
typedef struct {
    u8 buf[0x100]; /* for the library */
    s32 socket;
    s32 state;     /* 1: ready */
    s32 step;      /* 0, 1: asks which buttons it has, 2: reads */
    u8 profile[4]; /* one bit for each button it has */
    s32 ret;
    u8 data[18]; /* two bytes of buttons (0: pressed), right stick x, y, left stick x, y, pressure */
    s32 size;    /* of the data read */
    s32 now;     /* the buttons: 1 is pressed */
    s32 last __attribute__((aligned(16)));
    s32 pressed; /* went down in this picture */
    s32 wait[2]; /* pictures until the held button repeats: the first time, then each time */
    s32 held;
    s32 repeat; /* went down, or repeated because it is held */
    s32 choice; /* line 0 or 1 of a question */
    u8 unk14C[0x34];
} Pad; /* 0x180 */

extern Pad gPad[2];

#define PAD_START 8
#define PAD_L2 0x100
#define PAD_R2 0x200
#define PAD_L1 0x400
#define PAD_R1 0x800
#define PAD_TRIANGLE 0x1000
#define PAD_CIRCLE 0x2000
#define PAD_CROSS 0x4000
#define PAD_SQUARE 0x8000
#define PAD_UP 0x10
#define PAD_RIGHT 0x20
#define PAD_DOWN 0x40
#define PAD_LEFT 0x80

/* For Pad_GetStick. */
#define PAD_AXIS_RX 0x10000
#define PAD_AXIS_RY 0x20000
#define PAD_AXIS_LX 0x40000
#define PAD_AXIS_LY 0x80000

void Pad_Init(void);
void Pad_Update(void);
void Pad_UpdateSlow(void);
#ifdef BT2_PC
void Pad_UpdateNow(void);
void Pad_UpdateAfterVsync(void);
void Pad_Keep(void *menu, s32 isTaking);
s32 Pad_IsBlocked(void *menu);
#define MENU_LEAVE_TIME 4
#else
#define MENU_LEAVE_TIME 15 /* pictures from a choice to the fade */
#endif
void Pad_InitChoice(s32 player);
s32 Pad_UpdateChoice(s32 player);
s32 Pad_IsCrossPressed(s32 player);
s32 Pad_IsAnyPressed(s32 player);
s32 Pad_IsDigital(s32 player);
u8 Pad_GetStick(s32 player, s32 axis);
f32 Pad_ScaleStick(u8 value, s32 dead);
f32 Pad_GetStickScaled(s32 player, s32 axis, s32 dead);

#endif
