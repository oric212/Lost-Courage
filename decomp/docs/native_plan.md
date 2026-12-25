# Plan: a native version from this C

Written 2026-12-25. Nothing of it is built yet except the tests below. The open decisions wait for the user.

## Goal

The game runs on the PC from this project's C. The recompiled code of `port/` starts as the whole game and is replaced group by group, so there is a playable game at every step.

## How it works

1. **Compile the C as it is.** GCC's x32 mode (`-mx32`) makes 64-bit code with 4-byte pointers, so every structure keeps its PS2 layout. The matching C stays the only source; what the PC needs differently stands behind `#ifdef`.
2. **Use the PS2's addresses.** The runtime's 32 MB of game memory lie at 0x00100000 and up in the PC program too. A pointer then has the same value in the C and in the recompiled code, and the variables come from `config/symbols`.
3. **Link the C into one block of its own,** loaded at a fixed address below 4 GB. The port's compiler (MSVC) has no such mode and never sees the C.
4. **Connect both sides with generated stubs:**
   - recompiled code calls C: the port's `replaceFunction` puts a stub at the function's address
   - C calls recompiled code: a stub copies the argument registers into the port's CPU context
   - C calls through a pointer: the compiler sends these calls to a lookup by PS2 address (`-mindirect-branch=thunk-extern`)
5. **Every function has a switch,** C or recompiled. When something breaks, halving the list finds the function.

## What was tested (2026-12-25)

| Question | Result |
| --- | --- |
| Does the C compile for the PC unchanged? | 363 of 392 files with GCC 11; the other 29 fail only on PS2 assembly |
| Are the structures laid out the same? | yes, all 999 whose size is noted; nine first seemed to differ, but only because single files use the same name for a view of their own |
| Are the PS2's addresses free on Windows? | yes, in three runs of a small process; not tested in the port's program |
| Does such code run in a 64-bit Windows program? | yes: `mt19937.c` with its state in low memory gives the reference values, first and 10,000th |

Not tested: the stubs, floats, and anything together with the port.

## Known difficulties

- **Floats.** The PS2 rounds toward zero and has no infinity. Setting the processor to round that way covers most of it; overflow and a few multiplications need care. A small difference can change a fight, so this is compared first.
- **Stack and constants.** Recompiled code only reaches the 32 MB. The C's stack and the constants it passes on must lie there, or the runtime must learn a second area.
- **Game time.** The port counts calls and loops of the recompiled code to tell time in busy waits. C does not count; such loops need a hook.
- **Waiting threads.** The port pauses a thread in the middle of a function; that has to work with C on the stack.
- **64-bit arguments and prototypes that disagree.** The stubs need the right types; the cases are listed in [open_questions.md](open_questions.md).
- **PS2 assembly:** 142 functions in 25 files, 101 of them the vector math in `src/sys/vu0.c`. They stay recompiled until written for the PC.
- **The 8 functions that do not match** stay recompiled until their C is tested.
- **Values that the C leaves unset** ([original_bugs.md](original_bugs.md)) need a value on the PC.
- **The port's extras.** Some patch the game's instructions or hook single functions (widescreen, 60 fps, online). In C they have to be written into the function.

## Steps

Each step ends with a playable game and a commit.

1. **Trial.** Build the block, the stubs and the switch. Groups: random numbers (`mt19937`, `rand_mt`), lists (`sys/list`), one group with floats (`sys/quat`, `sys/hermite`).
   *Done when* each function gives the same memory and result as the recompiled one, and a scripted fight runs the same with them.
2. **Vector math.** `sys/vu0.c` and `sys/mtx_stack.c` for the PC, compared bit by bit.
   *Done when* a fight's memory is equal, field by field, without the stacks.
3. **All files without assembly,** in groups: shared parts, menus, story, fighters, effects, drawing.
   *Done when* every group passes its comparison in fights, menus and story.
4. **The rest of the game's code:** the other assembly functions and the 8 that do not match.
   *Done when* no recompiled function of the game's own code runs.
5. **Libraries.** About 4,000 functions of Sony, CRI and the C library are still recompiled. Those the game uses get PC versions at their public calls; the port's services already answer much of what lies below.
   *Done when* the program holds no recompiled code.
6. **Extras** connected again, one at a time.

## How it is checked

- **One function:** both versions run on the same state, then memory and result are compared. The port has this for its own replacements (`BT2_NATIVE_CHECK`).
- **A whole run:** a hash of the game's memory per field (`BT2_STATE_HASH`), stacks left out, over scripted fights.
- **By eye and ear:** the user, at the end of steps 3 to 6.
- **The decompilation:** both images stay byte-identical after every change to the C.

## Decisions for the user

1. **Place.** Suggested: a folder `native/` here, which builds with the port's runtime. `port/` and BT2-Recomp stay as they are; the few changes the runtime needs are kept as replaced files in `native/`.
2. **Compiler.** Suggested: a build container of its own with GCC. That is a download, asked for with name, source and size when it comes to it. The trial can use the image `bt3-port-release:jammy`, which is already on this PC.
3. **End point.** Step 4 already is "the game's own code in C". Step 5 is much work for little that a player sees; it can be decided after step 4.
4. **Publishing.** The built program would contain the game's code compiled from this C. Nothing is published without the user's word.
