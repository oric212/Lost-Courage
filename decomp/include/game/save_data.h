#ifndef GAME_SAVE_DATA_H
#define GAME_SAVE_DATA_H

#include "types.h"

typedef struct {
    s16 unk0;
    s16 unk2; /* above 0: known (guess) */
} SaveSkill;

/* Options and progress, kept on the memory card. Only the fields used so far. */
typedef struct {
    u8 unk0[0x808];
    s32 unk808;
    u8 unk80C[0x10];
    s32 unk81C;
    u8 unk820[0x7E8];
    u32 flags; /* bit 0: the second voice language */
    u8 unk100C[0x98];
    s32 mono;
    s32 bgmVolume; /* volumes: 0..9 */
    s32 voiceVolume;
    s32 seVolume;
    u8 unk10B4[0xE7C];
    SaveSkill unk1F30[356];
    SaveSkill unk24C0[7];
} SaveData;

extern SaveData *gSaveData;

#endif
