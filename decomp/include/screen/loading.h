#ifndef SCREEN_LOADING_H
#define SCREEN_LOADING_H

#include "types.h"

/* The picture shown while files are loaded, with the small game in it. */

typedef void (*LoadingFunc)(void);

void Loading_Run(void); /* loads what the functions below put into the file queue */
void Loading_SetStep(u8 idx, LoadingFunc begin, LoadingFunc end);
void Loading_RunSequence(void); /* until TaskQueue_Update is over */

#endif
