# Status

Written 2026-12-25. Rewrite this file when the state changes. `python scripts/progress.py` gives the current figures.

## Figures

| | Main executable | Overlay `DBZP.BIN` |
| --- | --- | --- |
| Rebuilt image | byte-identical | byte-identical |
| Game code in C | 99.38 % | 99.82 % |
| Functions that match | 7,040 | 493 |
| Written, but not matching yet | 7 | 1 |
| Not begun | none | none |

## What is done

Every function of the game's own code is written in C: 0x100258 to 0x2B24C8 in the main executable, 0x3B3100 to 0x421300 in the overlay. Those that do not match yet are in the files too; the image takes them from the assembly.

In more detail:

- start-up, files, streamed sound
- the frame of a battle: set-up, phases, menus, on-screen display
- hit tests, the stage, the opponent controlled by the console
- random numbers, vectors, matrices, polygons
- the effects: stages, attack kinds, blasts, auras, ground
- the fighters: motions, camera, health and ki, controllers, sounds, every state that they can be in with the table of them, and the values of the characters
- dropped items, bodies that bounce over the stage, the screen fade, the shop
- shared parts of the menu screens: the password window, lists of characters, texts and numbers, films
- the screen where a character gets its items, the item list, and the screen where a team is put together
- the screens around the story: choosing an item, the reward after a battle, saving, the windows over the map
- the memory card, allocation, transfers and controllers
- the cameras: recorded, shaken, moved with the pad, one or two views; the fighters' models with their motions, marks and glow, and the models of the scenes
- the drawing of the stage: its file, zones, things that move or break, light and sounds; pictures on the screen
- effects over the whole screen: motion blur, bloom, outlines, ripples and others
- shapes for collisions, bodies that push each other, rotations, matrices, the calls to the sound processor, the loading screen, the player of the scripts
- the player of the menus' moving pictures (converted Flash movies), and the change of the two frame buffers
- the colours by depth, shock waves, curtains, the passwords
- the story: its state, the characters and places, the figures on the map
- the overlay: title, main menu, passwords, tournaments, the fusion of items, the guide, options, training, Ultimate Battle, duels, the choice of a story

[text_map.md](text_map.md) lists every file with its address range.

The compiler is settled: ee-gcc 2.96 with `-O2 -fno-strict-aliasing -G8`.

## Where to go on

1. The native version: [native_plan.md](native_plan.md). It waits for the user's decisions, then starts with step 1, the trial.
2. The 8 functions that do not match, only with a new idea: [open_questions.md](open_questions.md).
3. Better names, and one shared header where several files have a view of their own of the same structure ([roadmap.md](roadmap.md)).

Not checked: the native build of `port/` has not been run from its new place. Its 434 Python tests pass there.

## Decided by the user

- The project lives in `D:\Cs\Cpp\bt2-decomp` (2026-12-24).
- From Tenkaichi3Decomp only names and notes, no C code (2026-12-24).
- Commits are the checkpoints; pushing only on request (2026-12-24).
- Helper agents work in parallel, each on one block with a short brief; more than three at a time are allowed (2026-12-25).
- Bugs of the original game are documented (2026-12-25).
- Documents are structured and not dense (2026-12-25).
- The matching work is finished first; then the native version is planned together (2026-12-25).
