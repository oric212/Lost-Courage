#ifndef GAME_SAVE_DATA_H
#define GAME_SAVE_DATA_H

#include "types.h"

typedef struct {
    u16 unk0; /* bits 0 and 1 are set when it is new (guess) */
    s16 unk2; /* above 0: known (guess) */
} SaveSkill;

/* An item that a character carries. */
typedef struct {
    s16 id; /* 0: none */
    s16 exp;
} SaveSlot;

/* A character as the player has set it up (guess): 74 and up are the player's own (guess). */
typedef struct {
    SaveSlot item[7];
    s16 chara;
    s16 unk1E;
    u16 flags; /* 1: in use */
} SaveChara; /* 0x22 */

/* Where the player is in the story (guess). */
typedef struct {
    s32 story;
    s32 chapter;
    struct {
        s32 unk0[0x13];
    } data;
} SaveStory; /* 0x54 */

/* Options and progress, kept on the memory card. Only the fields used so far. */
typedef struct SaveData {
    u8 unk0[8];
    s32 unk8; /* bits */
    s8 cleared[0xCC]; /* story chapters: 0, or 1 + the difficulty they were won at (guess) */
    SaveStory story;  /* 0xD8 */
    u8 unk12C[0x194];
    s8 goal[14]; /* guess: done or not */
    u8 unk2CE[0x53A];
    s32 unk808;
    u8 unk80C[0x10];
    s32 unk81C;
    u8 unk820[0x7E8];
    u32 flags; /* bit 0: the second voice language */
    u8 unk100C[0x90];
    s32 screenX; /* guess: the picture's place on the television */
    s32 screenY;
    s32 mono;
    s32 bgmVolume; /* volumes: 0..9 */
    s32 voiceVolume;
    s32 seVolume;
    u8 unk10B4[0x354];
    SaveChara chara[84];
    SaveSkill unk1F30[356];
    SaveSkill unk24C0[223]; /* the same list goes on: seven dragon balls; from its 74th: characters (guess) */
    s32 zeni;
} SaveData;

extern SaveData *gSaveData;

#endif
