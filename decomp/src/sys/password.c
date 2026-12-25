#include "common.h"
#include "sys/lib.h"
#include "sys/password.h"

/*
 * Passwords for a fighter or an item. The values are packed into bits, a third group of bytes joins the first two by
 * exclusive or, everything behind the first 32 bits is mixed with random numbers that start from these, and each
 * 6 bits become a letter.
 */

#define MT_SIZE 624
#define CHAR_BITS 6
#define CHAR_NUM 64
#define BITS_SIZE 32
#define SEED_BITS 32
#define ITEM_MAX 7

/* 32 letters: 3 groups of 8 bytes */
#define CHARA_CHARS 32
#define CHARA_GROUP 8
#define CHARA_SUM 0x77 /* place of the check sum: the number of set bits in front of it */
/* 20 letters: 3 groups of 5 bytes */
#define ITEM_CHARS 20
#define ITEM_GROUP 5
#define ITEM_SUM 0x44
#define ITEM_POINTS_MAX 104857500

#define CHARS \
    { \
        "Q", "R", "S", "T", "U", "V", "W", "X", "I", "J", "K", "L", "M", "N", "O", "P", \
        "A", "B", "C", "D", "E", "F", "G", "H", "Y", "Z", "a", "b", "c", "d", "e", "f", \
        "w", "x", "y", "z", "!", "#", "$", "%", "o", "p", "q", "r", "s", "t", "u", "v", \
        "g", "h", "i", "j", "k", "l", "m", "n", "&", "@", "-", "+", "*", "(", ")", "?" \
    }

extern char gPassCharaInfo[0x400];
extern char gPassItemInfo[0x400];
extern char gPassText[0x30];
extern u8 gPassBits[BITS_SIZE];
extern u32 gPassMt[MT_SIZE];

s32 sprintf(char *dst, const char *format, ...); /* sprintf */
u32 func_00325DCC(const char *text);                   /* strlen */

s32 gPassMtIdx = 0;

void PassRand_Init(u32 seed) {
    s32 i;

    gPassMt[0] = seed;
    for (i = 1; i < MT_SIZE; i++) {
        gPassMt[i] = 1812433253 * (gPassMt[i - 1] ^ (gPassMt[i - 1] >> 30)) + i;
    }
    gPassMtIdx = 1;
}

void PassRand_InitArray(u32 *key, s32 num) {
    s32 i = 1;
    s32 j = 0;
    s32 k = MT_SIZE > num ? MT_SIZE : num;

    PassRand_Init(19650218);
    for (; k; k--) {
        gPassMt[i] = (gPassMt[i] ^ ((gPassMt[i - 1] ^ (gPassMt[i - 1] >> 30)) * 1664525)) + key[j] + j;
        i++;
        j++;
        if (i >= MT_SIZE) {
            gPassMt[0] = gPassMt[MT_SIZE - 1];
            i = 1;
        }
        if (j >= num) {
            j = 0;
        }
    }
    for (k = MT_SIZE - 1; k; k--) {
        gPassMt[i] = (gPassMt[i] ^ ((gPassMt[i - 1] ^ (gPassMt[i - 1] >> 30)) * 1566083941UL)) - i;
        i++;
        if (i >= MT_SIZE) {
            gPassMt[0] = gPassMt[MT_SIZE - 1];
            i = 1;
        }
    }
}

u32 PassRand_Get(void) {
    u32 value = gPassMt[gPassMtIdx++];

    value ^= value >> 11;
    value ^= (value << 7) & 0x9D2C5680;
    value ^= (value << 15) & 0xEFC60000;
    value ^= value >> 18;
    return value;
}

void PassBits_Clear(void) {
    s32 i;

    for (i = 0; i < BITS_SIZE; i++) {
        gPassBits[i] = 0;
    }
}

void PassBits_Set(u32 value, s32 pos, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        s32 at = i + pos;

        if ((value >> i) & 1) {
            gPassBits[at / 8] |= 1 << (at % 8);
        } else {
            gPassBits[at / 8] &= ~(1 << (at % 8));
        }
    }
}

s32 PassBits_GetBit(s32 pos) {
    return (gPassBits[pos / 8] >> (pos % 8)) & 1;
}

s32 PassBits_Get(s32 pos, s32 num) {
    s32 value = 0;
    s32 i;

    for (i = 0; i < num; i++) {
        value |= PassBits_GetBit(i + pos) << i;
    }
    return value;
}

void PassBits_ToText(s32 num) {
    char *chars[CHAR_NUM] = CHARS;
    s32 i;
    s32 j;
    s32 value;

    for (i = 0; i < num / CHAR_BITS; i++) {
        value = 0;
        for (j = 0; j < CHAR_BITS; j++) {
            value |= PassBits_GetBit(i * CHAR_BITS + j) << j;
        }
        gPassText[i] = *chars[value];
        gPassText[i + 1] = 0;
    }
}

void PassBits_FromText(char *text) {
    char *chars[CHAR_NUM] = CHARS;
    s32 pos = 0;
    char *cur;
    s32 i;

    for (cur = text; *cur != 0; cur++) {
        for (i = 0; i < CHAR_NUM; i++) {
            if (*cur == *chars[i]) {
                PassBits_Set(i, pos, CHAR_BITS);
                pos += CHAR_BITS;
                break;
            }
        }
    }
}

/* Lists the bits; what was done with the text is gone. */
void PassBits_Dump(void) {
    char text[0x200];
    s32 i;

    for (i = 0; i < 0xC0; i++) {
        text[i] = PassBits_GetBit(i) + '0';
        text[i + 1] = '\r';
        text[i + 2] = '\n';
        text[i + 3] = 0;
    }
}

s32 Password_ReadChara(PassChara *out, char *text) {
    u32 key[4];
    u32 seed;
    s32 i;
    s32 j;
    s32 sum;

    if (func_00325DCC(text) != CHARA_CHARS) {
        return 0;
    }
    PassBits_FromText(text);
    seed = PassBits_Get(0, SEED_BITS);
    key[0] = seed;
    key[1] = seed * 2;
    key[2] = seed * 3;
    key[3] = seed * 4;
    PassRand_InitArray(key, 4);
    for (i = 4; i < CHARA_GROUP * 3; i++) {
        gPassBits[i] ^= PassRand_Get();
    }
    sum = 0;
    for (i = 0; i < CHARA_SUM; i++) {
        sum += PassBits_GetBit(i);
    }
    if (sum != PassBits_Get(CHARA_SUM, 8)) {
        return 0;
    }
    for (i = 0; i < CHARA_GROUP; i++) {
        if (gPassBits[i + CHARA_GROUP * 2] != (gPassBits[i] ^ gPassBits[i + CHARA_GROUP])) {
            return 0;
        }
    }
    out->chara = PassBits_Get(32, 8);
    for (j = 0; j < ITEM_MAX; j++) {
        out->item[j] = PassBits_Get(40 + j * 10, 10);
    }
    out->ai = PassBits_Get(110, 3);
    out->target = PassBits_Get(113, 1);
    out->country = PassBits_Get(114, 4);
    out->passType = PassBits_Get(118, 1);
    return 1;
}

s32 Password_ReadItem(PassItem *out, char *text) {
    u32 key[4];
    u32 seed;
    s32 i;
    s32 sum;

    if (func_00325DCC(text) != ITEM_CHARS) {
        return 0;
    }
    PassBits_FromText(text);
    seed = PassBits_Get(0, SEED_BITS);
    key[0] = seed;
    key[1] = seed * 2;
    key[2] = seed * 3;
    key[3] = seed * 4;
    PassRand_InitArray(key, 4);
    for (i = 4; i < ITEM_GROUP * 3; i++) {
        gPassBits[i] ^= PassRand_Get();
    }
    sum = 0;
    for (i = 0; i < ITEM_SUM; i++) {
        sum += PassBits_GetBit(i);
    }
    if (sum != PassBits_Get(ITEM_SUM, 8)) {
        return 0;
    }
    for (i = 0; i < ITEM_GROUP; i++) {
        if (gPassBits[i + ITEM_GROUP * 2] != (gPassBits[i] ^ gPassBits[i + ITEM_GROUP])) {
            return 0;
        }
    }
    out->chara[0] = PassBits_Get(32, 8);
    out->chara[1] = 0;
    out->points = PassBits_Get(40, 20) * 100;
    out->level = PassBits_Get(60, 2);
    out->target = PassBits_Get(62, 1);
    out->country = PassBits_Get(63, 4);
    out->passType = PassBits_Get(67, 1);
    return 1;
}

#ifdef NON_MATCHING
/* 11 of 109 instructions differ: `move s0,v0` behind the second rand() is `andi s0,v0,0xFFFF` here, and param and j have
   each other's register. With `rand() << 16` the shift comes too early and the registers of the keys change. */
s32 Password_MakeChara(PassChara *param) {
    u32 key[4];
    u16 hi;
    u16 lo;
    u32 seed;
    s32 i;
    s32 j;
    s32 sum;

    hi = rand();
    lo = rand();
    seed = (hi << 16) | lo;
    key[0] = seed;
    key[1] = seed * 2;
    key[2] = seed * 3;
    key[3] = seed * 4;
    PassRand_InitArray(key, 4);
    PassBits_Clear();
    PassBits_Set(seed, 0, SEED_BITS);
    PassBits_Set(param->chara, 32, 8);
    for (j = 0; j < ITEM_MAX; j++) {
        PassBits_Set(param->item[j], 40 + j * 10, 10);
    }
    PassBits_Set(param->ai, 110, 3);
    PassBits_Set(param->target, 113, 1);
    PassBits_Set(param->country, 114, 4);
    PassBits_Set(param->passType, 118, 1);
    sum = 0;
    for (i = 0; i < 128; i++) {
        sum += PassBits_GetBit(i);
    }
    PassBits_Set(sum, CHARA_SUM, 8);
    for (i = 0; i < CHARA_GROUP; i++) {
        gPassBits[i + CHARA_GROUP * 2] = gPassBits[i] ^ gPassBits[i + CHARA_GROUP];
    }
    for (i = 4; i < CHARA_GROUP * 3; i++) {
        gPassBits[i] ^= PassRand_Get();
    }
    PassBits_ToText(CHARA_CHARS * CHAR_BITS);
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/sys/password", Password_MakeChara);
#endif

#ifdef NON_MATCHING
/* 1 of 108 instructions differs, as in Password_MakeChara: `andi s0,v0,0xFFFF` instead of `move s0,v0`. */
s32 Password_MakeItem(PassItem *param) {
    u32 key[4];
    u16 hi;
    u16 lo;
    u32 seed;
    s32 i;
    s32 sum;

    hi = rand();
    lo = rand();
    seed = (hi << 16) | lo;
    key[0] = seed;
    key[1] = seed * 2;
    key[2] = seed * 3;
    key[3] = seed * 4;
    PassRand_InitArray(key, 4);
    PassBits_Clear();
    PassBits_Set(seed, 0, SEED_BITS);
    PassBits_Set(param->chara[0], 32, 8);
    if (param->points > ITEM_POINTS_MAX) {
        param->points = ITEM_POINTS_MAX;
    }
    PassBits_Set(param->points / 100, 40, 20);
    PassBits_Set(param->level, 60, 2);
    PassBits_Set(param->target, 62, 1);
    PassBits_Set(param->country, 63, 4);
    PassBits_Set(param->passType, 67, 1);
    sum = 0;
    for (i = 0; i < ITEM_SUM; i++) {
        sum += PassBits_GetBit(i);
    }
    PassBits_Set(sum, ITEM_SUM, 8);
    for (i = 0; i < ITEM_GROUP; i++) {
        gPassBits[i + ITEM_GROUP * 2] = gPassBits[i] ^ gPassBits[i + ITEM_GROUP];
    }
    for (i = 4; i < ITEM_GROUP * 3; i++) {
        gPassBits[i] ^= PassRand_Get();
    }
    PassBits_ToText(ITEM_CHARS * CHAR_BITS);
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/sys/password", Password_MakeItem);
#endif

char *Password_GetText(void) {
    return gPassText;
}

void Password_Stub(void) {
}

/* Random values, for tests. */
void PassChara_SetRandom(PassChara *param) {
    s32 i;

    param->chara = rand() % 129;
    for (i = 0; i < ITEM_MAX; i++) {
        param->item[i] = rand() % 566;
    }
    param->ai = rand() % 3;
    param->country = rand() % 7;
    param->target = rand() % 2;
}

void PassItem_SetRandom(PassItem *param) {
    param->chara[0] = rand() % 129;
    param->chara[1] = rand() % 129;
    param->level = rand() % 3;
    param->points = rand() % 0xFFFFF * 100;
    param->country = rand() % 7;
    param->target = rand() % 2;
}

char *PassChara_GetInfo(PassChara *param) {
    sprintf(gPassCharaInfo, "CharacterID  %d \r\n", param->chara);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "ZItem[0]     %d \r\n", param->item[0]);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "ZItem[1]     %d \r\n", param->item[1]);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "ZItem[2]     %d \r\n", param->item[2]);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "ZItem[3]     %d \r\n", param->item[3]);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "ZItem[4]     %d \r\n", param->item[4]);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "ZItem[5]     %d \r\n", param->item[5]);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "ZItem[6]     %d \r\n", param->item[6]);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "AI           %d \r\n", param->ai);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "Country      %d \r\n", param->country);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "Target       %d \r\n", param->target);
    sprintf(gPassCharaInfo + func_00325DCC(gPassCharaInfo), "PasswordType %d \r\n", param->passType);
    return gPassCharaInfo;
}

char *PassItem_GetInfo(PassItem *param) {
    sprintf(gPassItemInfo, "CharacterID[0] %d \r\n", param->chara[0]);
    sprintf(gPassItemInfo + func_00325DCC(gPassItemInfo), "CharacterID[1] %d \r\n", param->chara[1]);
    sprintf(gPassItemInfo + func_00325DCC(gPassItemInfo), "WP             %d \r\n", param->points);
    sprintf(gPassItemInfo + func_00325DCC(gPassItemInfo), "Level          %d \r\n", param->level);
    sprintf(gPassItemInfo + func_00325DCC(gPassItemInfo), "Country        %d \r\n", param->country);
    sprintf(gPassItemInfo + func_00325DCC(gPassItemInfo), "Target         %d \r\n", param->target);
    sprintf(gPassItemInfo + func_00325DCC(gPassItemInfo), "PasswordType   %d \r\n", param->passType);
    return gPassItemInfo;
}
