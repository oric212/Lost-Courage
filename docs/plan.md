# Plan: the game from its C

## Goal

The game's own code runs from the decompiled C. The recompiled code started as the whole game and is replaced group by group, so there is a playable game at every step. The libraries (Sony, CRI, the C library) and the PS2's system functions stay recompiled (the user, 2026-12-25).

## State

| Step | State |
| --- | --- |
| 1. Trial | done |
| 2. Vector math | done |
| 3. All files | they run: 7,513 functions from C, 14 of the written ones stay recompiled; compared in one fight so far. Next: menus, story, other fights |
| 4. What is left of the game's code | open |
| 5. Extras | open |

## How it works

1. **Compile the C as it is.** GCC's x32 mode (`-mx32`) makes 64-bit code with 4-byte pointers, so every structure keeps its PS2 layout. The matching C stays the only source; what the PC needs differently stands behind `#ifdef`.
2. **Use the PS2's addresses.** The runtime's 32 MB of game memory lie at 0x00100000 and up in the PC program too. A pointer then has the same value in the C and in the recompiled code, and the variables come from `config/symbols`.
3. **Link the C into one block of its own,** loaded at a fixed address below 4 GB. The port's compiler (MSVC) has no such mode and never sees the C.
4. **Connect both sides with generated stubs:**
   - recompiled code calls C: the port's `replaceFunction` puts a stub at the function's address
   - C calls recompiled code: a stub copies the argument registers into the port's CPU context
   - C calls C through a slot, a jump that the runtime can turn to another function; so its hooks (fight starter, widescreen) and the switches still work
   - C calls through a pointer: the compiler sends these calls to a lookup by PS2 address (`-mindirect-branch=thunk-extern`)
5. **Every function has a switch,** C or recompiled: `BT2_GAME_OFF=<names, @file or all>`. When something breaks, halving the list finds the function. Functions that take a whole structure can only be switched all together.
6. **Unnamed constants** (strings, tables) lie at 0x00190000, over PS2 code that nothing runs any more, where recompiled code and transfers can read them.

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
| Arguments are worked out from left to right (`f(rand(), rand())`) | `game/arguments.py` puts them into variables first. `tools/check/call_order.py` compares the order of all calls with the PS2's code: 4 of 7,518 functions differ, none in a way that matters |
| A structure as an argument or result travels by its address | small C functions between the two sides, written by the build; also for files that declare it as a pointer |
| A function's address as a value | the PS2's address, which tables and recompiled code know |

Not handled, and reported by the script: 64-bit floats, and floats converted to 64-bit numbers.

## What was found (2026-12-25)

- **Float operations:** 20 million random cases give the same bits as the runtime's model of the PS2 (`runtime/ee/ps2_fpu.cpp`).
- **Single functions:** 1,612 were compared on their own calls in a fight. None differs in a way that matters: `Aura_TaskUpdate` (numbers that are never set), `Fighter_ClearBonuses` (a result that is never set), `Mem_Init` and `SceneModel_Create` (the library's own bookkeeping).
- **A whole fight** (`--battle 0,1,0`, 1,000 pictures): the fighters, the effects and the drawing lists end up equal. What differs is what the game copies from unused stack, and counters of the sound and loading.
- **One field less while loading:** the runtime tells time by counting calls, and the C makes others. So whole runs are compared by their memory at the end, no longer field by field.
- **Not played by hand yet,** and only this one fight was compared.

## Known difficulties

- **Stack.** The C needs more of the game's stack than the PS2 code did; the small stacks of side threads have to be watched.
- **Address 0.** The PS2 can read there, Windows cannot: a function that follows an empty pointer crashes.
- **The scratchpad** (0x70000000) is not at its address yet.
- **Game time.** The slots count the calls between C functions; loops in C are not counted.
- **Prototypes that disagree.** Three needed another C for the PC (`SceneModel_SetDrawA8`, `SpriteMtx_SetPos`, `StageFx_AddB`); the rest are harmless on the PC.
- **Hardware.** 14 functions wait for or write to the PS2's hardware and stay recompiled: `game/files.txt` names them.
- **The 8 functions that do not match the PS2's bytes** run from C as well. `Camera_MakeField` and `Bloom_Draw` were equal in 100 calls each; the fight does not use the other six, so they are untested.
- **Values that the C leaves unset** (bt2-decomp's `docs/original_bugs.md`) need a value on the PC.
- **The port's extras.** Some patch the game's instructions or hook single functions (widescreen, 60 fps, online). In C they have to be written into the function.

## Steps

Each step ends with a playable game and a commit.

1. **Trial.** Done.
2. **Vector math.** Done.
3. **All files.**
   *Done when* fights, menus and story pass their comparison.
4. **The rest of the game's code:** the 14 functions for the hardware, and tests for the six that do not match and have not run yet.
   *Done when* no recompiled function of the game's own code runs.
5. **Extras** connected again, one at a time.

## How it is checked

- **Single functions:** `tools/run.py --battle 0,1,0 --check <file> --calls 3 --part 0/4` (and 1/4 to 3/4 at the same time). Each call runs twice from the same state, C and recompiled; memory, registers and result are compared. It takes the functions that only compute, down to the last one they call (`build/game/pure.txt`). `--selftest` calls them with made-up arguments first; it suits `sys/`.
- **A whole run:** the same fight with the C and with `BT2_GAME_OFF=all`; then `tools/check/compare_memory.py`.
- **By eye and ear:** the user, at the end of steps 3 to 5.
- **The decompilation:** both images stay byte-identical after every change to the C.
