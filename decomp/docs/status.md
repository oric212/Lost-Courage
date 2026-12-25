# Status

Written 2026-12-25. Rewrite this file when the state changes. `python scripts/progress.py` gives the current figures.

## Figures

| | Main executable | Overlay `DBZP.BIN` |
| --- | --- | --- |
| Rebuilt image | byte-identical | byte-identical |
| Game code in C | 87.64 % | 1.78 % |
| Functions that match | 6,293 | 15 |
| Written, but not matching yet | 87 | 1 |
| Not begun | about 755 | 460 |

## What is done

In C are:

| From | To | |
| --- | --- | --- |
| 0x100258 | 0x2634F0 | start-up, battle, effects, fighters, menu screens, models |
| 0x26BB48 | 0x2806E0 | moving pictures of the menus, stage, effects over the screen |
| 0x288340 | 0x29FEB0 | memory card, memory, controllers, collisions, sound, loading, scripts |
| 0x41BF08 | 0x41C8D8 | overlay: greeting |
| 0x41FAD8 | 0x421300 | overlay: introduction to a scene |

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

[text_map.md](text_map.md) lists every file with its address range.

The compiler is settled: ee-gcc 2.96 with `-O2 -fno-strict-aliasing -G8`.

## Where to go on

1. The rest of the main executable: 0x2634F0 to 0x26BB48 (models), 0x2806E0 to 0x288340 (drawing), 0x29FEB0 to 0x2B2388 (texts, story). Helpers are at work on all of it; their files that are not linked yet are not in the repository.
2. The overlay, one block for each original file ([text_map.md](text_map.md)). Its files are in `src/menu/`; `greeting.c` and `scene_intro.c` are the models.
3. The functions that do not match, only with a new idea: [open_questions.md](open_questions.md).

Not checked: the native build of `port/` has not been run from its new place. Its 434 Python tests pass there.

## Decided by the user

- The project lives in `D:\Cs\Cpp\bt2-decomp` (2026-12-24).
- From Tenkaichi3Decomp only names and notes, no C code (2026-12-24).
- Commits are the checkpoints; pushing only on request (2026-12-24).
- Helper agents work in parallel, each on one block with a short brief; more than three at a time are allowed (2026-12-25).
- Bugs of the original game are documented (2026-12-25).
- Documents are structured and not dense (2026-12-25).
- The present pass goes on through the roadmap until it is finished (2026-12-25).
