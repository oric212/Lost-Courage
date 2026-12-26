#include "common.h"
#include "sys/rand_mt.h"

/*
 * The game's way to the Mersenne Twister of mt19937.c. Its prototypes were others here: the calls pass 64 bits, as
 * `unsigned long` would be, while mt19937.c works with 32.
 */
void init_genrand(u64 s);
u64 genrand_int32(void);

void RandMt_Seed(u32 seed) {
    init_genrand(seed);
}

s32 RandMt_Get(void) {
    return genrand_int32();
}
