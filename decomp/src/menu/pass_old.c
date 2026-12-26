#include "common.h"
#include "menu/pass_old.h"

/*
 * Passwords of 36 letters for the characters of the player's own, which are those of the first Budokai Tenkaichi
 * (guess). Each letter is six bits; the 27 bytes are scrambled with their first four, which are also the checksum.
 */

void *memcpy(void *dst, const void *src, u32 size);

#define OLD_BYTES 27

#define VALUE_ADDED 7 /* what the values have on top in the password */
#define POINTS_ADDED 300

/* Turns the letters into their numbers. */
void OldPassword_ToNumbers(OldPassword *pass) {
    char letters[64] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!#$%&@-+*()?";
    s32 i;
    s32 j;

    for (i = 0; i < OLD_LETTERS; i++) {
        for (j = 0; j < 64; j++) {
            if (pass->letter[i] == letters[j]) {
                pass->letter[i] = j;
                break;
            }
        }
    }
}

void OldPassword_ToBytes(u8 *bytes, OldPassword *pass);
void OldPassword_Unscramble(u8 *bytes);
s32 OldPassword_ReadBytes(OldPassword *pass, u8 *bytes);

s32 OldPassword_Read(OldPassword *pass, s32 isText) {
    u8 bytes[OLD_BYTES];

    if (isText) {
        OldPassword_ToNumbers(pass);
    }
    OldPassword_ToBytes(bytes, pass);
    OldPassword_Unscramble(bytes);
    return OldPassword_ReadBytes(pass, bytes);
}

/* Four letters are three bytes. */
#define PACK(i)                                                      \
    bytes[(i) * 3] = pass->letter[(i) * 4] << 2;                     \
    bytes[(i) * 3] |= (pass->letter[(i) * 4 + 1] >> 4) & 3;          \
    bytes[(i) * 3 + 1] = pass->letter[(i) * 4 + 1] << 4;             \
    bytes[(i) * 3 + 1] |= (pass->letter[(i) * 4 + 2] >> 2) & 0xF;    \
    bytes[(i) * 3 + 2] = pass->letter[(i) * 4 + 2] << 6;             \
    bytes[(i) * 3 + 2] |= pass->letter[(i) * 4 + 3] & 0x3F

void OldPassword_ToBytes(u8 *bytes, OldPassword *pass) {
    PACK(0);
    PACK(1);
    PACK(2);
    PACK(3);
    PACK(4);
    PACK(5);
    PACK(6);
    PACK(7);
    PACK(8);
}

/* Turns back the ends of the bytes, each longer than the one before. The copy is not used. */
void OldPassword_Unscramble(u8 *bytes) {
    u8 part[OLD_BYTES];
    struct {
        u8 byte[OLD_BYTES];
    } copy;
    u64 key;
    s64 num;
    s64 i;

    key = ((u64)bytes[0] << 24) | ((u64)bytes[1] << 16) | ((u64)bytes[2] << 8) | (u64)bytes[3];
    memcpy(&copy, bytes, OLD_BYTES);
    for (num = 2; num < 24; num++) {
        s64 first = OLD_BYTES - num;
        s64 turn;

        for (i = 0; i < num; i++) {
            part[i] = bytes[i + first];
            bytes[i + first] = 0;
            copy.byte[i + first] = 0;
        }
        turn = key % num;
        for (i = 0; i < num; i++) {
            if (turn + i >= num) {
                bytes[i + first] = part[turn + i - num];
            } else {
                bytes[i + first] = part[turn + i];
            }
            if (turn + i >= num) {
                copy.byte[i + first] = part[turn + i - num];
            } else {
                copy.byte[i + first] = part[turn + i];
            }
        }
    }
}

/* Bit k of a byte, as bit n of a value. */
#define BIT(byte, k, n) ((u64)((bytes[byte] >> (k)) & 1) << (n))

/* The bits of the values lie apart, between those of two checksums; -1 if something is wrong. */
s32 OldPassword_ReadBytes(OldPassword *pass, u8 *bytes) {
    s16 points[7];
    u64 check[3];
    s16 chara;
    s16 level;
    s16 value2;
    s16 value3;
    s16 value4;
    s16 value5;
    s16 value6;
    s16 value7;
    s16 value8;
    s64 i;
    s64 j;
    s64 ones;

    check[0] = ((u64)bytes[0] << 24) | ((u64)bytes[1] << 16) | ((u64)bytes[2] << 8) | (u64)bytes[3];
    check[1] = 0;
    check[2] = 0;
    chara = BIT(4, 7, 5) | BIT(4, 5, 4) | BIT(4, 3, 3) | BIT(4, 1, 2) | BIT(5, 7, 1) | BIT(5, 5, 0);
    check[1] |= BIT(4, 6, 31) | BIT(4, 4, 30) | BIT(4, 2, 29) | BIT(4, 0, 28) | BIT(5, 6, 27);
    level = BIT(5, 4, 7) | BIT(5, 2, 6) | BIT(5, 1, 5) | BIT(6, 7, 4) | BIT(6, 6, 3) | BIT(6, 4, 2) | BIT(6, 3, 1)
          | BIT(6, 1, 0);
    check[1] |= BIT(5, 3, 26) | BIT(5, 0, 25) | BIT(6, 5, 24) | BIT(6, 2, 23) | BIT(6, 0, 22);
    value2 = BIT(7, 6, 4) | BIT(7, 5, 3) | BIT(7, 3, 2) | BIT(7, 2, 1) | BIT(7, 0, 0);
    check[1] |= BIT(7, 7, 21) | BIT(7, 4, 20) | BIT(7, 1, 19);
    value3 = BIT(8, 7, 4) | BIT(8, 6, 3) | BIT(8, 4, 2) | BIT(8, 2, 1) | BIT(8, 1, 0);
    check[1] |= BIT(8, 5, 18) | BIT(8, 3, 17) | BIT(8, 0, 16);
    value4 = BIT(9, 7, 4) | BIT(9, 4, 3) | BIT(9, 3, 2) | BIT(9, 1, 1) | BIT(9, 0, 0);
    check[1] |= BIT(9, 6, 15) | BIT(9, 5, 14) | BIT(9, 2, 13);
    value5 = BIT(10, 6, 4) | BIT(10, 5, 3) | BIT(10, 3, 2) | BIT(10, 2, 1) | BIT(10, 0, 0);
    check[1] |= BIT(10, 7, 12) | BIT(10, 4, 11) | BIT(10, 1, 10);
    value6 = BIT(11, 7, 4) | BIT(11, 5, 3) | BIT(11, 4, 2) | BIT(11, 2, 1) | BIT(11, 1, 0);
    check[1] |= BIT(11, 6, 9) | BIT(11, 3, 8) | BIT(11, 0, 7);
    value7 = BIT(12, 6, 4) | BIT(12, 4, 3) | BIT(12, 3, 2) | BIT(12, 1, 1) | BIT(12, 0, 0);
    check[1] |= BIT(12, 7, 6) | BIT(12, 5, 5) | BIT(12, 2, 4);
    value8 = BIT(13, 6, 4) | BIT(13, 5, 3) | BIT(13, 3, 2) | BIT(13, 2, 1) | BIT(13, 0, 0);
    check[1] |= BIT(13, 7, 3) | BIT(13, 4, 2) | BIT(13, 1, 1);
    points[0] = BIT(14, 7, 9) | BIT(14, 6, 8) | BIT(14, 4, 7) | BIT(14, 3, 6) | BIT(14, 1, 5) | BIT(14, 0, 4)
              | BIT(15, 6, 3) | BIT(15, 5, 2) | BIT(15, 3, 1) | BIT(15, 2, 0);
    check[1] |= BIT(14, 5, 0);
    check[2] |= BIT(14, 2, 31) | BIT(15, 7, 30) | BIT(15, 4, 29);
    points[1] = BIT(15, 0, 9) | BIT(16, 7, 8) | BIT(16, 5, 7) | BIT(16, 4, 6) | BIT(16, 3, 5) | BIT(16, 1, 4)
              | BIT(16, 0, 3) | BIT(17, 7, 2) | BIT(17, 5, 1) | BIT(17, 4, 0);
    check[2] |= BIT(15, 1, 28) | BIT(16, 6, 27) | BIT(16, 2, 26) | BIT(17, 6, 25);
    points[2] = BIT(17, 3, 9) | BIT(17, 1, 8) | BIT(17, 0, 7) | BIT(18, 7, 6) | BIT(18, 5, 5) | BIT(18, 4, 4)
              | BIT(18, 3, 3) | BIT(18, 1, 2) | BIT(18, 0, 1) | BIT(19, 7, 0);
    check[2] |= BIT(17, 2, 24) | BIT(18, 6, 23) | BIT(18, 2, 22) | BIT(19, 6, 21);
    points[3] = BIT(19, 5, 9) | BIT(19, 4, 8) | BIT(19, 3, 7) | BIT(19, 1, 6) | BIT(19, 0, 5) | BIT(20, 6, 4)
              | BIT(20, 5, 3) | BIT(20, 3, 2) | BIT(20, 2, 1) | BIT(20, 0, 0);
    check[2] |= BIT(19, 2, 20) | BIT(20, 7, 19) | BIT(20, 4, 18) | BIT(20, 1, 17);
    points[4] = BIT(21, 7, 9) | BIT(21, 6, 8) | BIT(21, 4, 7) | BIT(21, 3, 6) | BIT(21, 1, 5) | BIT(21, 0, 4)
              | BIT(22, 6, 3) | BIT(22, 5, 2) | BIT(22, 3, 1) | BIT(22, 2, 0);
    check[2] |= BIT(21, 5, 16) | BIT(21, 2, 15) | BIT(22, 7, 14) | BIT(22, 4, 13);
    points[5] = BIT(22, 0, 9) | BIT(23, 7, 8) | BIT(23, 5, 7) | BIT(23, 4, 6) | BIT(23, 3, 5) | BIT(23, 1, 4)
              | BIT(23, 0, 3) | BIT(24, 7, 2) | BIT(24, 5, 1) | BIT(24, 4, 0);
    check[2] |= BIT(22, 1, 12) | BIT(23, 6, 11) | BIT(23, 2, 10) | BIT(24, 6, 9);
    points[6] = BIT(24, 2, 9) | BIT(24, 1, 8) | BIT(25, 7, 7) | BIT(25, 6, 6) | BIT(25, 4, 5) | BIT(25, 3, 4)
              | BIT(25, 2, 3) | BIT(25, 0, 2) | BIT(26, 7, 1) | BIT(26, 6, 0);
    check[2] |= BIT(24, 3, 8) | BIT(24, 0, 7) | BIT(25, 5, 6) | BIT(25, 1, 5) | BIT(26, 5, 4) | BIT(26, 4, 3)
              | BIT(26, 3, 2) | BIT(26, 2, 1) | BIT(26, 1, 0);
    check[1] = ~check[1] & 0xFFFFFFFF;
    check[2] = ~check[2] & 0xFFFFFFFF;
    if (check[0] != check[1]) {
        return -1;
    }
    if (check[0] != check[2]) {
        return -1;
    }
    ones = 0;
    for (i = 0; i < OLD_BYTES; i++) {
        for (j = 0; j < 8; j++) {
            ones += (bytes[i] >> j) & 1;
        }
    }
    if (ones & 1) {
        return -1;
    }
    /* value3 keeps it. */
    chara -= VALUE_ADDED;
    level -= VALUE_ADDED;
    value2 -= VALUE_ADDED;
    value4 -= VALUE_ADDED;
    value5 -= VALUE_ADDED;
    value6 -= VALUE_ADDED;
    value7 -= VALUE_ADDED;
    value8 -= VALUE_ADDED;
    points[0] -= POINTS_ADDED;
    points[1] -= POINTS_ADDED;
    points[2] -= POINTS_ADDED;
    points[3] -= POINTS_ADDED;
    points[4] -= POINTS_ADDED;
    points[5] -= POINTS_ADDED;
    points[6] -= POINTS_ADDED;
    if (level != value2 + value3 + value4 + value5 + value6 + value7 + value8) {
        return -1;
    }
    pass->value[0] = chara;
    pass->value[1] = level;
    pass->value[2] = value2;
    pass->value[3] = value3;
    pass->value[4] = value4;
    pass->value[5] = value5;
    pass->value[6] = value6;
    pass->value[7] = value7;
    pass->value[8] = value8;
    pass->value[9] = points[0];
    pass->value[10] = points[1];
    pass->value[11] = points[2];
    pass->value[12] = points[3];
    pass->value[13] = points[4];
    pass->value[14] = points[5];
    pass->value[15] = points[6];
    return 0;
}
