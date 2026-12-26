#include "common.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Small calculations for the effects. */

s32 Side_GetOther(s32 side); /* the opponent's side */
void Side_GetPos(s32 side, f32 *pos);
f32 Side_GetGroundY(s32 side); /* the height of the ground below (guess) */

/* Gives a vector a length. */
void EftMath_SetLength(f32 *out, f32 *in, f32 length) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vmul.xyz $vf5,$vf4,$vf4\n"
        "vadday.x $ACC,$vf5,$vf5y\n"
        "vmaddz.x $vf5,$vf15,$vf5z\n"
        "vrsqrt $Q,$vf0w,$vf5x\n"
        "vwaitq\n"
        "vmulq.xyz $vf4,$vf4,$Q\n"
        "mfc1 $8,%2\n"
        "qmtc2.ni $8,$vf5\n"
        "vmulx.xyz $vf4,$vf4,$vf5x\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in), "f"(length)
        : "$8", "memory");
}

/* From a fighter to the opponent. */
void EftMath_GetToOpponent(s32 side, f32 *out) {
    VuVec to;
    VuVec from;

    Side_GetPos(Side_GetOther(side), to);
    Side_GetPos(side, from);
    Vec4_Sub(out, to, from);
}

/* The square of the distance between the two fighters. */
f32 EftMath_GetFighterDistSq(void) {
    VuVec a;
    VuVec b;
    VuVec diff;

    Side_GetPos(0, a);
    Side_GetPos(1, b);
    Vec4_Sub(diff, a, b);
    return Vec3_Dot(diff, diff);
}

/* The place on the ground below a fighter. */
void EftMath_GetGroundPos(s32 side, f32 *pos) {
    Side_GetPos(side, pos);
    pos[1] = Side_GetGroundY(side);
}

/* A quarter turn around y. */
void EftMath_TurnY(f32 *out, f32 *in) {
    out[0] = in[2];
    out[1] = in[1];
    out[2] = -in[0];
    out[3] = in[3];
}

f32 EftMath_Lerp(f32 a, f32 b, f32 rate) {
    return a + (b - a) * rate;
}
