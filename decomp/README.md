# BT2 decomp

A matching decompilation of **Dragon Ball Z: Budokai Tenkaichi 2** (PlayStation 2, USA, SLUS-21441): C source that Sony's original compiler turns into the same bytes as the game on the disc.

**State:** both executables rebuild byte-identical. All of the game's own code is written in C, and every function matches. See [docs/status.md](docs/status.md) and `python scripts/progress.py`.

This repository contains no game data. You need your own copy of the game.

## Setting up

Needs Python 3.12 or newer and Docker.

```
python scripts/extract.py <folder with SLUS_214.41 and BIN/DBZP.BIN>
python scripts/setup_tools.py --go
python scripts/dev.py python3 configure.py
python scripts/dev.py ninja
```

Without a folder, `extract.py` looks in `../../BT2-Recomp/rom/`, seen from `decomp/` in Lost Courage. `setup_tools.py` without `--go` only lists its downloads.

## Layout

| Path | Contents |
| --- | --- |
| `src/`, `include/` | The game's code in C |
| `config/` | How the executables are split (`*.yaml`) and what is named (`symbols/`) |
| `scripts/` | Extraction, comparison (`fdiff.py`), progress |
| `docs/` | [Status](docs/status.md), [roadmap](docs/roadmap.md), [guide](docs/decomp_guide.md), [compiler lessons](docs/compiler_lessons.md), [code map](docs/text_map.md), [open questions](docs/open_questions.md), [bugs of the original](docs/original_bugs.md) |

The PC version made from this code is [Lost Courage](https://github.com/oric212/Lost-Courage).

## Credits and licence

- [BT2-Recomp](https://github.com/oric212/BT2-Recomp) by oric212: the map of the functions that the split began with. The PC version of the game.
- [Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp) by z3xox and contributors: the working method, compiler findings and names. None of its C code is used.
- [splat](https://github.com/ethteck/splat), [decomp.me's compilers](https://github.com/decompme/compilers) and [decompals' binutils](https://github.com/decompals/binutils-mips-ps2-decompals): the tools.

The scripts are under the GPL-3.0 ([LICENSE](LICENSE)).

The game's code belongs to its rights holders. This is an unofficial fan project, not affiliated with Spike or Bandai Namco.
