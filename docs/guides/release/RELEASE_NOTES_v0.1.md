# Lost Courage v0.1

The first release of Lost Courage: *Dragon Ball Z: Budokai Tenkaichi 2* (PS2, USA) running natively on Windows and Linux. This is not an emulator: the game's own code was turned back into C and built for the PC.

**You need your own copy of the game.** Nothing from the disc is included. Put your USA disc image (`.iso`) in the `data` folder.

Why 0.1: every mode runs and was compared with the original game, mostly by the computer playing it. It now needs people to play it. For the port that has been played the most, take [BT2-Recomp](https://github.com/oric212/BT2-Recomp).

## What's in it

### The whole game

- **Every mode:** story, Ultimate Battle Z, tournaments, training, and versus battles with one or two controllers.
- **Your PS2 saves work.** Import them from a PCSX2 memory card (`.ps2`), `.cbs` or `.psu` file in the menu, and export them again.
- **It saves by itself,** without questions. A small memory card flashes in the corner.

### A sharper, smoother picture

- **Up to your screen's own resolution,** 4K included.
- **60, 90, 120 or your screen's own frame rate** in fights, on the story map and in its scenes. The game's speed and rules stay the same.
- **Real widescreen,** with a fight HUD that keeps its shape.
- **HD texture packs** made for PCSX2 (not included).

### New looks, if you like them

- **Enhanced lighting:** blasts and beams light up what is near, soft shadows, vivid colours.
- **Anime shading:** clean shadows and a thin light on the fighters, smoother beams.

### Easier to play

- **Low input lag** and short loading times, always on.
- **Beam struggles by button:** mash Square instead of spinning the sticks.
- **Story lists:** hold up or down to race through them.
- **Quick start:** straight to the main menu with your save loaded.
- **One menu for everything,** in the game: Share + Options, or Escape. Changes apply at once.

### Online battles

- Fight a friend on another PC, joined with a code. There is no menu for it yet: `ONLINE-SETUP.txt` explains how to start it.

## Coming from BT2-Recomp

Copy its `saves` folder and `user\settings` into the new folder before you start the game for the first time.

## How to play

1. Download `Lost-Courage-v0.1.zip` and unzip it anywhere except inside Program Files.
2. Put your game's `.iso` in the `data` folder.
3. Open `LostCourage.exe`.

`README.txt` has more details, `SAVES.txt` is about saves, and `ONLINE-SETUP.txt` explains online battles.

Windows may warn about an unknown publisher at the first start, as the program is not signed: choose **More info**, then **Run anyway**.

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

## Known problems

- Story mode: every part starts and runs, but it has not been played all the way through by hand yet.
- A small stutter can still happen now and then, most of all as a fight begins.
- It has not been tried on many PCs yet. How it runs on weaker cards is not known.
- Online battles have only been tried between two copies on one PC, not between two homes.
- If the new renderer cannot draw something, the original one takes over for a while, at 60 pictures a second at most. `user\renderer-fallbacks.log` lists each time.

Found something else? Attach `last-run.log` from the `user` folder to an [issue](https://github.com/oric212/Lost-Courage/issues). If something looked or sounded wrong, press F8 right after it and attach that record too.

## Linux

There is a Linux version too: **`Lost-Courage-v0.1-linux-x64.tar.gz`**, with the same game code and features. It has been tested much less than the Windows version: it was seen to start, draw its menu and draw a fight on Ubuntu 22.04 with a software graphics driver, not yet on a real graphics card, with sound or with controllers. Reports are very welcome.

1. Unpack it in your home folder: `tar xf Lost-Courage-v0.1-linux-x64.tar.gz`
2. Put your game's `.iso` in the `data` folder.
3. Start `./lost-courage`.

Your saves, settings and texture packs from Windows work here.

- Online battles work between two Linux PCs, not between Linux and Windows.
- It needs a real graphics card: with a software driver (llvmpipe) it is far too slow, and can fill 16 GB of memory.
