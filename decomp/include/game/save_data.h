#ifndef GAME_SAVE_DATA_H
#define GAME_SAVE_DATA_H

#include "types.h"

/* Options and progress, kept on the memory card. Only the fields used so far. */
typedef struct {
    u8 unk0[0x81C];
    s32 unk81C;
    u8 unk820[0x7E8];
    u32 flags; /* bit 0: the second voice language */
    u8 unk100C[0x98];
    s32 mono;
    s32 bgmVolume; /* volumes: 0..9 */
    s32 voiceVolume;
    s32 seVolume;
    u8 unk10B4[0x140C];
    struct {
        s16 unk0;
        s16 unk2;
    } unk24C0[7];
} SaveData;

extern SaveData *gSaveData;

#endif
