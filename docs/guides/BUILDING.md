# Building Lost Courage from source

**Just want to play?** You don't need this page. Download the latest release from the
[releases page](https://github.com/oric212/Lost-Courage/releases) and follow its `README.txt`.

> **Honest status:** the project is developed on one PC. Nobody has yet tested a complete build from a fresh clone. Reports are welcome.

## What you need

- a graphics card with Vulkan
- Python 3.12 or newer, and Docker (the image is named in `game/build.py`; any with GCC and Python 3 does)
- once: a [built BT2-Recomp](https://github.com/oric212/BT2-Recomp/blob/master/docs/guides/BUILDING.md), for the recompiled code

| | Windows 10 or 11 (64-bit) | Linux (64-bit x86) |
| :-- | :-- | :-- |
| Compiler | Visual Studio 2022 with the C++ tools | GCC 11 or newer, CMake, Ninja, pkg-config |
| Libraries | none | SDL 3.4 or newer, with its development files |

Copy what the build needs of it into `recompiled/` (git ignores it):

```
python tools/build/take_recompiled.py <BT2-Recomp's folder>
```

After that BT2-Recomp is not read again and can be deleted. Keep `recompiled/`: only BT2-Recomp can make it again. On Linux it can be
a copy of the folder made on Windows.

## Build

On **Windows**:

```
python game/build.py
python tools/build/msvc.py cmake -S . -B build -G "Ninja Multi-Config"
python tools/build/msvc.py cmake --build build --config Release --target lost-courage
```

On **Linux**:

```
python3 game/build.py
cmake -S . -B build -G "Ninja Multi-Config"
cmake --build build --config Release --target lost-courage
```

The first build takes a while.

## Play

Put your `.iso` in the `data` folder and play: on Windows, double-click `build/Release/LostCourage.exe`
(leave it where it is; a shortcut to it works anywhere). On Linux, or from a terminal:

```
python tools/run.py --play
```

The first start makes the folders `data` (the `.iso`, and texture packs in `data/textures`), `saves` and `user` (settings, the messages
of the last run) in the checkout. Settings and the save of a BT2-Recomp folder beside it are copied over; the originals stay.

## Make a release

The version stands in `CMakeLists.txt`. With everything committed and built:

```
python tools/build/package.py
python tools/build/package.py --linux <the Linux build's Release folder>
```

The second needs SDL beside the program: `lib/libSDL3.so.0`, and its license as `SDL3-LICENSE.txt`. Build it on Ubuntu 22.04, so that it
runs on systems from about 2022 on. The players' guides are in [release/](release/); lines that begin with `[windows]` or `[linux]` go
into that system's package only.
