#ifndef SCREEN_FILM_H
#define SCREEN_FILM_H

#include "types.h"

/* Films from the disc (CRI Sofdec), shown over the whole screen until they end or START is pressed. */

s32 Chara_GetHealthBonus(s32 n);
void Film_Play(const char *name);
void Film_PlayOpening(void);
void Film_PlayEnding(void);

#endif
