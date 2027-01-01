# Lost Courage: working instructions

The PC version of *Dragon Ball Z: Budokai Tenkaichi 2* that runs from its decompiled C, in [decomp/](decomp). Start with [docs/plan.md](docs/plan.md): it says how it works, what is done and what is next.

## Rules

- **Settings and enhancements: the C first** (the user, 2026-12-25). For each one, new or taken from BT2-Recomp, look first for a simpler way in the game's own C (behind `#ifdef BT2_PC`). A hook from outside stays only where that is not simpler, and its comment says why.
- **The game's C is in `decomp/`** (the user, 2026-12-26), with [instructions of its own](decomp/AGENTS.md). Both images must stay byte-identical after every change to it. What the PC needs differently stands there behind `#ifdef BT2_PC`.
- **[BT2-Decompiled](https://github.com/oric212/BT2-Decompiled) stays the original game's code, unmodified** (the user, 2026-12-26). `BT2_PC` parts never go there; new names and other work on the original's C may, once both images match there too.
- **A function counts as running from C** only when the check against the recompiled function (`tools/run.py --check`) showed no difference that the plan does not explain. Never report a result that was not seen.
- **No game content in the repository:** no disc images, executables, assets, recompiled code or compiled C. They stay in `build/`, `recompiled/`, `data/`, `saves/` and `dist/`. A release holds the compiled program, nothing of the disc.
- **The original renderer (paraLLEl-GS and its passes) is kept whole** (the user, 2026-12-27): it is the reference for the new one ([docs/renderer.md](docs/renderer.md)), which stands beside it behind a switch of its own.
- **Test runs make no sound** (the user, 2026-12-27) and open no window where that is possible.
- **Nothing outside this folder is needed** (the user, 2027-01-01). `recompiled/` holds the recompiled code and the open-source parts, taken once from BT2-Recomp (`tools/build/take_recompiled.py`); it is only read, and never deleted: BT2-Recomp would have to be built again. [NOTICE.md](NOTICE.md) says which files of this repository came from there and were changed.
- **The repository is public** (the user, 2027-01-01). Publishing a build needs the user's word each time; [BUILDING.md](docs/guides/BUILDING.md#make-a-release) says how. BT2-Decompiled is private: no links to it in what players read.
- **The only author is the user:** no other names in commits, no co-author lines, no tool or assistant attribution (2026-12-25).
- **Commit at every verified checkpoint.** Review the staged files first.
- **Downloads need the user's yes,** each with its name, source and size.
- **Rewrite documents, don't append:** one fact in one place, structured, short.
