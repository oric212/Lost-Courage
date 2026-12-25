#ifndef SYS_PAD_H
#define SYS_PAD_H

#include "types.h"

typedef struct {
    u8 unk0[0x130];
    s32 unk130 __attribute__((aligned(16)));
    s32 pressed; /* guess: buttons that went down this frame */
    u8 unk138[0xC];
    s32 repeat; /* guess */
    u8 unk148[0x38];
} Pad; /* 0x180 */

extern Pad gPad[];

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

#endif
