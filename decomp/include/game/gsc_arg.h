#ifndef GAME_GSC_ARG_H
#define GAME_GSC_ARG_H

#include "types.h"

/* How the commands of the story's scripts read their values and options. Each value read moves on to the next one. */
s32 Gsc_GetInt(void);
f32 Gsc_GetFloat(void);
u32 *Gsc_GetText(void);
s32 Gsc_GetIntOr(s32 usual); /* `usual`, if there is none */
f32 Gsc_GetFloatOr(f32 usual);
u32 *Gsc_GetTextOr(u32 *usual);
s32 Gsc_SkipConst(void); /* only if the next word is a value: 1 */
void Gsc_Rewind(void);                      /* back to the first value */
s8 Gsc_HasOption(s8 letter);               /* 1 if it is there; then its values are the next ones */
s8 Gsc_FindOption(s8 letter, s32 idx);     /* the same for an option that stands there several times */
s8 Gsc_GetOption(s32 idx);                  /* the letter of the option with that number */
s8 Gsc_CountOptions(void);                     /* how many options */
s8 Gsc_CountOption(s8 letter);

#endif
