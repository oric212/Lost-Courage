#ifndef PATCHED_H
#define PATCHED_H

/*
 * Numbers that the PC version changes while it runs (widescreen). It writes them to the PS2's addresses, as patches
 * of the PS2 game do: into the constant, or into the `lui` instruction that holds its upper half.
 */
#ifdef BT2_PC
static inline f32 Patched_FromLui(u32 addr) {
    union {
        u32 word;
        f32 value;
    } bits;

    bits.word = *(u32 *)addr << 16;
    return bits.value;
}
#define PATCHED(addr, value) (*(f32 *)(addr))
#define PATCHED_LUI(addr, value) Patched_FromLui(addr)
#else
#define PATCHED(addr, value) value
#define PATCHED_LUI(addr, value) value
#endif

#endif
