# Status

Written 2026-12-25. Rewrite this file when the state changes. `python scripts/progress.py` gives the current figures.

## Figures

| | Main executable | Overlay `DBZP.BIN` |
| --- | --- | --- |
| Rebuilt image | byte-identical | byte-identical |
| Game code in C | 79.19 % | 0 % |
| Functions that match | 5,662 | 0 |
| Written, but not matching yet | 77 | 0 |
| Not begun | about 1,290 | about 494 |

## What is done

Everything from 0x100258 to 0x25E2D0 is written in C, then the player of the menus' movies from 0x26BB48 to 0x2712B0, and memory card, memory and controllers from 0x288340 to 0x28C648:

- start-up, files, streamed sound
- the frame of a battle: set-up, phases, menus, on-screen display
- hit tests, the stage, the opponent controlled by the console
- random numbers, vectors, matrices, polygons
- the effects: stages, attack kinds, blasts, auras, ground
- the fighters: motions, camera, health and ki, controllers, sounds, every state that they can be in, and the values of the characters
- dropped items, bodies that bounce over the stage, the screen fade, the shop
- shared parts of the menu screens: the password window, lists of characters, texts and numbers, films
- the screen where a character gets its items, the item list, and the screen where a team is put together
- the screens around the story: choosing an item, the reward after a battle, saving, the windows over the map
- the memory card, allocation, transfers and controllers
- the cameras: recorded, shaken, moved with the pad, one or two views; the start of the fighters' models
- the player of the menus' moving pictures (converted Flash movies), and the change of the two frame buffers

[text_map.md](text_map.md) lists every file with its address range.

The compiler is settled: ee-gcc 2.96 with `-O2 -fno-strict-aliasing -G8`.

## Where to go on

1. The rest of the main executable: 0x25E2D0 to 0x26BB48 (models), 0x2712B0 to 0x288340 (stage, drawing), 0x28C648 to 0x2B2388. Helpers are at work on it up to 0x29FEB0; their files that are not linked yet are not in the repository.
2. The table of the fighters' states, 0x3438E0 to 0x344730 in `.data`: 229 entries of four functions each (begin, each picture, choose the next state, end). All its functions are in C, so it can be written in C too.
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
