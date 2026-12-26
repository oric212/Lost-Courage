#include "common.h"
#include "gfx/col.h"
#include "gfx/col_vu0.h"
#include "gfx/rigid_body.h"
#include "sys/lib.h"

/* Bodies with mass that forces move and turn. src/battle/body_sim.c runs them. */

#define ABS(x) __builtin_fabsf(x)
#define SIGN_ABS(x) ((x) < 0.0f ? -(x) : (x))

/* Opposite direction, times `scale`. */
void RigidVec_ScaleNeg(f32 *out, f32 *in, f32 scale) {
    scale = -scale;
    out[0] = scale * in[0];
    out[1] = scale * in[1];
    out[2] = scale * in[2];
}

/* How the turning changes: Euler's equations, about the axes of the body. */
void RigidVec_GetSpinChange(f32 *out, f32 *spin, f32 *torque, f32 *inertia) {
    out[0] = (torque[0] + (inertia[1] - inertia[2]) * spin[1] * spin[2]) / inertia[0];
    out[1] = (torque[1] + (inertia[2] - inertia[0]) * spin[2] * spin[0]) / inertia[1];
    out[2] = (torque[2] + (inertia[0] - inertia[1]) * spin[0] * spin[1]) / inertia[2];
}

/* The matrix whose product with a vector is the cross product. */
void RigidMtx_SetCross(VuMtx out, f32 *vec) {
    out[0][0] = 0.0f;
    out[0][1] = vec[2];
    out[0][2] = -vec[1];
    out[1][0] = -vec[2];
    out[1][1] = 0.0f;
    out[1][2] = vec[0];
    out[2][0] = vec[1];
    out[2][1] = -vec[0];
    out[2][2] = 0.0f;
}

void RigidMtx_Mul(VuMtx out, VuMtx a, VuMtx b) {
    out[0][0] = a[0][0] * b[0][0] + a[0][1] * b[1][0] + a[0][2] * b[2][0];
    out[0][1] = a[0][0] * b[0][1] + a[0][1] * b[1][1] + a[0][2] * b[2][1];
    out[0][2] = a[0][0] * b[0][2] + a[0][1] * b[1][2] + a[0][2] * b[2][2];
    out[1][0] = a[1][0] * b[0][0] + a[1][1] * b[1][0] + a[1][2] * b[2][0];
    out[1][1] = a[1][0] * b[0][1] + a[1][1] * b[1][1] + a[1][2] * b[2][1];
    out[1][2] = a[1][0] * b[0][2] + a[1][1] * b[1][2] + a[1][2] * b[2][2];
    out[2][0] = a[2][0] * b[0][0] + a[2][1] * b[1][0] + a[2][2] * b[2][0];
    out[2][1] = a[2][0] * b[0][1] + a[2][1] * b[1][1] + a[2][2] * b[2][1];
    out[2][2] = a[2][0] * b[0][2] + a[2][1] * b[1][2] + a[2][2] * b[2][2];
}

void RigidMtx_Add(VuMtx out, VuMtx a, VuMtx b) {
    out[0][0] = a[0][0] + b[0][0];
    out[0][1] = a[0][1] + b[0][1];
    out[0][2] = a[0][2] + b[0][2];
    out[1][0] = a[1][0] + b[1][0];
    out[1][1] = a[1][1] + b[1][1];
    out[1][2] = a[1][2] + b[1][2];
    out[2][0] = a[2][0] + b[2][0];
    out[2][1] = a[2][1] + b[2][1];
    out[2][2] = a[2][2] + b[2][2];
}

/* From the scene to the axes of the body. */
void RigidVec_ToBody(f32 *out, f32 *vec, VuMtx mtx) {
    out[0] = vec[0] * mtx[0][0] + vec[1] * mtx[0][1] + vec[2] * mtx[0][2];
    out[1] = vec[0] * mtx[1][0] + vec[1] * mtx[1][1] + vec[2] * mtx[1][2];
    out[2] = vec[0] * mtx[2][0] + vec[1] * mtx[2][1] + vec[2] * mtx[2][2];
}

void RigidVec_ToScene(f32 *out, f32 *vec, VuMtx mtx) {
    out[0] = vec[0] * mtx[0][0] + vec[1] * mtx[1][0] + vec[2] * mtx[2][0];
    out[1] = vec[0] * mtx[0][1] + vec[1] * mtx[1][1] + vec[2] * mtx[2][1];
    out[2] = vec[0] * mtx[0][2] + vec[1] * mtx[1][2] + vec[2] * mtx[2][2];
}

/* Makes the three axes stand at right angles again, each of length 1. */
void RigidMtx_Straighten(VuMtx mtx) {
    VuVec z;
    VuVec y;
    VuVec x;

    z[0] = mtx[2][0];
    z[1] = mtx[2][1];
    z[2] = mtx[2][2];
    sceVu0Normalize(z, z);
    mtx[2][0] = z[0];
    mtx[2][1] = z[1];
    mtx[2][2] = z[2];
    y[0] = mtx[1][0];
    y[1] = mtx[1][1];
    y[2] = mtx[1][2];
    sceVu0OuterProduct(x, y, z);
    sceVu0Normalize(x, x);
    mtx[0][0] = x[0];
    mtx[0][1] = x[1];
    mtx[0][2] = x[2];
    sceVu0OuterProduct(y, z, x);
    mtx[1][0] = y[0];
    mtx[1][1] = y[1];
    mtx[1][2] = y[2];
}

void func_00296518(RigidBodyFull *body, f32 step) {
}

void RigidBody_AddForce(RigidBodyFull *body, f32 *point, f32 *force) {
    VuVec torque;
    VuVec arm;

    sceVu0SubVector(arm, point, body->centerPos);
    sceVu0OuterProduct(torque, arm, force);
    body->force[0] += force[0];
    body->force[1] += force[1];
    body->force[2] += force[2];
    body->torque[0] += torque[0];
    body->torque[1] += torque[1];
    body->torque[2] += torque[2];
}

/* Puts the collected forces into the speeds. */
void RigidBody_UseForces(RigidBodyFull *body, f32 step) {
    VuVec torque;
    VuVec change;
    f32 rate;

    func_00296518(body, step);
    rate = step / body->mass;
    body->speed[0] += body->force[0] * rate;
    body->speed[1] += body->force[1] * rate;
    body->speed[2] += body->force[2] * rate;
    RigidVec_ToBody(torque, body->torque, body->mtx);
    RigidVec_GetSpinChange(change, body->spin, torque, body->inertia);
    body->spin[0] += step * change[0] * 0.999f;
    body->spin[1] += step * change[1] * 0.999f;
    body->spin[2] += step * change[2] * 0.999f;
    RigidVec_ToScene(body->turn, body->spin, body->mtx);
    body->forceSum += sqrtf(sceVu0InnerProduct(body->force, body->force));
    body->force[0] = 0.0f;
    body->force[1] = 0.0f;
    body->force[2] = 0.0f;
    body->force[3] = 1.0f;
    body->torque[0] = 0.0f;
    body->torque[1] = 0.0f;
    body->torque[2] = 0.0f;
    body->torque[3] = 1.0f;
}

void RigidBody_GetMtx(VuMtx out, RigidBodyFull *body) {
    sceVu0UnitMatrix(out);
    out[0][0] = body->mtx[0][0];
    out[0][1] = body->mtx[0][1];
    out[0][2] = body->mtx[0][2];
    out[1][0] = body->mtx[1][0];
    out[1][1] = body->mtx[1][1];
    out[1][2] = body->mtx[1][2];
    out[2][0] = body->mtx[2][0];
    out[2][1] = body->mtx[2][1];
    out[2][2] = body->mtx[2][2];
    out[3][0] = body->pos[0];
    out[3][1] = body->pos[1];
    out[3][2] = body->pos[2];
}

/* y points down. */
void RigidBody_AddGravity(RigidBodyFull *body) {
    VuVec force;

    force[0] = 0.0f;
    force[1] = body->mass * 9.8f;
    force[2] = 0.0f;
    RigidBody_AddForce(body, body->centerPos, force);
}

void RigidBody_Slow(RigidBodyFull *body, f32 drag) {
    body->speed[0] -= body->speed[0] * drag;
    body->speed[1] -= body->speed[1] * drag;
    body->speed[2] -= body->speed[2] * drag;
    body->spin[0] -= body->spin[0] * drag;
    body->spin[1] -= body->spin[1] * drag;
    body->spin[2] -= body->spin[2] * drag;
}

void RigidBody_UpdateCenter(RigidBodyFull *body) {
    RigidVec_ToScene(body->centerPos, body->center, body->mtx);
    body->centerPos[0] += body->pos[0];
    body->centerPos[1] += body->pos[1];
    body->centerPos[2] += body->pos[2];
}

/*
 * A place where the body touches something: a spring that grows with the depth, less a part of the speed towards it,
 * then friction. The original only tests whether `friction` is above 0; it always takes 0.9 of the force.
 */
void RigidBody_AddContact(RigidBodyFull *body, f32 *point, f32 *normal, f32 bounce, f32 friction, f32 depth) {
    VuVec arm;
    VuVec speed;
    VuVec force;
    VuVec torque;
    VuVec arm2;
    VuVec torque2;
    VuVec dir;
    VuVec drag;
    f32 push;
    f32 along;
    f32 damp = (1.0f - bounce) * 19.6f * body->mass;
    f32 spring = body->mass * (9.8f * 15.0f);

    sceVu0SubVector(arm, point, body->centerPos);
    sceVu0OuterProduct(speed, body->turn, arm);
    speed[0] += body->speed[0];
    speed[1] += body->speed[1];
    speed[2] += body->speed[2];
    push = spring * depth - damp * sceVu0InnerProduct(speed, normal);
    if (push < 0.0f) {
        return;
    }
    force[0] = push * normal[0];
    force[1] = push * normal[1];
    force[2] = push * normal[2];
    sceVu0SubVector(arm2, point, body->centerPos);
    sceVu0OuterProduct(torque, arm2, force);
    sceVu0InnerProduct(torque, torque);
    body->force[0] += force[0];
    body->force[1] += force[1];
    body->force[2] += force[2];
    body->torque[0] += torque[0];
    body->torque[1] += torque[1];
    body->torque[2] += torque[2];
    if (friction > 0.0f) {
        along = sceVu0InnerProduct(speed, normal);
        dir[0] = speed[0] - along * normal[0];
        dir[1] = speed[1] - along * normal[1];
        dir[2] = speed[2] - along * normal[2];
        sceVu0Normalize(dir, dir);
        RigidVec_ScaleNeg(drag, dir, push * 0.9f);
        sceVu0OuterProduct(torque2, arm2, drag);
        sqrtf(sceVu0InnerProduct(torque2, torque2));
        body->force[0] += drag[0];
        body->force[1] += drag[1];
        body->force[2] += drag[2];
        body->torque[0] += torque2[0];
        body->torque[1] += torque2[1];
        body->torque[2] += torque2[2];
    }
}

void func_00296C08(void) {
}

void RigidBody_Step(RigidBodyFull *body, f32 step) {
    VuVec pos;
    VuVec turn;
    VuMtx next;
    VuMtx cross;
    VuMtx change;

    RigidBody_UseForces(body, step);
    pos[0] = body->pos[0] + step * body->speed[0];
    pos[1] = body->pos[1] + step * body->speed[1];
    pos[2] = body->pos[2] + step * body->speed[2];
    turn[0] = step * body->turn[0];
    turn[1] = step * body->turn[1];
    turn[2] = step * body->turn[2];
    RigidMtx_SetCross(cross, turn);
    RigidMtx_Mul(change, body->mtx, cross);
    RigidMtx_Add(next, body->mtx, change);
    RigidMtx_Straighten(next);
    sceVu0CopyVector(body->pos, pos);
    sceVu0CopyMatrix(body->mtx, next);
}

/* At rest at this place. */
void RigidBody_SetPlace(RigidBodyFull *body, f32 *pos, VuMtx mtx) {
    sceVu0CopyVector(body->pos, pos);
    sceVu0CopyMatrix(body->mtx, mtx);
    sceVu0CopyVector(body->lastPos, body->pos);
    sceVu0CopyMatrix(body->lastMtx, body->mtx);
    body->speed[0] = 0.0f;
    body->speed[1] = 0.0f;
    body->speed[2] = 0.0f;
    body->speed[3] = 1.0f;
    body->force[0] = 0.0f;
    body->force[1] = 0.0f;
    body->force[2] = 0.0f;
    body->force[3] = 1.0f;
    body->torque[0] = 0.0f;
    body->torque[1] = 0.0f;
    body->torque[2] = 0.0f;
    body->torque[3] = 1.0f;
    body->turn[0] = 0.0f;
    body->turn[1] = 0.0f;
    body->turn[2] = 0.0f;
    body->turn[3] = 1.0f;
    body->spin[0] = 0.0f;
    body->spin[1] = 0.0f;
    body->spin[2] = 0.0f;
    body->spin[3] = 1.0f;
    body->moved = 0.0f;
}

void RigidBody_Reset(RigidBodyFull *body, f32 *pos, VuMtx mtx) {
    RigidBody_SetPlace(body, pos, mtx);
}

/* Remembers the place before the next steps. */
void RigidBody_KeepPlace(RigidBodyFull *body) {
    body->lastState = body->state;
    sceVu0CopyVector(body->lastPos, body->pos);
    sceVu0CopyMatrix(body->lastMtx, body->mtx);
    body->state &= 0xFF;
    body->unk210 = 0;
}

/* Gives it a speed; of the turning only the part about the vertical axis is replaced. */
void RigidBody_Throw(RigidBodyFull *body, f32 *speed, f32 *spin) {
    VuVec scene;
    VuVec local;
    VuVec part;

    sceVu0CopyVector(part, spin);
    RigidVec_ToScene(scene, part, body->mtx);
    RigidVec_ToBody(local, scene, body->mtx);
    body->spin[0] -= local[0];
    body->spin[1] -= local[1];
    body->spin[2] -= local[2];
    part[0] = 0.0f;
    part[1] = spin[1];
    part[2] = 0.0f;
    RigidVec_ToBody(local, part, body->mtx);
    body->spin[0] += local[0];
    body->spin[1] += local[1];
    body->spin[2] += local[2];
    body->speed[0] = speed[0];
    body->speed[1] = speed[1];
    body->speed[2] = speed[2];
}

static __inline__ f32 RigidVec_GetDist(f32 *a, f32 *b) {
    f32 result;

    COL_DIST(result, a, b);
    return result;
}

#define SLOW_BELOW(value, limit, rate) \
    if (ABS(value) < (limit)) { \
        value *= rate; \
    }

/* Lets slow turning die out. Returns 1, and puts the body back, when it has hardly moved in the last step. */
s32 RigidBody_Rest(RigidBodyFull *body) {
    f32 sum;

    body->moved = RigidVec_GetDist(body->pos, body->lastPos);
    sum = SIGN_ABS(body->turn[0]);
    sum += SIGN_ABS(body->turn[1]);
    sum += SIGN_ABS(body->turn[2]);
    SLOW_BELOW(body->turn[0], 0.1f, 0.2f);
    SLOW_BELOW(body->turn[1], 0.1f, 0.2f);
    SLOW_BELOW(body->turn[2], 0.1f, 0.2f);
    SLOW_BELOW(body->spin[0], 0.1f, 0.2f);
    SLOW_BELOW(body->spin[1], 0.1f, 0.2f);
    SLOW_BELOW(body->spin[2], 0.1f, 0.2f);
    SLOW_BELOW(body->turn[0], 0.15f, 0.7f);
    SLOW_BELOW(body->turn[1], 0.15f, 0.7f);
    SLOW_BELOW(body->turn[2], 0.15f, 0.7f);
    SLOW_BELOW(body->spin[0], 0.25f, 0.7f);
    SLOW_BELOW(body->spin[1], 0.25f, 0.7f);
    SLOW_BELOW(body->spin[2], 0.25f, 0.7f);
    if (body->moved <= 0.015f && sum < 0.2f) {
        sceVu0CopyVector(body->pos, body->lastPos);
        sceVu0CopyMatrix(body->mtx, body->lastMtx);
        return 1;
    }
    return 0;
}

void RigidBody_UpdateSphere(RigidBodyFull *body) {
    sceVu0CopyVector(body->sphere.pos, body->pos);
    sceVu0CopyVector(body->sphereStart.pos, body->pos);
}

/* The factor is 3/4 of pi in the original; the volume of a sphere has 4/3. */
void RigidBody_InitSphere(RigidBodyFull *body, void *contacts, f32 radius, f32 density) {
    VuVec pos;
    f32 mass;
    f32 inertia;

    memset(pos, 0, sizeof(pos));
    pos[3] = 1.0f;
    memset(body, 0, sizeof(*body));
    body->state = 1;
    ColSphere_Set(&body->sphereStart, pos, radius);
    sceVu0CopyVector(body->center, pos);
    mass = radius * (3.1415927f * 0.75f) * radius * radius * density;
    body->mass = mass;
    inertia = mass * radius * radius * 2.0f / 5.0f * 20.0f;
    body->inertia[0] = inertia;
    body->inertia[1] = inertia;
    body->inertia[2] = inertia;
    body->inertia[3] = 1.0f;
    body->sphere = body->sphereStart;
    body->contacts = contacts;
}
