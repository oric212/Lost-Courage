# Plan: the game from its C

## Goal

The game's own code runs from the decompiled C. The recompiled code started as the whole game and is replaced group by group, so there is a playable game at every step. The libraries (Sony, CRI, the C library) and the PS2's system functions stay recompiled (the user, 2026-12-25).

## State

| Step | State |
| --- | --- |
| 1. Trial: 5 files, 49 functions | done |
| 2. Vector math: 4 files, 162 functions | done |
| 3. All other files | next: they all compile, but do not link yet |
| 4 and 5 | open |

## How it works

1. **Compile the C as it is.** GCC's x32 mode (`-mx32`) makes 64-bit code with 4-byte pointers, so every structure keeps its PS2 layout. The matching C stays the only source; what the PC needs differently stands behind `#ifdef`.
2. **Use the PS2's addresses.** The runtime's 32 MB of game memory lie at 0x00100000 and up in the PC program too. A pointer then has the same value in the C and in the recompiled code, and the variables come from `config/symbols`.
3. **Link the C into one block of its own,** loaded at a fixed address below 4 GB. The port's compiler (MSVC) has no such mode and never sees the C.
4. **Connect both sides with generated stubs:**
   - recompiled code calls C: the port's `replaceFunction` puts a stub at the function's address
   - C calls recompiled code: a stub copies the argument registers into the port's CPU context
   - C calls through a pointer: the compiler sends these calls to a lookup by PS2 address (`-mindirect-branch=thunk-extern`)
5. **Every function has a switch,** C or recompiled. When something breaks, halving the list finds the function.

The bridge is in `runtime/native/`: `low_memory` (main RAM at the PS2's addresses), `game_block` (loads the block, passes arguments and results) and `bridge.asm` (changes stack and float mode). While C runs it uses the game's own stack.

`game/build.py` adapts what the PS2 and its compiler do differently:

| Difference | What the build does |
| --- | --- |
| Adding and subtracting drop low bits of the smaller number | the compiler's `addss` and `subss` are replaced in its assembly |
| Multiplying rounds toward zero; no denormals | the processor's float mode while C runs |
| Dividing and square roots round to nearest; dividing by zero gives the largest number | replaced, as above |
| Converting to a whole number stops at the limits | replaced, as above |
| Constants are cut off, not rounded, also calculated ones (`1.0f / 511.0f`) | written into the preprocessed C as exact numbers; 159 of the 552 constants would be wrong |
| The compiler must not work out `acosf(1.0f)` itself | its own math functions are off |
| Assembly for the PS2 inside the C | `game/ps2_asm.py` translates it, instruction by instruction; the vector unit's registers are the runtime's, so recompiled code sees the same ones |

Not handled, and reported by the script: 64-bit floats, and floats converted to 64-bit numbers.

## What was found (2026-12-25)

- **Float operations:** 20 million random cases give the same bits as the runtime's model of the PS2 (`runtime/ee/ps2_fpu.cpp`).
- **Single functions:** see the table under "How it is checked".
- **A whole fight** (`--battle 0,1,0`, 1,000 pictures, 2,385 fields): memory without the main stack is equal but for numbers that the game copies from unused stack:
  - bytes 8 to 15 of `SwarmParam`, the gap in front of `pos`, never read (fields 1792 to 1849)
  - the fourth number of a vector in 37 entries of 0xD0 bytes, probably `AuraFlame` (from field 2180); nothing else changes after it
- **Two runs with the C** agree on every field.
- **Not played by hand yet,** and only this one fight was compared.

## Known difficulties

- **Constants.** Recompiled code only reaches the 32 MB. Strings and tables that the C passes on must lie there, or the runtime must learn a second area.
- **Stack.** The C needs more of the game's stack than the PS2 code did; the small stacks of side threads have to be watched.
- **Address 0.** The PS2 can read there, Windows cannot: a function that follows an empty pointer crashes.
- **The scratchpad** (0x70000000) is not at its address yet.
- **Game time.** The port counts calls and loops of the recompiled code to tell time in busy waits. C does not count; such loops need a hook.
- **Waiting threads.** The port pauses a thread in the middle of a function; that has to work with C on the stack.
- **64-bit arguments and prototypes that disagree.** The stubs need the right types; the cases are listed in bt2-decomp's `docs/open_questions.md`.
- **PS2 assembly that is not translated:** `Dma_WaitVif1`, `Dma_WaitVu1`, `File_VblankCallback`. They wait for or switch the hardware and stay recompiled.
- **The 8 functions that do not match** stay recompiled until their C is tested.
- **Values that the C leaves unset** (bt2-decomp's `docs/original_bugs.md`) need a value on the PC.
- **The port's extras.** Some patch the game's instructions or hook single functions (widescreen, 60 fps, online). In C they have to be written into the function.

## Steps

Each step ends with a playable game and a commit.

1. **Trial.** Done: `sys/mt19937`, `sys/rand_mt`, `sys/list`, `sys/quat`, `sys/hermite`.
2. **Vector math.** Done: `sys/vu0`, `sys/mtx_stack`, `sys/rand`, `sys/mathf`.
3. **All other files,** in groups: shared parts, menus, story, fighters, effects, drawing.
   *Done when* every group passes its comparison in fights, menus and story.
4. **The rest of the game's code:** the 8 functions that do not match, and those the bridge cannot call yet.
   *Done when* no recompiled function of the game's own code runs.
5. **Extras** connected again, one at a time.

## How it is checked

- **Single functions:** `tools/run.py --battle 0,1,0 --check <file> --selftest 24`. Each call runs twice from the same state, C and recompiled; memory, registers and result are compared. The self-test calls every function with made-up arguments first.
- **A whole run:** `--hash <file>` with and without `--recompiled`, then `tools/check/compare_state_hash.py`.
- **By eye and ear:** the user, at the end of steps 3 to 5.
- **The decompilation:** both images stay byte-identical after every change to the C.

| Functions in C | Result |
| --- | --- |
| 209 of 211 | equal in 5 to 9 self-tests each |
| `List_AddBefore`, `List_AddAfter` | equal but for v0: they are declared to return a number and never set one |
