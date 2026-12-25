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

#endif
