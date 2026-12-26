#include "common.h"
#include "sys/hermite.h"

/* From a (time 0) to b (time 1); slopeA and slopeB are the speeds at both ends. */
void Vec3_Hermite(f32 *out, f32 *a, f32 *b, f32 *slopeA, f32 *slopeB, f32 time) {
    f32 h0 = (time - 1.0f) * (time - 1.0f) * (2.0f * time + 1.0f);
    f32 h1 = time * time * (3.0f - 2.0f * time);
    f32 h2 = (1.0f - time) * (1.0f - time) * time;
    f32 h3 = (time - 1.0f) * time * time;

    out[0] = h0 * a[0] + h1 * b[0] + h2 * slopeA[0] + h3 * slopeB[0];
    out[1] = h0 * a[1] + h1 * b[1] + h2 * slopeA[1] + h3 * slopeB[1];
    out[2] = h0 * a[2] + h1 * b[2] + h2 * slopeA[2] + h3 * slopeB[2];
}
