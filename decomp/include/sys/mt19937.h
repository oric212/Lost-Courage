#ifndef SYS_MT19937_H
#define SYS_MT19937_H

#include "types.h"

/* The Mersenne Twister of Matsumoto and Nishimura (mt19937ar.c, 2002), with its own names. */
void init_genrand(u32 s);
void init_by_array(u32 *key, u32 length);
u32 genrand_int32(void);
s32 genrand_int31(void);
double genrand_real1(void); /* 0 to 1, both included */
double genrand_real2(void); /* without 1 */
double genrand_real3(void); /* without 0 and 1 */
double genrand_res53(void); /* 53 bits */

#endif
