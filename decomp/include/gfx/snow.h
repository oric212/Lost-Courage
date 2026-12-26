#ifndef GFX_SNOW_H
#define GFX_SNOW_H

#include "battle/eft_task.h"

#define STAGE_LIGHT_MAX 16

/* Lights of a stage with snow: `pos[i][3]` is how far one reaches. */
typedef struct {
    VuVec pos[STAGE_LIGHT_MAX];
    s32 num;
} StageLights; /* 0x110 */

extern StageLights gStageLights;
extern EftClass gSnowClass;

#endif
