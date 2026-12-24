#ifndef TYPES_H
#define TYPES_H

/* `long` is 64 bits wide with ee-gcc. */
typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;
typedef long s64;
typedef unsigned long u64;
typedef float f32;
/* A whole quadword, for clearing one at once. */
typedef unsigned int u128 __attribute__((mode(TI)));

#endif
