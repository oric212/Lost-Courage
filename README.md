<h1 align="center">Dragon Ball Z: Budokai Tenkaichi 2: Native PC Port</h1>

<p align="center">
  The 2006 PlayStation 2 fighting game on the PC, running from its own code in C.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-Windows-blue" alt="Windows">
  <img src="https://img.shields.io/badge/game%20code-C-2b7bd6" alt="Game code in C">
  <img src="https://img.shields.io/badge/license-GPL--3.0-green" alt="GPL-3.0">
</p>

> **This repository contains no game.** You need your own copy of *Dragon Ball Z: Budokai Tenkaichi 2* for the PS2,
> **USA version (SLUS-21441)**, as an `.iso` disc image. Other versions do not work.

<p align="center">
  <img src="docs/images/fight.jpg" alt="A fight in widescreen with HD textures" width="49%">
  <img src="docs/images/menu.jpg" alt="The main menu, the memory card icon showing that the game just saved" width="49%"><br>
  <sub>A fight with every setting on (left), and the main menu right after the game saved by itself (right).</sub>
</p>

> **There is no download yet:** you build it yourself, and it has not been played through by hand. For the finished PC version,
> with a launcher and downloads, see [BT2-Recomp](https://github.com/oric212/BT2-Recomp).

## The game, and what the port adds

This is the original game, not an emulator: its code was written back into C that the PS2's compiler turns into exactly the
original program (*bt2-decomp*), and that C is what runs here. Every mode is there, and your PS2 saves work.

**Always there:**

- **It saves by itself.** No "Would you like to save?": a small memory card flashes in the corner when the game saved.
- **Less waiting:** fast loading.
- **Low input lag.**
- **Story menus that scroll** while you hold up or down, faster the longer you hold, and stop at the ends.

**In the menu in the game** (Share + Options), each change at once:

| Tab | Setting | What it does |
| --- | --- | --- |
| **Graphics** | Super-sampling | A sharper picture, up to 16x: 2560 x 1792 in place of the PS2's 640 x 448. |
| | HD textures | Uses a texture pack made for PCSX2 (not included). |
| | Widescreen | 16:9, with the fight display in its right shape. |
| | Battle frame rate | 60: a picture drawn between each two of the game's 30. The fight's speed and rules stay the same. |
| | Background blur | Light: less blur in the distance. |
| **Display** | Fullscreen, window size | |
| | Variable refresh | For FreeSync and G-Sync screens. |
| | FPS counter | |
| **Controls** | Button mapping, stick sensitivity | For the keyboard and the controller. |
| | Button art | PlayStation or Xbox buttons in the texture pack. |
| | Player 2 controller | |
| **Sound** | Master, music, voices, effects | |
| **Game** | Struggle buttons | Win beam struggles and clashes by mashing Square instead of turning the sticks. |
| | Fast forward | Its key and button. |
| | Quick start | Straight to the main menu with your save, from the next start on. |
| | Import save, export save | See [Good to know](#good-to-know). |

You can also fight a friend [online](#online).

## Get started

You need Windows 10 or 11 (64-bit), Visual Studio 2022 with the C++ tools, Python 3.12 or newer, Docker with an image that has GCC
and Python (`IMAGE` in `game/build.py`), and next to this folder:

- `../BT2-Recomp`, with the game's code recompiled and its dependencies fetched
  ([how](https://github.com/oric212/BT2-Recomp/blob/master/docs/guides/BUILDING.md))
- `../bt2-decomp`, the C

1. **Build it.** The first time compiles about 11,700 files.
   ```
   python game/build.py
   python tools/build/msvc.py cmake -S . -B build -G "Ninja Multi-Config"
   python tools/build/msvc.py cmake --build build --config Release --target bt2-native
   ```
2. **Put your `.iso`** in the `disc` folder; one in `../BT2-Recomp/rom` is found too.
3. **Play:**
   ```
   python tools/run.py --play
   ```

### Good to know

Your files are in the `user` folder, which git ignores. The first start copies your settings and memory card from BT2-Recomp, if it
has some; the originals are only read.

- **Saves:** in `user/cards`. To bring yours from PCSX2 or a PS2, choose **Game > Import save** in the menu: it lists the save files
  in `user/saves`, your downloads and PCSX2's own folder. It reads memory cards (`.ps2`), `.cbs` and `.psu` files. The save you had
  is kept in `user/saves`.
- **Export save** writes yours to `user/saves` as a `.psu` file, which PCSX2's memory card tools read.
- **HD textures:** put [Sal9im's texture pack](https://gbatemp.net/threads/dragon-ball-z-tenkaichi-budokai-2-slus-21441-ai-upscaled-texture-pack.658938/)
  in its own folder inside `user/textures`. Without one, BT2-Recomp's is used.

## Will it run on my PC?

It needs what BT2-Recomp needs ([its table](https://github.com/oric212/BT2-Recomp#will-it-run-on-my-pc)): a graphics card with Vulkan
and current drivers. Measured on one PC in the same recorded fight:

| The same recorded fight (Radeon RX 9070 XT) | This port | BT2-Recomp |
| --- | --- | --- |
| Plain graphics, as fast as it goes | 248 pictures a second | 163 |
| Everything on: 16x, HD textures, 60 fps | 113 | 114 |
| In a window: pictures more than 2 ms off their time | none | none |

With everything on, the graphics card sets the speed; the C mainly leaves the processor more room.

## Controls

A controller and the keyboard work at the same time, and every button can be changed in Controls > Button mapping.

| PS2 | Xbox | Keyboard |
|---|---|---|
| Cross / Circle / Square / Triangle | A / B / X / Y | Z / X / A / S |
| L1 / R1 | LB / RB | Q / W |
| L2 / R2 | LT / RT | E / R |
| D-pad | D-pad | Arrow keys |
| Start / Select | Menu / View | Enter / Backspace |
| L3 / R3 | Stick clicks | C / V |

- **Share + Options** (Menu + View), the PS button or **Escape:** the menu in the game. Left and right change a value, L1 and R1 the
  tab.
- **Tab,** held: fast-forward.

## Online

Set `BT2_NET` before the start: `host:<port>` for the host, `join:<address>:<port>` or `join:<code>` for the other player. Both need the
same build. There is no menu for it yet.

## When something goes wrong

- **The game stopped?** It says why in plain words. All its messages are in `user/last-run.log`.
- **A glitch?** Press **F8** right after it: that saves a record of the last 20 seconds in `user`.

## For developers

- **The C runs as it is.** It is compiled for the PC with 32-bit pointers, and the game's memory lies at the same addresses as on the
  PS2, so C and recompiled code share their data.
- **Every function runs from C or recompiled.** From C: all of the game's own code but 14 functions that drive the PS2's hardware.
  Recompiled: those, and the libraries of Sony, CRI and the C compiler.
- **Enhancements live in the game's C** where that is simpler: the PC's parts stand behind `#ifdef BT2_PC` in *bt2-decomp*, whose
  rebuilt PS2 program stays byte-identical.
- **Checked against the recompiled game:** seven recorded fights picture by picture, 24 more by their memory, the menus' screens and
  the openings of all 25 story episodes. Of whole story parts only a few were run.

| Path | Contents |
| --- | --- |
| [docs/plan.md](docs/plan.md) | How it works, what was found, what is next |
| `game/` | Which files run from C, and the script that compiles them |
| `runtime/native/` | The bridge between the C and the rest |
| `runtime/` | Memory, graphics, sound, disc and controllers, from BT2-Recomp |
| `tools/` | Building, running (`run.py --help`), checking, measuring |

## Credits

- **[oric212](https://github.com/oric212):** the decompilation and the PC port; owner and maintainer.
- **[BT2-Recomp](https://github.com/oric212/BT2-Recomp):** the runtime ([NOTICE.md](NOTICE.md) says which parts).
- **[PS2Recomp](https://github.com/ran-j/PS2Recomp)** by ran-j and contributors: the static recompiler (GPL-3.0).
- **[Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp)** and **[BT3-Recomp](https://github.com/z3xox/BT3-Recomp)** by z3xox
  and contributors: the decompilation's method, names and compiler notes; architecture references.
- **[paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs)** by Arntzen Software: the GPU GS renderer (LGPL-3.0).
- **[PCSX2](https://github.com/PCSX2/pcsx2)** and **[PS2SDK](https://github.com/ps2dev/ps2sdk):** behaviour references.
- **mymc** by Ross Ridge: memory card and save formats (public domain).
- **[xxHash](https://github.com/Cyan4973/xxHash)** by Yann Collet: XXH3, for PCSX2-compatible texture names (BSD-2-Clause).
- **[Sal9im](https://gbatemp.net/threads/dragon-ball-z-tenkaichi-budokai-2-slus-21441-ai-upscaled-texture-pack.658938/):** the
  supported HD texture pack (not included).

## Licence

The code in this repository is licensed under the GNU General Public License v3.0; see [LICENSE](LICENSE).

This is an unofficial fan project, not affiliated with or endorsed by Spike or Bandai Namco.
*Dragon Ball Z: Budokai Tenkaichi 2* © Spike / Bandai Namco. It exists for preservation and interoperability and distributes no
game content.
