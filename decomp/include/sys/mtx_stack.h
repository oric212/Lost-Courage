#ifndef SYS_MTX_STACK_H
#define SYS_MTX_STACK_H

#include "sys/vu0.h"

/* Cur_*: change the current matrix. Angles in radians. */
#define MTX_ORDER_YXZ 0
#define MTX_ORDER_YZX 1
#define MTX_ORDER_ZYX 2
#define MTX_ORDER_ZXY 3
#define MTX_ORDER_XYZ 4
#define MTX_ORDER_XZY 5

void Mtx24_Set(VuMtx mtx);
void Mtx20_Set(VuMtx mtx);
void Mtx24_Store(VuMtx out);
void Mtx20_Store(VuMtx out);
void Cur_SetUnit(void);
void Cur_Move(f32 *pos);
void Cur_TurnZ(f32 angle);
void Cur_MoveTurnOrder(f32 *pos, f32 *angle, s32 order);
void Cur_MoveTurn(f32 *pos, f32 *angle);
void Cur_MoveTurnZ(f32 *pos, f32 angle);
void MtxStack_Reset(void);
void MtxStack_Push(void);
void MtxStack_Pop(s32 num);
void Cur_Store(VuMtx out);
void Cur_Set(VuMtx mtx);
void Cur_Scale(f32 x, f32 y, f32 z);
void Cur_Mul(VuMtx mtx);
void Cur_SetView(f32 *pos, f32 *angle);
void Mtx24_SetProduct(VuMtx a, VuMtx b);
void Mtx24_Get(VuMtx out);
void Mtx20_SetProduct(VuMtx a, VuMtx b);
void Mtx20_Get(VuMtx out);
void Cur_MoveTurnZXY(f32 *pos, f32 *angle);
void Turn_FromAxisAngle(f32 *out, f32 *axis, f32 angle);
void Turn_Mul(f32 *out, f32 *a, f32 *b);
void Turn_ToMtx3(f32 *out, f32 *turn);
void Mtx3_Apply(f32 *out, f32 *mtx, f32 *in);
void Mtx_ApplyPoint(f32 *out, VuMtx mtx, f32 *in);
f32 Vec_Length(f32 *v);
f32 Vec_GetDistance(f32 *a, f32 *b);
void Vec_TurnAround(f32 *out, f32 *in, f32 *axis, f32 angle);
void Vec_TurnX(f32 *out, f32 *in, f32 angle);
void Vec_TurnY(f32 *out, f32 *in, f32 angle);
void Mtx_ProjectVec(f32 *out, VuMtx mtx, f32 *in);

#endif
