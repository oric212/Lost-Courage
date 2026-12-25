#ifndef SYS_PASSWORD_H
#define SYS_PASSWORD_H

#include "types.h"

/* What a password stands for: a fighter of the player's own, or an item. The names come from the listing's texts. */
typedef struct {
    s32 chara;
    s32 item[7];
    s32 ai;       /* 0x20 */
    s32 target;   /* 0x24 */
    s32 country;  /* 0x28 */
    s32 passType; /* 0x2C */
} PassChara; /* 0x30 */

typedef struct {
    s32 chara[2]; /* the second one is not in the password */
    s32 points;   /* 0x8: "WP", in hundreds */
    s32 level;
    s32 target; /* 0x10 */
    s32 country;
    s32 passType;
} PassItem; /* 0x1C */

/* Passwords of 32 and of 20 letters. Reading gives 0 if the text is wrong. */
s32 Password_ReadChara(PassChara *out, char *text);
s32 Password_ReadItem(PassItem *out, char *text);
s32 Password_MakeChara(PassChara *param);
s32 Password_MakeItem(PassItem *param);
char *Password_GetText(void); /* the one made last */

#endif
