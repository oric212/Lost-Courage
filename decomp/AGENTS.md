# BT2 decomp: working instructions

A matching decompilation of *Dragon Ball Z: Budokai Tenkaichi 2* (PS2, USA, SLUS-21441): C that the game's own compiler turns into exactly the original bytes. The working method is that of [Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp). The native PC version made from this C is a project of its own, `../BT2-Native`.

## Start of a session

1. Read [status.md](docs/status.md): what is done, what is open, what waits for the user.
2. For "continue", take the next item of [roadmap.md](docs/roadmap.md) and go on from one to the next until the user says stop.
3. Before writing C, read [decomp_guide.md](docs/decomp_guide.md); when a function resists, look its difference up in [compiler_lessons.md](docs/compiler_lessons.md).

## Rules

- **What counts as done:** a function counts only when `fdiff.py` prints `OK` for it, and a file only when the linked image is byte-identical. Never report a match that was not seen.
- **Tenkaichi3Decomp gives names and notes only** (the user, 2026-12-24). Use its symbol names, documents and compiler lessons to recognise and understand BT2's functions. Never copy its C code, whole or in part, also where BT2's bytes are the same: BT2's C is written from BT2's disassembly.
- **Names need evidence.** Put the reason in a `//` comment above the entry; end the line with `// guess` when it is an inference. A name taken from BT3 says so and is a guess until BT2's code confirms it.
- **No game content in the repository:** executables, disc images, assets, split assembly and generated files stay ignored (`disc/`, `asm/`, `assets/`, `build/`).
- **Downloads need the user's yes,** each with its name, source and size.
- **Commit at every verified checkpoint** (the user, 2026-12-24): both images byte-identical, every function of the linked files `OK`. Review the staged files first. Messages describe the change, without tool or assistant attribution lines. Push only when the user asks.
- **This repository holds the decompilation only** (the user, 2026-12-25). No files of BT2-Recomp; what the PC version takes from it goes to `../BT2-Native`.
- **The only author is the user** (2026-12-25): no other names in commits, no co-author lines, in both repositories.
- **Bugs of the original game** go into [original_bugs.md](docs/original_bugs.md) (the user, 2026-12-25): the function, what it does, what was probably meant. The C keeps them.
- **Rewrite documents, don't append:** one fact in one place, nothing outdated beside something new. Keep them structured and easy to scan: headings, short entries, no long paragraphs (the user, 2026-12-25).

## Parallel work

Only when the user asks for it. Each worker owns one address range, its C files, headers and one symbol file, and runs only `fdiff.py`. One integrator edits `config/*.yaml`, runs `configure.py` and `ninja`, and checks the images.
