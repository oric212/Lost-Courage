#ifndef GFX_RIGID_BODY_H
#define GFX_RIGID_BODY_H

#include "gfx/collision.h"

/* A body that falls, turns and bounces (src/gfx/rigid_body.c). */
typedef struct {
    s32 state; /* 1: in use (guess) */
    s32 lastState;
    f32 mass;
    s32 unkC;
    VuVec inertia; /* resistance against turning about each axis of the body */
    VuVec center;  /* middle of its mass, from the body's own middle */
    VuVec centerPos; /* 0x30: the same in the scene */
    VuVec pos;
    VuMtx mtx;     /* 0x50 */
    VuVec speed;   /* 0x90 */
    VuVec turn;    /* 0xA0: speed of turning, in the scene */
    VuVec force;   /* 0xB0: collected until the next step */
    VuVec torque;  /* 0xC0 */
    VuVec spin;    /* 0xD0: speed of turning, about the axes of the body */
    s32 unkE0;
    void *contacts; /* StgColList: triangles of the stage around it */
    s32 unkE8[2];
    VuVec lastPos; /* 0xF0 */
    VuMtx lastMtx; /* 0x100 */
    f32 moved;     /* 0x140: way of the last step */
    s32 unk144[3];
    u8 unk150[0x80];
    ColSphere sphere;      /* 0x1D0: at the place of the body */
    ColSphere sphereStart; /* 0x1F0: as it was made */
    s64 unk210;
    f32 forceSum; /* 0x218: guess */
    s32 unk21C;
} RigidBodyFull; /* 0x220; src/battle/body_sim.c has its own RigidBody of it */

void RigidBody_GetMtx(VuMtx out, RigidBodyFull *body);
void RigidBody_AddForce(RigidBodyFull *body, f32 *point, f32 *force);
void RigidBody_AddGravity(RigidBodyFull *body);
void RigidBody_Slow(RigidBodyFull *body, f32 drag);
void RigidBody_UpdateCenter(RigidBodyFull *body);
void RigidBody_AddContact(RigidBodyFull *body, f32 *point, f32 *normal, f32 bounce, f32 friction, f32 depth);
void RigidBody_Step(RigidBodyFull *body, f32 step);
void RigidBody_SetPlace(RigidBodyFull *body, f32 *pos, VuMtx mtx);
void RigidBody_Reset(RigidBodyFull *body, f32 *pos, VuMtx mtx);
void RigidBody_KeepPlace(RigidBodyFull *body);
void RigidBody_Throw(RigidBodyFull *body, f32 *speed, f32 *spin);
s32 RigidBody_Rest(RigidBodyFull *body);
void RigidBody_UpdateSphere(RigidBodyFull *body);
void RigidBody_InitSphere(RigidBodyFull *body, void *contacts, f32 radius, f32 density);

#endif
