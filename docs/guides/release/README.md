Lost Courage
============

[windows] Lost Courage lets you play Dragon Ball Z: Budokai Tenkaichi 2 as a normal
[windows] Windows program. It is not an emulator: the game's code has been turned back
[windows] into C and built for the PC.
[linux] Lost Courage lets you play Dragon Ball Z: Budokai Tenkaichi 2 as a normal
[linux] Linux program. It is not an emulator: the game's code has been turned back
[linux] into C and built for the PC.
[linux]
[linux] The Linux version has been tested much less than the Windows one.

This is the first version, <version>. Expect some rough edges.

The game itself is not included. You need your own copy.


System requirements
-------------------
[windows] - Windows 10 (version 1903 or newer) or Windows 11, 64-bit.
[windows] - A 64-bit Intel or AMD processor.
[windows] - A graphics card with a Vulkan 1.3 driver: GeForce GTX 900 series, Radeon
[windows]   RX 400 series, Intel Arc or Iris Xe, or newer. 2 GB of video memory for
[windows]   1080p, 3 GB for 4K, more with a texture pack.
[windows] - 1.4 GB of free memory.
[linux] - A 64-bit Linux system, not older than about 2022: Ubuntu 22.04, Debian 12,
[linux]   Fedora 36, or newer; Arch and its kin.
[linux] - An Intel or AMD processor with SSE4.2 (about 2009 or newer).
[linux] - 1.4 GB of free memory.
[linux] - A graphics card with a Vulkan 1.3 driver: GeForce GTX 900 series, Radeon
[linux]   RX 400 series, Intel Arc or Iris Xe, or newer. 2 GB of video memory for
[linux]   1080p, 3 GB for 4K, more with a texture pack. Mesa for AMD and Intel,
[linux]   NVIDIA's own driver for NVIDIA. Most desktops have it already. On Ubuntu
[linux]   and Debian the packages are libvulkan1 and mesa-vulkan-drivers.
- About 3 GB of storage with your disc image, more with a texture pack.
- A disc image (.iso file) of your own copy of the game. It must be the USA
  version, SLUS-21441. Other versions do not work; the game tells you if
  yours is not the right one.


Setting up
----------
[windows] 1. Unzip this folder wherever you like, for example in Documents or in a
[windows]    Games folder. Don't put it in "Program Files".
[linux] 1. Unpack this folder wherever you like in your home folder, for example in
[linux]    Games. In a terminal: tar xf Lost-Courage-<version>-linux-x64.tar.gz
[linux]    Don't put it in a folder you cannot write to, such as /opt.
2. Put your game's .iso file into the "data" folder.

That's all.


Playing
-------
[windows] Open LostCourage.exe. That is also the one to add to Steam.
[linux] Open lost-courage. If your file manager doesn't start it, open a terminal in
[linux] this folder and type ./lost-courage

Press Share + Options together (Menu + View on an Xbox controller), or Escape,
to open the menu with every setting. Changes apply at once.

Keys to know:
- Escape opens the menu during the game.
- Hold Tab to fast-forward.
- Arrow keys: D-pad. Z, X, A, S: Cross, Circle, Square, Triangle.
  Q, W, E, R: L1, R1, L2, R2. Enter: Start. Backspace: Select.

Controllers that work: Xbox controllers, DualSense, DualShock 4, and most
USB or Bluetooth gamepads.
[linux] If a pad is not seen, your system may need the udev rules for it (the package
[linux] is often called steam-devices or game-devices-udev).

To change the buttons, go to Controls > Button mapping in the menu.

To play against a friend on the same PC, plug in a second controller and
switch on Controls > Player 2 controller.


Your saves
----------
The game saves by itself. Your saves are kept in the "saves" folder.

When you update to a new version, copy the "saves" folder into the new
version's folder, and your saves come with you.

To bring over saves from PCSX2, a PS2 or BT2 Recomp, read SAVES.txt.


Extras
------
You find all of these in the menu. None of them changes how the game plays.

- Resolution: up to your screen's own, 4K included.
- Frame rate: 60, 90, 120 or your screen's own in fights and the story.
- Widescreen, smoother edges, "Enhanced lighting" and "Anime shading".
- HD textures: put a PCSX2 texture pack for this game in its own folder
  inside "data/textures". Then switch on HD textures in Graphics.
- Struggle buttons: win beam struggles by mashing Square.
- Quick start: goes straight to the main menu with your save loaded.
- Online battles against a friend on another PC: read ONLINE-SETUP.txt.


Known problems
--------------
- Every part of the story starts and runs, but it has not been played all the
  way through by hand yet. Please tell us if something goes wrong in it.
- Online battles are started from a command line; there is no menu for them
  yet. They have only been tried between two copies on one PC.
[linux] - Online battles work only between two Linux PCs with this same version, not
[linux]   between Linux and Windows.
- A small stutter can still happen now and then, most of all as a fight
  begins. If fights are not smooth, lower the resolution first.


If something goes wrong
-----------------------
When the game stops by itself, it tells you why.

If something looks or sounds wrong while you play, press F8 right after it.
"Record saved" appears, and the last 20 seconds are kept in the "user" folder:
a text file (timing and the buttons pressed) and the sound.

To report a problem, open an issue at
https://github.com/oric212/Lost-Courage/issues and attach "last-run.log" from
the "user" folder, and the newest record if you made one. The log can contain
the folder the game is in, which may include your user name. Never attach your
disc image or anything else from "data".


What is in this folder
----------------------
[windows] - LostCourage.exe: the game.
[linux] - lost-courage: the game.
- game: the game's code, compiled from C. Keep it next to the program.
[linux] - lib: SDL 3, which the program needs. Keep it there too.
- data: your game's .iso file and HD texture packs go here.
- saves: your memory cards (made at the first start).
- user: your settings and the log of the last run (made at the first start).
- README.txt, SAVES.txt, ONLINE-SETUP.txt: these guides.
- LICENSE.txt, THIRD-PARTY-NOTICES.txt, SOURCE.txt: license details.
