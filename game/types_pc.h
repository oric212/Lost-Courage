/* Replaces the decompilation's types.h: `long` is 64 bits wide on the PS2, but 32 in GCC's x32 mode. */
#define TYPES_H
typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef unsigned int u128 __attribute__((mode(TI)));
