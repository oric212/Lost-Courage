#include "common.h"
#include "game/save_data.h"
#include "sys/pad.h"
#include "sys/pad_vib.h"

/* Sony's libvib; the names in the symbol files are still the addresses. */
#define sceVibGetProfile func_00320678
#define sceVibSetActParam func_003206F8

s32 sceVibGetProfile(s32 socket, u8 *profile);
s32 sceVibSetActParam(s32 socket, s32 profileSize, u8 *profile, s32 dataSize, u8 *data);

#define PLAYERS 2
#define SPEED_MAX 127
#define SAVE_VIB_1P 2
#define SAVE_VIB_2P 4

/* What is asked for in this picture. */
extern s32 gPadVibBig[PLAYERS];   /* speed of the big motor */
extern s32 gPadVibSmall[PLAYERS]; /* 1: the small motor is on */

/* The last bytes of a controller's work. */
#define PAD_VIB_DATA(pad) ((u16 *)&(pad)->unk14C[0])
#define PAD_VIB_PROFILE(pad) (&(pad)->unk14C[2])

void PadVib_Init(void) {
    sceVibGetProfile(gPad[0].socket, PAD_VIB_PROFILE(&gPad[0]));
    sceVibGetProfile(gPad[1].socket, PAD_VIB_PROFILE(&gPad[1]));
}

/* Adds to the vibration of this picture, unless the player has turned it off. */
void PadVib_Add(s32 player, s32 big, s32 small) {
    small = small != 0;
    if (player == 0 && (gSaveData->flags & SAVE_VIB_1P)) {
        return;
    }
    if (player == 1 && (gSaveData->flags & SAVE_VIB_2P)) {
        return;
    }
    gPadVibBig[player] += big;
    gPadVibSmall[player] |= small;
    if (gPadVibBig[player] >= SPEED_MAX + 1) {
        gPadVibBig[player] = SPEED_MAX;
    }
}

/* Moves the motors and forgets what was asked for. */
void PadVib_Update(void) {
    s32 i;

    for (i = 0; i < PLAYERS; i++) {
        *PAD_VIB_DATA(&gPad[i]) = (gPadVibBig[i] << 1) | gPadVibSmall[i];
        sceVibSetActParam(gPad[i].socket, 1, PAD_VIB_PROFILE(&gPad[i]), 2, (u8 *)PAD_VIB_DATA(&gPad[i]));
    }
    gPadVibBig[0] = 0;
    gPadVibSmall[0] = 0;
    gPadVibBig[1] = 0;
    gPadVibSmall[1] = 0;
}
