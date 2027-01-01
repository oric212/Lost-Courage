<p align="center">
  <img src="assets/banner.png" alt="Dragon Ball Z: Budokai Tenkaichi 2" width="100%">
</p>

<h1 align="center">Lost Courage</h1>

<p align="center">
  <b>Dragon Ball Z: Budokai Tenkaichi 2</b>, the 2006 PlayStation 2 fighting game, rebuilt from its own code in C as a native PC game,
  for Windows and Linux.
</p>

<p align="center">
  <a href="https://github.com/oric212/Lost-Courage/releases/download/v0.1/Lost-Courage-v0.1.zip"><img src="https://img.shields.io/badge/Download-v0.1%20for%20Windows-2b7bd6?style=for-the-badge&logo=windows&logoColor=white" alt="Download Lost Courage v0.1 for Windows" height="56"></a>
  &nbsp;
  <a href="https://github.com/oric212/Lost-Courage/releases/download/v0.1/Lost-Courage-v0.1-linux-x64.tar.gz"><img src="https://img.shields.io/badge/Download-v0.1%20for%20Linux-e08a1e?style=for-the-badge&logo=linux&logoColor=white" alt="Download Lost Courage v0.1 for Linux" height="56"></a>
</p>

<p align="center">
  <a href="https://github.com/oric212/Lost-Courage/releases"><img src="https://img.shields.io/github/downloads/oric212/Lost-Courage/total?label=downloads&color=444" alt="Total downloads"></a>
  <a href="https://github.com/oric212/Lost-Courage/releases"><img src="https://img.shields.io/github/v/release/oric212/Lost-Courage?label=version" alt="Latest version"></a>
  <img src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux-blue" alt="Windows and Linux">
  <img src="https://img.shields.io/badge/license-GPL--3.0-green" alt="GPL-3.0">
</p>

> **The download contains no game.** You need your own copy of *Dragon Ball Z: Budokai Tenkaichi 2* for the PS2,
> **USA version (SLUS-21441)**, as an `.iso` disc image. Other versions do not work.

<p align="center">
  <img src="docs/images/goku-ssj3.jpg" alt="Super Saiyan 3 Goku charges a Super Explosive Wave" width="49%">
  <img src="docs/images/kamehameha.jpg" alt="Goku fires a Kamehameha" width="49%">
  <img src="docs/images/great-ape.jpg" alt="Super Saiyan 3 Goku against the giant Great Ape Turles" width="49%">
  <img src="docs/images/omega-shenron.jpg" alt="Omega Shenron catches Gohan on his spikes" width="49%">
  <img src="docs/images/turles.jpg" alt="Turles prepares his Kill Driver" width="49%">
  <img src="docs/images/cooler-piccolo.jpg" alt="Cooler and Piccolo fight on Namek" width="49%"><br>
  <sub>From real fights, with widescreen, HD textures and 16x super-sampling.</sub>
</p>

## The game, and what the port adds

This is the original game, not an emulator and not a remake. Its code was turned back into C, checked down to the last byte
against the PS2 disc, and that C is what runs here. Every mode is there, and your PS2 saves work.

On top of that, each of these is a setting you can turn on or leave off:

| Setting | What it does |
| --- | --- |
| Resolution | A sharper picture, up to your screen's own, 4K included, in place of the PS2's 640 x 448. |
| Frame rate | Fights and the story at 60, 90, 120 or your screen's own rate in place of 30. The game's speed and rules stay the same. |
| HD textures | Uses a texture pack made for PCSX2 (not included). |
| Widescreen | 16:9 fights, scenes and story map. The fight HUD keeps its shape. |
| Enhanced lighting | Blasts light up what is near, soft shadows, vivid colours. |
| Anime shading | Clean shadows and a thin light on the fighters, smoother beams. |
| Edge smoothing, background blur | Softer edges on leaves, crowds and fine lines, and less blur in the distance. |
| Struggle buttons | Win beam struggles by mashing a button instead of spinning the sticks. |
| Quick start | Straight to the main menu with your save loaded. |

Always on: low input lag, short loading times, saving without questions (a small memory card flashes in the corner), and story
lists that you can race through by holding up or down.

You can also fight a friend **online**, joined with a code.

<p align="center">
  <img src="docs/images/menu.jpg" alt="The main menu, with the memory card icon in the corner" width="70%"><br>
  <sub>The memory card in the corner: the game has just saved.</sub>
</p>

### Lost Courage or BT2-Recomp?

[BT2-Recomp](https://github.com/oric212/BT2-Recomp) is the older port of the same game, translated by a program instead of rebuilt in C.
It has a launcher, a menu for online battles, and has been played much more. Lost Courage is newer: it adds 4K, 90 and 120 pictures a
second, the two new looks and saving by itself.

### New in v0.1

The first release. What is in it: the [v0.1 release notes](https://github.com/oric212/Lost-Courage/releases/tag/v0.1).

## Get started

### Windows

1. **Download** the Windows zip above and **unzip it** to a normal folder, such as Documents or Games (not "Program Files" or
   OneDrive).
2. **Put your `.iso`** in the `data` folder.
3. **Open `LostCourage.exe`.**

### Linux

1. **Download** the Linux file above and **unpack it** in your home folder: `tar xf Lost-Courage-v0.1-linux-x64.tar.gz`
2. **Put your `.iso`** in the `data` folder.
3. **Start `./lost-courage`.**

> **The Linux version is new.** So far it has been seen on Ubuntu 22.04 with a software graphics driver only, not on a real graphics card,
> or with sound or controllers. Please [report](#when-something-goes-wrong) how it runs for you, good or bad.

### Good to know

Press **Share + Options** (Menu + View on an Xbox controller) or **Escape** at any time for the menu with every setting. Changes apply at
once, without leaving your fight. The game starts out looking like the original: turn on what you like.

- **HD textures:** put [Sal9im's texture pack](https://gbatemp.net/threads/dragon-ball-z-tenkaichi-budokai-2-slus-21441-ai-upscaled-texture-pack.658938/)
  in its own folder inside `data/textures`, then turn on HD textures in the Graphics tab.
- **Online:** one player hosts, the other joins with the host's code. It is started from a command line for now
  (`ONLINE-SETUP.txt` in the download). Both need the same version and the same system: Windows and Linux can't play each other yet.
- **Saves:** they are in the `saves` folder; copy it to back them up. **Game > Import save** in the menu reads PCSX2 memory cards
  (`.ps2`), `.cbs` and `.psu` files, and **Export save** writes yours as a `.psu` file. The same saves work on Windows and Linux.
- **Coming from BT2-Recomp?** Copy its `saves` folder and `user/settings` into the new folder before the first start.
- **Updating:** unpack the new version into a new folder and copy your `saves` folder, `user/settings` and `data` into it.

Never share your `data` folder: it holds your game.

## System requirements

|  | Windows | Linux |
| --- | --- | --- |
| **System** | Windows 10 version 1903 or newer, or Windows 11, 64-bit | 64-bit with glibc 2.35 or newer: Ubuntu 22.04, Debian 12, Fedora 36, Arch |
| **Processor** | 64-bit Intel or AMD | 64-bit Intel or AMD with SSE4.2 |
| **Graphics** | Vulkan 1.3 driver: GeForce GTX 900 series, Radeon RX 400 series, Intel Arc or Iris Xe, or newer | The same, with Mesa (AMD, Intel) or NVIDIA's own driver |
| **Memory** | 1.4 GB free | The same |
| **Video memory** | 2 GB for 1080p, 3 GB for 4K, more with a texture pack | The same |
| **Storage** | 3.1 GB with your disc image, more with a texture pack | The same |
| **Game** | Your own disc image (`.iso`) of the USA version, SLUS-21441 | The same |

The graphics cards named are the oldest whose drivers offer what the game needs. They have not been tried: for 4K or 120 pictures a
second take a fast recent card, and lower the resolution first, then the frame rate, if fights are not smooth on yours.

## Controls

A controller and the keyboard work at the same time. Xbox controllers, DualSense, DualShock 4 and most other gamepads
are supported, and every button can be changed in the Controls tab.

| PS2 | Xbox | Keyboard |
|---|---|---|
| Cross / Circle / Square / Triangle | A / B / X / Y | Z / X / A / S |
| L1 / R1 | LB / RB | Q / W |
| L2 / R2 | LT / RT | E / R |
| D-pad | D-pad | Arrow keys |
| Start / Select | Menu / View | Enter / Backspace |
| L3 / R3 | Stick clicks | C / V |

- **Escape,** or Share + Options together: the in-game menu.
- **Tab,** held: fast-forward.

## When something goes wrong

- **The game stopped?** It says why in plain words.
- **A glitch, or a sound that seems wrong?** Press **F8** right after it: that saves a record of the last 20 seconds.
- **Reporting it:** attach `last-run.log` from the `user` folder, and the F8 record, to an
  [issue](https://github.com/oric212/Lost-Courage/issues). The log can contain the folder the game is in, which may include your user
  name. Never attach your disc image or anything from `data`.
- **Already known:** the list in the [release notes](docs/guides/release/RELEASE_NOTES_v0.1.md#known-problems).

## For developers

The game's C in `decomp/` still rebuilds both PS2 executables byte for byte, and all 7,541 functions of the game's own code match.
On the PC it runs with the PS2's memory layout, side by side with the parts that stay recompiled: the libraries of Sony and CRI.
A renderer of our own draws the game, and [paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs) what that one does not cover.

- [Build from source](docs/guides/BUILDING.md): needs your own disc image, a build of BT2-Recomp, Docker, and Visual Studio 2022 on
  Windows or GCC on Linux
- [Plan](docs/plan.md): how it works, what was checked and what is next
- [Renderer](docs/renderer.md) and [looks](docs/visuals.md)
- [The decompilation](decomp/README.md)
- [Where the code comes from](NOTICE.md)

This repository holds no game data: no disc images, executables, textures, music or films. AI tools are used for coding, investigation and
documentation; changes are checked with automated tests and comparisons with the original game.

## Credits

- **[oric212](https://github.com/oric212):** the PC port; owner and maintainer.
- **[PS2Recomp](https://github.com/ran-j/PS2Recomp)** by ran-j and contributors: the static recompiler (GPL-3.0).
- **[Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp)** and **[BT3-Recomp](https://github.com/z3xox/BT3-Recomp)**
  by z3xox and contributors: the decompilation's method, names and notes; the native-layer approach.
- **[paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs)** by Arntzen Software: the GPU GS renderer (LGPL-3.0).
- **[PCSX2](https://github.com/PCSX2/pcsx2)** and **[PS2SDK](https://github.com/ps2dev/ps2sdk)**: how the PS2 behaves.
- **[SDL](https://github.com/libsdl-org/SDL):** the window, input and sound on Linux.
- **mymc** by Ross Ridge: memory card and save formats (public domain).
- **[xxHash](https://github.com/Cyan4973/xxHash)** by Yann Collet: XXH3, for PCSX2-compatible texture names (BSD-2-Clause).
- **[Sal9im](https://gbatemp.net/threads/dragon-ball-z-tenkaichi-budokai-2-slus-21441-ai-upscaled-texture-pack.658938/):**
  the supported HD texture pack (not included).

## Licence

The code in this repository is licensed under the GNU General Public License v3.0; see [LICENSE](LICENSE). That does not cover the game:
the code in `decomp/src` was written from the game's own, whose rights stay with their holders.

This is an unofficial fan project, not affiliated with or endorsed by Spike or Bandai Namco.
*Dragon Ball Z: Budokai Tenkaichi 2* © Spike / Bandai Namco. It exists for preservation and interoperability and
distributes no game content: films, sounds, models and textures are read from the user's own disc image.
