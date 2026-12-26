#ifndef GFX_WATER_WARP_H
#define GFX_WATER_WARP_H

#include "types.h"

/* The picture sways while the camera is under water. */
void WaterWarp_Reset(void);
void WaterWarp_Init(void);
void WaterWarp_Term(void);
void WaterWarp_Draw(u8 isHalf, s32 side);

#endif
