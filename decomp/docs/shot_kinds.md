# The attack kinds

What is known of `gShotKind`'s classes and what comes next. Finished files are listed in [text_map.md](text_map.md), functions that do not match in [open_questions.md](open_questions.md). All names are guesses.

## How a kind is built

- Two classes of 0x18 bytes follow each other in `.data`: the slot's (loads the pictures) and the shot's (one attack in flight). Their order is update, init, term, post-update, reset, draw. `shot.c` lists the classes of all 375 kinds; several kinds share a pair.
- The code of a kind stands together: entering the hit, showing the pictures, the shot's six functions, the slot's four, then its own helpers. Helpers behind the slot's functions belong to the kind that calls them.
- The shot's work begins with its flags, the points of the fighter, speed and size, then eight vectors (direction, held, from, hand, path, position, last position, movement), the slot, the pictures (`ShotFx`, 0x7AC bytes) and the points they follow (`ShotNodes`, 0x250 bytes). The kind's own fields come after that. A kind with its own camera has 0x10 bytes more in front.
- Events of the fighter's motion drive it, tested with `Shot_TestBits`: 2 hold, 4 fire, 8 end, 0x40 hand, 0x80 stop; 0x10 and 0x20 differ from kind to kind.
- Flags 1, 2 and 4 are over, free and ended in every kind; the others are the kind's own.

## Not decompiled yet

In the order of the classes. "Last" is the last function of the slot class, not the end of the file.

| Slot class | Shot init | Shot update | Slot init | Last |
| --- | --- | --- | --- | --- |
| 0x341810 | 0x15B1A8 | 0x15B280 | 0x15B620 | 0x15B6B8 |
| 0x341840 | 0x15C160 | 0x15C210 | 0x15C6D8 | 0x15C7A0 |
| 0x341870 | 0x15CFD0 | 0x15D0C8 | 0x15D710 | 0x15D7B8 |
| 0x3418A0 | 0x15DD10 | 0x15DDE8 | 0x15E358 | 0x15E4D8 |
| 0x3418D0 | 0x15EA50 | 0x15EB28 | 0x15F0D8 | 0x15F258 |
| 0x341900 | 0x15F8C8 | 0x15F9E8 | 0x1600D0 | 0x160198 |
| 0x341930 | 0x1606C8 | 0x1607B8 | 0x160D50 | 0x160E18 |
| 0x341960 | 0x161140 | 0x161218 | 0x1616E0 | 0x161778 |
| 0x341990 | 0x161EF8 | 0x161FD0 | 0x162270 | 0x162348 |
| 0x3419C0 | 0x162748 | 0x162820 | 0x162EF8 | 0x162F90 |
| 0x3419F0 | 0x164290 | 0x1644E0 | 0x164A00 | 0x164A98 |
| 0x341A20 | 0x164C00 | 0x164D40 | 0x165220 | 0x1652B8 |
| 0x341A50 | 0x165650 | 0x165758 | 0x165EC0 | 0x165F58 |
| 0x341A80 | 0x1668C8 | 0x1669B8 | 0x166E30 | 0x166EC8 |
| 0x341AB0 | 0x167028 | 0x167100 | 0x167608 | 0x1676A0 |
| 0x341AE0 | 0x1679C8 | 0x167AE8 | 0x1680B8 | 0x168150 |
| 0x341B10 | 0x168848 | 0x168958 | 0x168DE0 | 0x168EE0 |
| 0x341B40 | 0x169C18 | 0x169D48 | 0x16A328 | 0x16A400 |
| 0x341B70 | 0x16AB98 | 0x16AC88 | 0x16B208 | 0x16B2D0 |
| 0x341BA0 | 0x16C2F8 | 0x16C410 | 0x16C948 | 0x16CA18 |
| 0x341BD0 | 0x16E810 | 0x16E8C0 | 0x16EEA0 | 0x16EF48 |
| 0x341C00 | 0x16F8B8 | 0x16F988 | 0x16FE20 | 0x16FEB8 |
| 0x341C30 | 0x170138 | 0x170210 | 0x170970 | 0x170A08 |
| 0x341C60 | 0x170C58 | 0x170D40 | 0x171248 | 0x1712E0 |
| 0x341C90 | 0x171D08 | 0x171DF8 | 0x172368 | 0x172400 |
| 0x341CC0 | 0x172B70 | 0x172C48 | 0x173060 | 0x1730F8 |
| 0x341CF0 | 0x173690 | 0x173788 | 0x173F70 | 0x174008 |
| 0x341D20 | 0x1742B0 | 0x1743D0 | 0x174170 | 0x174268 |
| 0x341D50 | 0x175468 | 0x175538 | 0x1759B0 | 0x175A48 |
| 0x341D80 | 0x176068 | 0x176140 | 0x1766C8 | 0x176850 |

From 0x341DB0 on, the classes no longer come in such pairs. That part has not been read.

## The next two kinds, as read from the assembly

**Class 0x341810, code 0x15AD08 to 0x15C038** (work 0xAA0 bytes, one shot at a time): a long finishing move with a camera.

- 0x15AD08 enters the hit with the three shapes of `ShotBall_AddHit`; 0x15AED0 shows the pictures, without exceptions.
- 0x15AFE0 fires: direction from node 0x14 to node 0x30, start 70 units along it, flag 0x100.
- 0x15B6C0 only passes on to `Shot_GetAttrKind`, as `ShotCine_GetNode` does.
- 0x15B6D8 runs in each picture of the flight. It counts pictures at 0x14 and has steps at 0x10: flying until picture 0x136, then held 70 units in front of the opponent, then shaking from picture 0x5C8. It sends out rings of particles at 0x15BC70 (30 each) and calls the unnamed effects 0x1CF938, 0x1CFBC0 and 0x1D28E0.
- `.rodata`: jump table 0x36E270, colours 0x36E290 to 0x36E2D0. `.lit4`: 0x3846CC to 0x38470C.

**Class 0x341840, code 0x15C038 to 0x15CCB0** (work 0xAC0 bytes, slot work 0x1E88 bytes): several objects created one after the other and let go together.

- 0x15C7A8 creates an object (`func_00182B38`) at event 0x10; the count is at 0xAA0, the objects from 0xAA4. The fourth one gets an extra mark.
- 0x15C9F0 lets them go five pictures apart, 0x15CA68 asks whether one is still there, 0x15C980 frees them.
- 0x15C038 shows the pictures without sort 2 and without part 1 of sort 6. All points are node 0x2E.
- 0x15CAF8 is `ShotRope_FollowNodes` with node 0x2E in place of 0x23.
- `.rodata`: jump table 0x36E2D0, table 0x36E2E8. `.lit4`: 0x38470C.

The code of class 0x341870 begins at 0x15CCB0, again with a hit entry of three shapes; its vectors stand 0x10 bytes further back, as in the kinds with a camera.
