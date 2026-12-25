#ifndef MENU_PASS_OLD_H
#define MENU_PASS_OLD_H

#include "types.h"

#define OLD_LETTERS 36

/* A password of the first Budokai Tenkaichi (guess). */
typedef struct {
    s16 value[16]; /* 0: the character, 1: its level */
    s16 letter[OLD_LETTERS];
} OldPassword; /* 0x68 */

/* Reads the letters into the values; 0 if they are correct. */
s32 OldPassword_Read(OldPassword *pass, s32 isText);

#endif
