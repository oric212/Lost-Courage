#include "common.h"
#include "game/save_data.h"
#include "sys/file.h"

/* The player's options and progress: start values, items, money. */

#define SAVE_SIZE 0x4000
#define SAVE_CHARAS 84
#define SAVE_CHARA_END 0x84
#define ZENI_MAX 9999999

/* Fields that save_data.h does not name yet. */
typedef struct {
    u8 unk0[0x80C];
    s32 unk80C;
    s32 unk810;
    s32 unk814;
    s32 unk818;
    s32 unk81C;
    s32 unk820;
    u8 unk824[0x7E4];
    u32 flags;         /* 0x1008 */
    s32 unk100C[2][8]; /* guess: buttons of both players */
    s32 unk104C[2][8];
    s32 unk108C[2];
    s32 unk1094;
} SaveStart;

void GameWork_Reset(void);

void SaveData_Reset(SaveData *save) {
    SaveStart *start = (SaveStart *)save;
    s32 i;

    GameWork_Reset();
    memset(save, 0, SAVE_SIZE);
    start->unk80C = 4;
    start->unk810 = 2;
    start->unk814 = 0;
    start->unk818 = 0;
    start->unk81C = 1;
    start->unk820 = 1;
    for (i = 0; i < 2; i++) {
        start->unk100C[i][0] = 2;
        start->unk100C[i][1] = 1;
        start->unk100C[i][2] = 0;
        start->unk100C[i][3] = 3;
        start->unk100C[i][4] = 4;
        start->unk100C[i][5] = 5;
        start->unk100C[i][6] = 6;
        start->unk100C[i][7] = 7;
    }
    for (i = 0; i < 2; i++) {
        start->unk104C[i][0] = 2;
        start->unk104C[i][1] = 1;
        start->unk104C[i][2] = 0;
        start->unk104C[i][3] = 3;
        start->unk104C[i][4] = 4;
        start->unk104C[i][5] = 5;
        start->unk104C[i][6] = 6;
        start->unk104C[i][7] = 7;
    }
    save->flags |= 1;
    start->unk1094 = 0;
    save->bgmVolume = 9;
    save->voiceVolume = 9;
    save->seVolume = 9;
    for (i = 0; i < SAVE_CHARAS; i++) {
        if (i < SAVE_CHARA_END) {
            save->chara[i].chara = i;
        }
    }
}

void SaveData_Init(void) {
    gSaveData = Mem_Alloc(SAVE_SIZE);
    SaveData_Reset(gSaveData);
}

void SaveData_AddItem(s32 id, s32 max, s32 num) {
    s32 i;

    if (!(gSaveData->unk1F30[id].unk0 & 1)) {
        gSaveData->unk1F30[id].unk0 |= 1;
        gSaveData->unk1F30[id].unk0 |= 2;
    }
    for (i = 0; i < num; i++) {
        if (gSaveData->unk1F30[id].unk2 < max) {
            gSaveData->unk1F30[id].unk2++;
        } else {
            break;
        }
    }
}

void SaveData_AddZeni(s32 zeni) {
    gSaveData->zeni += zeni;
    if (gSaveData->zeni > ZENI_MAX) {
        gSaveData->zeni = ZENI_MAX;
    } else if (gSaveData->zeni < 0) {
        gSaveData->zeni = 0;
    }
}

void SaveChara_Clear(SaveChara *chara) {
    memset(chara, 0, sizeof(SaveChara));
}
