#ifndef SCREEN_SCREEN_LINE_H
#define SCREEN_SCREEN_LINE_H

#include "gfx/movie.h"

/* The moving line of a menu screen. */

void ScreenLine_Init(void *file, MoviePic *sheet);
void ScreenLine_Term(void);
void ScreenLine_Step(void);
void ScreenLine_Open(void);
void ScreenLine_Close(void);

#endif
