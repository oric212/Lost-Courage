<p align="center">
  <img src="assets/banner.png" alt="Dragon Ball Z: Budokai Tenkaichi 2" width="100%">
</p>

<h1 align="center">Lost Courage</h1>

<p align="center">
  <b>Dragon Ball Z: Budokai Tenkaichi 2</b>, the 2006 PlayStation 2 game, rebuilt from its own code in C to run on your PC.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux-blue" alt="Windows and Linux">
  <img src="https://img.shields.io/badge/game%20code-C-2b7bd6" alt="Game code in C">
  <img src="https://img.shields.io/badge/status-in%20development-e08a1e" alt="In development">
  <img src="https://img.shields.io/badge/license-GPL--3.0-green" alt="GPL-3.0">
</p>

<p align="center">
  <img src="docs/images/goku-ssj3.jpg" alt="Super Saiyan 3 Goku charges a Super Explosive Wave" width="49%">
  <img src="docs/images/kamehameha.jpg" alt="Goku fires a Kamehameha" width="49%">
  <img src="docs/images/great-ape.jpg" alt="Super Saiyan 3 Goku against the giant Great Ape Turles" width="49%">
  <img src="docs/images/omega-shenron.jpg" alt="Omega Shenron catches Gohan on his spikes" width="49%">
  <img src="docs/images/turles.jpg" alt="Turles prepares his Kill Driver" width="49%">
  <img src="docs/images/cooler-piccolo.jpg" alt="Cooler and Piccolo fight on Namek" width="49%">
  <br><sub>From real fights, with widescreen, HD textures and 16x super-sampling.</sub>
</p>

> **No game included.** You need your own copy for the PS2, **USA version (SLUS-21441)**, as an `.iso` disc image.
>
> **Still in development.** You have to build it yourself. For a finished version to download, get
> [BT2-Recomp](https://github.com/oric212/BT2-Recomp).

## What is it?

The original game, not an emulator and not a remake. Its code was turned back into C, checked down to the last byte against the
PS2 disc, and that C is what runs here. Every mode is there, and your PS2 saves work.

## What's better than on the PS2

- **Sharper:** up to 16 times the pixels, HD textures and real widescreen.
- **Smoother:** fights, the story's map and its scenes at 60, 90, 120 or your screen's own frame rate in place of 30, at the same speed and with the same rules, at any resolution up to your screen's own.
- **Better looking, if you like:** "Enhanced lighting" (blasts light up what is near, soft shadows, vivid colours) and "Anime shading" (clean shadows and a thin light on the fighters, smoother beams), both off at first.
- **Quicker:** low input lag, short loading times, and a quick start straight to the main menu.
- **Saves by itself:** no more questions. A small memory card flashes in the corner, and you play on.
- **Kinder to your thumbs:** win beam struggles by mashing a button instead of spinning the sticks.
- **Easier menus:** hold up or down to race through the story lists.
- **Online:** fight a friend over the internet ([how](#playing-online)).

Press **Share + Options** at any time to change the settings. Changes apply at once, without leaving your fight; only quick start waits
for the next launch.

<p align="center">
  <img src="docs/images/menu.jpg" alt="The main menu, with the memory card icon in the corner" width="70%"><br>
  <sub>The memory card in the corner: the game has just saved.</sub>
</p>

## Controls

Use a controller or the keyboard. Every button can be changed in the menu.

| PS2 | Xbox | Keyboard |
| :-- | :-- | :-- |
| Cross / Circle / Square / Triangle | A / B / X / Y | Z / X / A / S |
| L1 / R1 | LB / RB | Q / W |
| L2 / R2 | LT / RT | E / R |
| D-pad | D-pad | Arrow keys |
| Start / Select | Menu / View | Enter / Backspace |
| L3 / R3 | Stick clicks | C / V |
| **Settings menu:** Share + Options | Menu + View | Escape |
| **Fast forward** | | Tab, held |

## Build and play

You need:

- a graphics card with Vulkan
- Python 3.12 or newer, and Docker (the image is named in `game/build.py`)
- next to this folder: `BT2-Recomp`, [built once](https://github.com/oric212/BT2-Recomp/blob/master/docs/guides/BUILDING.md)

| | Windows 10 or 11 (64-bit) | Linux (64-bit x86) |
| :-- | :-- | :-- |
| Compiler | Visual Studio 2022 with the C++ tools | GCC 11 or newer, CMake, Ninja, pkg-config |
| Libraries | none | SDL 3.4 or newer, with its development files |

On Linux, `BT2-Recomp` can be a copy of the folder built on Windows: only `game/generated` and `work` are read.

Build on **Windows**:

```
python game/build.py
python tools/build/msvc.py cmake -S . -B build -G "Ninja Multi-Config"
python tools/build/msvc.py cmake --build build --config Release --target lost-courage
```

Build on **Linux**:

```
python3 game/build.py
cmake -S . -B build -G "Ninja Multi-Config"
cmake --build build --config Release --target lost-courage
```

The first build takes a while. Put your `.iso` in the `data` folder and play: on Windows, double-click `build/Release/LostCourage.exe`
(leave it where it is; a shortcut to it works anywhere). On Linux, or from a terminal:

```
python tools/run.py --play
```

### Your folders

The first start makes them, next to this file:

| Folder | What goes in |
| :-- | :-- |
| `data` | Your `.iso`, under any name: the game finds the right one by itself |
| `data/textures` | HD texture packs, each in its own folder |
| `saves` | Your memory cards, exported saves and backups. Copy this folder to keep them safe. To go back one save, close the game, delete `BASLUS-21441DBZT2` inside the folder of that name and take `.bt2-bak` off the file beside it |
| `user` | Your settings, and the messages of the last run |

## Tips

**Bring your save.** Choose **Game > Import save** in the menu. It reads PCSX2 memory cards (`.ps2`) and `.cbs` and `.psu` files, and
keeps a copy of the save you had. **Export save** writes yours as a `.psu` file.

**Add HD textures.** Put [Sal9im's texture pack](https://gbatemp.net/threads/dragon-ball-z-tenkaichi-budokai-2-slus-21441-ai-upscaled-texture-pack.658938/)
in its own folder inside `data/textures`, then switch on **HD textures** in the menu.

**Coming from BT2-Recomp?** Your settings and save are copied over at the first start. The originals stay as they are.

**Fights not smooth?** Lower the resolution first.

**Something went wrong?** Press **F8** right after a glitch, or after a sound that seems wrong: "Record saved" appears. The last
20 seconds are then in the `user` folder, as text (timing, buttons, the sounds played) and as sound (`.wav`), beside the messages of
the last run (`last-run.log`; its lines "Pace" name the moments where a picture stood too long, and why). The newest five records are kept. `renderer-fallbacks.log` there lists each time the new renderer
could not draw something and the original one did.

### Playing online

There is no menu for it yet. Both players need the same build, and set `BT2_NET` before the start: `host:<port>` for the host,
`join:<address>:<port>` for the guest.

## For developers

The C runs with the PS2's memory layout, side by side with the parts that stay recompiled: the libraries of Sony and CRI. The full story is in [docs/plan.md](docs/plan.md); where each file comes from is in
[NOTICE.md](NOTICE.md).

The game's C in `decomp/` still rebuilds both PS2 executables byte for byte, and all 7,541 functions of the game's own code match. The
original code alone, without the PC changes, is [BT2-Decompiled](https://github.com/oric212/BT2-Decompiled).

## Credits

Made by **[oric212](https://github.com/oric212)**, on the shoulders of:

- [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j and contributors: the static recompiler
- [paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs) by Arntzen Software: draws the PS2's graphics
- [Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp) and [BT3-Recomp](https://github.com/z3xox/BT3-Recomp) by z3xox and
  contributors: the decompilation's method, names and notes
- [PCSX2](https://github.com/PCSX2/pcsx2) and [PS2SDK](https://github.com/ps2dev/ps2sdk): how the PS2 behaves
- mymc by Ross Ridge: the save formats
- [xxHash](https://github.com/Cyan4973/xxHash) by Yann Collet: names of HD textures
- [Sal9im](https://gbatemp.net/threads/dragon-ball-z-tenkaichi-budokai-2-slus-21441-ai-upscaled-texture-pack.658938/): the HD texture pack

## Licence

[GPL-3.0](LICENSE). An unofficial fan project, not affiliated with or endorsed by Spike or Bandai Namco.
*Dragon Ball Z: Budokai Tenkaichi 2* © Spike / Bandai Namco. No game content is distributed here.
