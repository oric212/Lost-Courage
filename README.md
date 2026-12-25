# BT2-Native

A PC version of **Dragon Ball Z: Budokai Tenkaichi 2** (PlayStation 2, USA, SLUS-21441) that is to run from the game's own code as C, taken from the matching decompilation *bt2-decomp*.

## State

Early, and for Windows only. The game starts and plays fights with **7,513 functions from C**, all but 14 of those written in the decompilation. In one computer-against-computer fight of 1,000 pictures this gives the same fighters, effects and drawing lists as the recompiled code; 1,612 functions were also compared call by call. Menus and the story have not been tested yet, and nobody has played it by hand. The next steps are in [docs/plan.md](docs/plan.md).

To play the game today, use [BT2-Recomp](https://github.com/oric212/BT2-Recomp): it is finished and has settings, a launcher and online play. This project has none of these yet.

## How it works

- The C is compiled for the PC with 32-bit pointers, and the game's memory lies at the same addresses as on the PS2. So the C needs no changes and shares its data with the recompiled code.
- Every function runs either from C or recompiled, so the game stays complete while the C takes over.
- The libraries of Sony, CRI and the C compiler stay recompiled.
- The runtime (memory, graphics, sound, disc, controllers) comes from BT2-Recomp.

## Building

This repository holds no part of the game. You need your own disc image and, next to this folder:

- `../BT2-Recomp`, with the game's code recompiled and its dependencies fetched (its `docs/guides/BUILDING.md`)
- `../bt2-decomp`, the C

and Visual Studio 2022 with the C++ tools, Python 3.12 or newer, and Docker with an image that has GCC and Python (`IMAGE` in `game/build.py`).

```
python tools/build/msvc.py cmake -S . -B build -G "Ninja Multi-Config"
python tools/build/msvc.py cmake --build build --config Release --target bt2-native
python game/build.py
```

The first build compiles about 11,700 files. `game/build.py` compiles the C; it is run again after a change to the C or to `game/files.txt`.

## Running

```
python tools/run.py --play
```

It takes the `.iso` in `disc/` or `../BT2-Recomp/rom/`. `python tools/run.py --help` lists the rest: scripted fights, running without the C, and the comparison of the C with the recompiled code.

## Layout

| Path | Contents |
| --- | --- |
| `game/` | Which files run from C (`files.txt`), and the script that compiles them |
| `runtime/native/` | The bridge between the C and the rest |
| `runtime/` | The rest of the runtime, from BT2-Recomp |
| `tools/` | Building, running, checking |
| `docs/plan.md` | The plan, its state and what was found |

## Credits and licence

GPL-3.0 ([LICENSE](LICENSE)). [NOTICE.md](NOTICE.md) says where the code comes from.

The game belongs to its rights holders. This is an unofficial fan project, not affiliated with Spike or Bandai Namco.
