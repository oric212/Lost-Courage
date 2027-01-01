Online battles
==============

You can play 1P vs 2P against a friend on another PC. One of you hosts the
battle and the other joins it. You don't need to change any settings on
your router.

This is new: so far it has only been tried between two copies on one PC, not
between two homes. Please tell us how it goes.

Before you start, both of you need:
[windows] - the same version of Lost Courage (a Windows PC and a Linux PC can't play
[windows]   each other yet), and
[linux] - the same version of Lost Courage for Linux (a Linux PC and a Windows PC
[linux]   can't play each other yet), and
- your own copy of the game in the "data" folder.


Connecting
----------
There is no menu for it yet, so you start the game from a command line.
[windows] Open this folder in File Explorer, click the address bar, type cmd and press
[windows] Enter. A command window opens.
[linux] Open a terminal in this folder.

1. The host types:

[windows]        set BT2_NET=host:7411
[windows]        LostCourage.exe
[linux]        BT2_NET=host:7411 ./lost-courage

   The game shows a code and copies it. The host pastes it (Ctrl+V) into a
   chat with the friend.

2. The friend types, with the host's code in place of CODE:

[windows]        set BT2_NET=join:CODE
[windows]        LostCourage.exe
[linux]        BT2_NET=join:CODE ./lost-courage

   The game shows a reply code and copies it. The friend pastes it into the
   chat.

3. The host copies the reply code from the chat, clicks on the game's window
   and presses Ctrl+V, then Enter.

The battle then starts by itself.

[windows] The first time, Windows may ask whether LostCourage.exe may use the network.
[windows] Choose Allow.
[linux] If your system has a firewall that blocks incoming traffic, allow UDP port
[linux] 7411.

If you are both on the same home network, it's even easier: the friend can
use the host's "Home code" instead, and no reply code is needed.

[windows] To play alone again, close the command window and start the game as usual.


During the battle
-----------------
Both games open on the Dueling screen, with every fighter unlocked. Choose
1P vs 2P. The host is 1P and the friend is 2P. Each of you sees the fight on
the whole screen, from your own side.

The menu (Share + Options, or Escape) has Resume, and End online battle. While
it is open, the game waits for both players.


If it won't connect
-------------------
- Check that the host pasted the friend's newest reply code.
- If the game says that the versions or settings differ: you both need the
  same version, and the same "Struggle buttons" setting (Game tab). Other
  settings may be different.
- Still not connecting? Swap roles, so that the friend hosts. Some mobile
  and work networks can't be reached this way.

If a battle stops because the two games no longer matched, please report it
and attach both players' "last-run.log" files from the "user" folder.
