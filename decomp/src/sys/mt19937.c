#include "common.h"
#include "sys/mt19937.h"

/* Random numbers from the Mersenne Twister. The method and the constants are those of the public mt19937ar.c. */

#define N 624
#define M 397
#define MATRIX_A 0x9908B0DFUL
#define UPPER_MASK 0x80000000UL
#define LOWER_MASK 0x7FFFFFFFUL

extern u32 mt[N];

s32 mti = N + 1; /* so large: not seeded yet */
u32 mag01[2] __attribute__((aligned(8))) = { 0, MATRIX_A };

void init_genrand(u32 s) {
    mt[0] = s & 0xFFFFFFFFUL;
    for (mti = 1; mti < N; mti++) {
        mt[mti] = 1812433253UL * (mt[mti - 1] ^ (mt[mti - 1] >> 30)) + mti;
        mt[mti] &= 0xFFFFFFFFUL;
    }
}

void init_by_array(u32 *key, u32 length) {
    s32 i, j, k;

    init_genrand(19650218UL);
    i = 1;
    j = 0;
    k = N > length ? N : length;
    for (; k; k--) {
        mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1664525UL)) + key[j] + j;
        mt[i] &= 0xFFFFFFFFUL;
        i++;
        j++;
        if (i >= N) {
            mt[0] = mt[N - 1];
            i = 1;
        }
        if (j >= length) {
            j = 0;
        }
    }
    for (k = N - 1; k; k--) {
        mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1566083941UL)) - i;
        mt[i] &= 0xFFFFFFFFUL;
        i++;
        if (i >= N) {
            mt[0] = mt[N - 1];
            i = 1;
        }
    }
    mt[0] = 0x80000000UL;
}

u32 genrand_int32(void) {
    u32 y;

    if (mti >= N) {
        s32 kk;

        if (mti == N + 1) {
            init_genrand(5489UL);
        }
        for (kk = 0; kk < N - M; kk++) {
            y = (mt[kk] & UPPER_MASK) | (mt[kk + 1] & LOWER_MASK);
            mt[kk] = mt[kk + M] ^ (y >> 1) ^ mag01[y & 1];
        }
        for (; kk < N - 1; kk++) {
            y = (mt[kk] & UPPER_MASK) | (mt[kk + 1] & LOWER_MASK);
            mt[kk] = mt[kk + (M - N)] ^ (y >> 1) ^ mag01[y & 1];
        }
        y = (mt[N - 1] & UPPER_MASK) | (mt[0] & LOWER_MASK);
        mt[N - 1] = mt[M - 1] ^ (y >> 1) ^ mag01[y & 1];
        mti = 0;
    }
    y = mt[mti++];
    y ^= y >> 11;
    y ^= (y << 7) & 0x9D2C5680UL;
    y ^= (y << 15) & 0xEFC60000UL;
    y ^= y >> 18;
    return y;
}

s32 genrand_int31(void) {
    return (s32)(genrand_int32() >> 1);
}

double genrand_real1(void) {
    return genrand_int32() * (1.0 / 4294967295.0);
}

double genrand_real2(void) {
    return genrand_int32() * (1.0 / 4294967296.0);
}

double genrand_real3(void) {
    return ((double)genrand_int32() + 0.5) * (1.0 / 4294967296.0);
}

double genrand_res53(void) {
    u32 a = genrand_int32() >> 5, b = genrand_int32() >> 6;

    return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
}
