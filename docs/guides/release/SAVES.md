Your saves
==========

This guide explains where your saves are kept, how to back them up, how to
move them to a new version or another PC, and how to bring in a save from
PCSX2, a real PS2 or BT2 Recomp.


Where your saves are
--------------------
Your saves are kept in the "saves" folder, next to the game.

Each folder inside "saves" is one memory card, for example "Card 1". Inside
a card there is one folder for each game's save. This game's save folder is
called BASLUS-21441DBZT2.

    saves/
      Card 1/
        BASLUS-21441DBZT2/     <- your Budokai Tenkaichi 2 save

The game chooses a card at its first start, and a new one if there is none.
The line "memory_card" in the file "user/settings" names it. To play on
another card, close the game and write that folder's name there.


Back up your saves
------------------
Close the game. Then copy the whole "saves" folder somewhere safe.

To restore the backup later, close the game and copy the folder back.


Go back one save
----------------
The game keeps the save before the last one. Close the game, open your card's
folder, delete BASLUS-21441DBZT2 inside the folder of that name, and take
".bt2-bak" off the name of the file beside it.


Move to a new version or another PC
-----------------------------------
1. Close the game.
2. Copy the "saves" folder from the old folder into the new one.
3. Copy "user/settings" too, to bring your settings along.

Saves and settings work on Windows and on Linux.


Bring in a save from BT2 Recomp
-------------------------------
Before you start Lost Courage for the first time, copy BT2 Recomp's "saves"
folder into its folder, and "user/settings" too if you like.


Bring in a save from PCSX2 or a PS2
-----------------------------------
In the game, open the menu (Share + Options, or Escape) and choose
Game > Import save. It reads:

- PCSX2 memory cards (.ps2).
[windows]   They are usually in "Documents\PCSX2\memcards".
[linux]   They are usually in "~/.config/PCSX2/memcards" (the Flatpak's in
[linux]   "~/.var/app/net.pcsx2.PCSX2/config/PCSX2/memcards").
- CodeBreaker saves (.cbs).
- EMS saves (.psu).

The save you had is kept in the "saves" folder.

If your PCSX2 memory card is a folder instead of a .ps2 file, turn it into
a file first. PCSX2 can do that in its Memory Cards settings.


Take your save back to PCSX2 or a PS2
-------------------------------------
Game > Export save writes your save as a .psu file into the "saves" folder.
