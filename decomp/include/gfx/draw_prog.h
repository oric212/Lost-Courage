#ifndef GFX_DRAW_PROG_H
#define GFX_DRAW_PROG_H

#include "gfx/camera.h"
#include "sys/vu0.h"

/* Begin: sends a program of the second vector unit with the values that hold for all models. Call: draws one with it. */
u32 *DrawProg_CallStage(void *model, f32 alpha);
u32 *DrawProg_BeginStage(void);
u32 *DrawProg_CallChara(void *mesh);
u32 *DrawProg_BeginChara(void);
u32 *DrawProg_CallLayer(void *part);
u32 *DrawProg_BeginLayer(void);
u32 *DrawProg_CallFlat(void *part);
u32 *DrawProg_BeginFlat(u8 kind);
void DrawProg_CallStill(void *model);
void DrawProg_BeginStill(VuMtx toScreen);
void DrawProg_CallPlaced(void *model, VuMtx mtx);
void DrawProg_BeginPlaced(VuMtx toScreen);
void MovePart_SetTex(void *model, s32 block, s32 clutBlock);
void MovePart_Pose(void *model, void *anim, VuMtx mtx, f32 time);
void MovePart_Draw(void *model);
u32 *DrawProg_CallMoving(void *part);
u32 *DrawProg_BeginMoving(void);
void DrawProg_CallShadow(void *model);
void DrawProg_BeginShadow(Camera *camera, VuMtx mtx, f32 *color);

#endif
