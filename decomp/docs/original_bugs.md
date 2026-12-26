# Bugs in the original game

Mistakes of the original code that showed while it was decompiled. The C keeps them, because it must give the original bytes.

What the code does is certain, since it is seen in matching functions. What was meant, and what a player notices of it, is a guess. Unused code and parameters without a use are not listed.

## Fighters

### Guarding tests the same bit twice

- **Where:** `FighterGuard_Update`, `src/battle/fighter_guard.c`, states 0x3A to 0x40.
- **What it does:** while a fighter shows that a hit met its guard, bit 0x200 of word 4 starts that motion again. The `else if` behind it tests bit 0x200 once more, so motion 0x10B never starts there.
- **Probably meant:** bit 0x400.
- **Effect:** probably small. Further down, the same function tests 0x400 and starts the motion itself.

### Repeated ki shots ask for the wrong states

- **Where:** `FighterRepeatBlast_GetNext`, `src/battle/fighter_blast.c`, states 0xB5 to 0xB7.
- **What it does:** when bit 0x4000000 of word 4 is set, the fighter's own state chooses the next one. The code compares it with 0xAC to 0xAE, which it never is here.
- **Probably meant:** 0xB5 to 0xB7. The code looks copied from the states 0xAC to 0xAE.
- **Effect:** the change to state 0xCD, 0xCE or 0xCF never happens.

### A strong ki shot ignores the angle to the opponent

- **Where:** `Fighter_GetAttackWish`, `src/battle/fighter_wish.c`, the choice of state 0x88.
- **What it does:** it measures whether the opponent stands far to the side, then returns 0x88 in both cases.
- **Probably meant:** `FighterState_Join(0x41, 0x88)` for the far case, as the same function does for the states 0x49 and 0x87.
- **Effect:** the fighter probably does not turn to the opponent before this shot.

## Battle and effects

### A restart shifts where it should test

- **Where:** `Battle_Restart`, `src/battle/battle_main.c`.
- **What it does:** whether fighter `i` is loaded anew depends, among other things, on `(gBattle->flags2 << (1 << i)) != 0`. That is true for both fighters with nearly any bit set.
- **Probably meant:** a test of one bit for each fighter.
- **Effect:** a fighter can be loaded anew without need.

### The colour of a ribbon is lost

- **Where:** `Ribbon_GetColor`, `src/battle/ribbon.c`.
- **What it does:** it gets the colour by value, so the five colours that it sets never reach `Ribbon_Draw`, which draws in grey.
- **Probably meant:** a pointer to the colour.
- **Effect:** probably none. Nothing that creates such a ribbon has been found.

### Fast throws come out slow

- **Where:** `Sim_Throw` and `Sim_ThrowAt`, `src/battle/body_sim.c`, bodies that are thrown over the stage.
- **What it does:** when the squared speed is above 1200, the speed is multiplied by 1200 divided by the squared speed.
- **Probably meant:** the square root of that factor, which would hold the speed at the limit.
- **Effect:** above the limit, a faster throw comes out slower.

### A trail at the border of the picture gets a depth by chance

- **Where:** `Vu0Cur_ProjectPoints`, `src/sys/vu0.c`, as used in `src/battle/light_tail.c`, `swirl.c` and `trail.c`.
- **What it does:** it stops at the first corner outside the picture and leaves the corners behind it unset. The three effects do not look at its result and take the mean depth of all four corners, so what lay on the stack decides.
- **Probably meant:** to go through all four corners, or to skip the piece as `arc_fx.c` and `comet.c` can.
- **Effect:** a piece of the trail is drawn before or behind other effects at random. Seen in story part 3,2 for eight pictures.

### A matrix is copied, but the copy is not used

- **Where:** `Mtx_AxisZToEuler`, `src/sys/vu0.c`.
- **What it does:** it copies the matrix without the row that moves, then calculates with the matrix it was given.
- **Probably meant:** to calculate with the copy.
- **Effect:** not checked. It is none as long as the vector that is turned has 0 as its fourth value.

### The side of a lightning bolt has no effect on its height

- **Where:** `Bolt_SetPoints`, `src/battle/lightning.c`.
- **What it does:** it asks on which side of the line the next point lies, then calculates the upward step in the same way in both cases.
- **Probably meant:** another range for one of the sides.
- **Effect:** small; the bolt looks more even than planned.

### An empty scene is read through an empty pointer

- **Where:** `GscThread_Run`, `src/game/gsc.c`, seen when episode 23's first scene starts, which holds nothing.
- **What it does:** it reads its first command at address 0. The PS2 has memory there and goes on.
- **Probably meant:** a test for the empty pointer.
- **Effect:** none on the PS2. A PC version crashes there unless it allows for it.

## Menu screens

### Look flags miss clips of the same name

- **Where:** `MovieClipList_AddLookFlags`, `src/gfx/movie_clip.c`.
- **What it does:** when several clips have the name, it sets the flags of the first one again and again.
- **Probably meant:** the flags of each of them.

### Two buttons of a movie do nothing

- **Where:** `MovieKeys_Add`, `src/gfx/movie_keys.c`.
- **What it does:** for "btnOther1" and "btnOther2" it stores NULL in place of the actions.

### Actions behind a skipped address are lost

- **Where:** `MovieKeys_Run`, `src/gfx/movie_keys.c`, and `MovieSprite_RunActions`, `src/gfx/movie_sprite.c`.
- **What it does:** skipping a text stops on its closing 0, which is then read as the end of the actions.
- **Probably meant:** to go on behind the 0.

### An empty slot shows the item in front of the first

- **Where:** `ItemList_Draw`, `src/screen/item_list.c`.
- **What it does:** for the slot that is being changed it reads the entry `id - 1`, also when the slot is empty and `id` is 0.
- **Probably meant:** to test for an empty slot first.
- **Effect:** the picture and the flags come from the data in front of the list.

## Possible bugs

Seen in the code, but it is not known whether the game can get there.

### A password for a character behind the last one

- **Where:** `PassView_SetChara`, `src/screen/pass_view.c`.
- **What it does:** it accepts the numbers 0 to 84, but the save data has room for 84 characters, 0 to 83.
- **Probably meant:** below 84.
- **Effect:** number 84 would make a password from the data behind the characters.

### A character of the player's own that is not in the list

- **Where:** `CharaList_Build`, `src/screen/screen_list.c`.
- **What it does:** it looks the character up with `CharaList_FindId` and uses the place found without checking it for -1.
- **Probably meant:** to leave such an entry out.
- **Effect:** the entry in front of the list would be copied.

### Coming back after vanishing: a motion without its case

- **Where:** `FighterWarpAway_Update`, `src/battle/fighter_land.c`, state 0xD9.
- **What it does:** the motion that follows comes from `Fighter_GetIdleMotion`, which can also return 0x1A4 for some characters in flight. The `switch` knows only 0, 1, 0x32 and 0x33.
- **Probably meant:** a case for 0x1A4 as well.
- **Effect:** with 0x1A4 the state would never say that it is over.

### An item without a body belongs to the first side

- **Where:** `DropItem_FindTaker`, `src/battle/drop_item.c`.
- **What it does:** when the item has no body, it returns 0, which is the first side.
- **Probably meant:** -1, for nobody.
- **Effect:** the first fighter would get the item. Probably an item always has a body.

### A slow fade never ends

- **Where:** `ScreenFade_InTime` and `ScreenFade_OutTime`, `src/battle/screen_fade.c`.
- **What it does:** the step is 128 divided by the time, in whole numbers. For a time above 128 it is 0.
- **Probably meant:** a step of at least 1, or shorter times only.
- **Effect:** the fade would stand still. No caller of these two functions has been found.

### Too many palettes in a model

- **Where:** `CharaModel_LoadColors` and `CharaModel_NumberColors`, `src/battle/chara_model.c`.
- **What it does:** `color[256]` gets an entry for each palette at `slot * 20 + 1 + n`; slots go up to 31.
- **Probably meant:** a limit. The number that is stored is reduced to below 256, the index is not.
- **Effect:** from slot 12 on, with enough palettes, it writes into the views behind the array.

### No parts left for a model

- **Where:** `CharaModel_MakeNodes`, `src/battle/chara_model.c`.
- **What it does:** it uses the result of `ModelNode_Alloc` without a test for NULL.
- **Effect:** with all 0x3FF parts taken it would write to address 0.

### A movie with the rate 0

- **Where:** `Movie_SetRate`, `src/gfx/movie.c`.
- **What it does:** divides by the rate without a test.
- **Effect:** none is known; every caller seen so far passes 60.

### Buying from an empty list

- **Where:** `Shop_Control`, `src/battle/shop.c`.
- **What it does:** with an empty list the item's number is -1. The test for buying asks for a number of at least 0, so the code goes on in the branch for selling and reads the entry in front of the list of items, which belongs to the last character.
- **Probably meant:** to refuse with the error sound.
- **Effect:** if that value is above 0, the window for the number opens. Read from the code, not tried in the game.

### Two answers with the same result

- **Where:** `SaveScreen_Step`, `src/screen/save_screen.c`, state `SAVE_FIND`.
- **What it does:** it asks whether the memory card has a save, and goes to the same state in both cases.
- **Probably meant:** something else when a save is found.
- **Effect:** none is known.

### A damaged save can pass

- **Where:** `Mc_Checksum`, `src/sys/mc.c`.
- **What it does:** it reports bad data only when both of its two sums are wrong.
- **Probably meant:** when one of them is wrong.
- **Effect:** data with one right sum is accepted.

### Waiting that never happens

- **Where:** `Dma_SendVif1List`, `src/sys/dma.c`.
- **What it does:** it waits for the last transfer only if `gDmaIsReady` is set, and that is set only inside of the same branch.
- **Probably meant:** to set it after the first transfer.
- **Effect:** the wait never runs.

### A colour without its fourth value

- **Where:** `Stage_GetColor`, `src/gfx/stage_info.c`.
- **What it does:** it sets the fourth value only when there is no stage.
- **Probably meant:** to set it in both cases.
- **Effect:** none; nothing calls it.

### A test that can not be true

- **Where:** `StageSound_Update10`, `src/gfx/stage_sound.c`.
- **What it does:** it tests bit 2 of the flags a second time, after it has already returned for it.
- **Effect:** the part behind the second test never runs.

### The same pictures sent many times

- **Where:** `CharaDraw_SendTex`, `src/battle/chara_glow.c`.
- **What it does:** it sends all palettes of the model, and repeats that once for each palette.
- **Probably meant:** to send each one once.
- **Effect:** only lost time.

### The length of the wrong rotation

- **Where:** `Quat_Normalize`, `src/sys/quat.c`.
- **What it does:** it divides by the length of the result's old content, not of the rotation that it was given.
- **Probably meant:** the length of `in`.
- **Effect:** wrong unless both are the same variable.

### A product with the wrong part

- **Where:** `Turn_Mul`, `src/sys/mtx_stack.c`.
- **What it does:** one of its products is `a[0] * b[0]`.
- **Probably meant:** `a[0] * b[3]`.
- **Effect:** not known.

### A shift that is added twice

- **Where:** `Mtx_ApplyPoint`, `src/sys/mtx_stack.c`.
- **What it does:** it adds the last row of the matrix twice when `w` is 1.
- **Probably meant:** to add it once.
- **Effect:** the point is moved twice as far.

### Sides of a box with the wrong normal

- **Where:** `ColSphere_VsObb`, `src/gfx/col_sweep.c`.
- **What it does:** for the sides y and z all three parts of the normal come from the first column, and side y takes its sign from z.
- **Effect:** the direction in which a ball leaves such a side is wrong.

### Edges of boxes are not tested

- **Where:** `ColObb_GetContact`, `src/gfx/col_obb_test.c`.
- **What it does:** it skips the nine axes made from two edges when two equal calculations agree, which is nearly always, and uses exchanged parts of the matrix.
- **Effect:** none is known; no caller was found.

### A smallest number that is a hundred times too large

- **Where:** `ColBox_VsSeg`, `ColSphere_VsMovingSphere`.
- **What it does:** they compare with 1.1754944e-36.
- **Probably meant:** 1.1754944e-38, the smallest float.
- **Effect:** none is known.

### The volume of a ball

- **Where:** `RigidBody_InitSphere`, `src/gfx/rigid_body.c`.
- **What it does:** it calculates with 3/4 of π.
- **Probably meant:** 4/3 of π.
- **Effect:** balls are too light.

### Friction is always the same

- **Where:** `RigidBody_AddContact`, `src/gfx/rigid_body.c`.
- **What it does:** it only tests whether the friction is above 0 and then uses 0.9.
- **Effect:** the given value has no effect.

### A test with the wrong number

- **Where:** `PartGlow_MakePalette`, `src/gfx/part_glow.c`.
- **What it does:** it compares the place of a colour, already multiplied by 4, with 255.
- **Probably meant:** to compare the number of the colour.
- **Effect:** the branch never runs.

### The light of a fading fighter is not set

- **Where:** `CharaDraw_SetLight`, `src/battle/chara_draw.c`.
- **What it does:** one of its cases does not give `rate` a value when the flash is 0.
- **Effect:** the result depends on what was in the register.

### A test of the picture before

- **Where:** `CharaFace_Step`, `src/battle/chara_face.c`.
- **What it does:** the third test of its loop looks at `pics[i - 1].time` for a second time; the loop for the jaw runs with the number of the pictures over a table of 4 rows.
- **Probably meant:** `pics[i].time`.
- **Effect:** the test is never true.

### Too little counted for the shadow

- **Where:** `CharaShadow_GetSize`, `src/battle/chara_shadow.c`.
- **What it does:** it counts 36 words for each triangle, 48 are written.
- **Effect:** none, the memory is large enough.

### One edge of a letter is tested with the wrong corner

- **Where:** `Glyph_Draw`, `src/gfx/text.c`.
- **What it does:** the last copy compares its upper left corner with the lower right border.
- **Probably meant:** the lower right corner, as in the copies for the edge.
- **Effect:** not visible.

### No random numbers after 624

- **Where:** `PassRand_Get`, `src/sys/password.c`.
- **What it does:** it does not make new numbers when all are used.
- **Effect:** it would read behind the table; passwords need fewer.

### An end written one place too far

- **Where:** `PassBits_ToText`, `src/sys/password.c`.
- **What it does:** it writes its closing 0 one place behind the end.
- **Effect:** none is known.

### The second character of an item's password is lost

- **Where:** `Password_MakeItem`, `src/sys/password.c`.
- **What it does:** it never writes that field into the password.
- **Effect:** not known.

### One trail is cleared in every picture

- **Where:** `PostFx_DrawStage`, `PostFx_Reset`, `src/gfx/post_fx.c`.
- **What it does:** they set `clearMain` where `clearOther` was probably meant.
- **Probably meant:** `clearOther`.
- **Effect:** the other trail never lasts.

### Save data chosen twice

- **Where:** `TourBracket_Init`, `src/menu/tour_bracket.c`.
- **What it does:** it takes both players' save data and then replaces them with the first player's.
- **Probably meant:** an `else` in front of the second choice.
- **Effect:** the second player's memory card is ignored there.

### The last line of a list may be missing

- **Where:** `TourChara_Init`, `src/menu/tour_chara.c`.
- **What it does:** it divides the number of characters by 7 without rounding up, `TourChara_SetList` does round up.
- **Effect:** a last line that is not full could not be reached.

### One line is spoken twice in the second language

- **Where:** `TourChara_SayOver`, `src/menu/tour_chara.c`.
- **What it does:** the voices 0x3441 and 0x3442 both have 0x385A as their counterpart.
- **Probably meant:** 0x385B for the second.
- **Effect:** the wrong line is heard.

### An empty place is shown

- **Where:** `PassList_Draw`, `src/menu/pass_list.c`, and `PassInput_Draw`, `src/menu/pass_input.c`.
- **What it does:** both branches show the clip of an empty place.
- **Probably meant:** the second to hide it.
- **Effect:** not known.

### A mask is shifted after it was turned round

- **Where:** `UltimateChara_Control`, `src/menu/ultimate_chara.c`.
- **What it does:** it computes `~0x1000 << side` and `~0x800000 << side`.
- **Probably meant:** `~(0x1000 << side)`.
- **Effect:** for the partner bit 0 is cleared too, which asks for the first character's picture.

### Speed and step disagree

- **Where:** `Figure_Move`, `src/game/map_figure.c`.
- **What it does:** it multiplies the speed by `speedRate` always, the step only when the rate is above 1.
- **Effect:** not known.

### Smallest step instead of the largest

- **Where:** `Figure_Turn`, `src/game/map_figure.c`.
- **What it does:** it turns the model by at least 0.314 in each picture.
- **Probably meant:** 0.314 as the largest step (guess).
- **Effect:** small turns end too far.

### One entry more than the mask has bits

- **Where:** `AnimTable_Step`, `src/menu/sprite_anim.c`.
- **What it does:** it allows 65 entries with a mask of 64 bits.
- **Effect:** none is known: no table is that long.

### A picture is loaded twice

- **Where:** `Title_Init`, `src/menu/title.c` (part 11), and `UltimateTower_Init`, `src/menu/ultimate_tower.c` (part 12).
- **What it does:** they load the same part twice into the same place.
- **Effect:** a little time.

### Some tunes and one stage never come by chance

- **Where:** `StageSelect_Run`, `src/menu/stage_select.c`.
- **What it does:** it skips the numbers 0 and 2 of the list of the music, and always stage 7.
- **Probably meant:** the numbers of the player's choice, where 0 is "any" (guess).
- **Effect:** the first and the third tune and stage 7 are never chosen by chance.

### A character drawn by chance gets the wrong items

- **Where:** `SingleSelect_Run`, `src/menu/duel_single.c`.
- **What it does:** with characters of the player's own, it reads the items at the place of the entry "random".
- **Probably meant:** the place of that character.
- **Effect:** read from the code, not tested: the items are not those of the character that was drawn.

### An entry in front of the list is read

- **Where:** `ItemFusion_Draw`, `src/menu/item_fusion.c`.
- **What it does:** it reads `info[-1]` when no item is chosen.
- **Effect:** none is known.

### A short list scrolls above its start

- **Where:** `ItemFusion_Control`, `src/menu/item_fusion.c` (R2).
- **What it does:** with fewer than four items it sets the first line below 0.
- **Effect:** not known.

### Faces of the list before may stay

- **Where:** `UltimateRanking_SetFaces`, `src/menu/ultimate_ranking.c`.
- **What it does:** it skips a record whose first character is 0x86 or more.
- **Effect:** the line would keep the faces of the list shown before.

### A late guard to the right is judged as one upwards

- **Where:** `FighterHit_PassesGuard` (0x1FF008), `src/battle/fighter_hit.c`.
- **What it does:** with button 15 held it reads the guard value of button 12.
- **Probably meant:** the value of button 15 (0x23F3B0), as further down.
- **Effect:** an attack may be stopped or not against its own values.

### The camera keeps an old way

- **Where:** 0x1FA858, `src/battle/fighter_view.c`.
- **What it does:** when the looked-at part is the same at the start and the end, it clears `fromWay`.
- **Probably meant:** `aimWay`.
- **Effect:** the camera's own way is lost, that of its aim stays.

### One rate is never used

- **Where:** 0x1FA620, `src/battle/fighter_view.c`.
- **What it does:** it tests bit 0x400 of word 14 twice, for 0.3 and then for 0.2.
- **Probably meant:** another bit for the first.
- **Effect:** 0.3 never lasts.

### A bit is compared as a whole value

- **Where:** 0x223AA8, `src/battle/fighter_guard.c`.
- **What it does:** it tests the flags with `!= 0x80`, everywhere else single bits are tested.
- **Probably meant:** `!(flags & 0x80)` (guess).
- **Effect:** with other bits set the fighter sways all the same.

### The corners in the middle of a menu board use the width as height

- **Where:** `Menu_DrawBoard` (0x106F48), `src/battle/battle_menu.c`.
- **What it does:** the corner that the four quarters share is `x, x`.
- **Probably meant:** `x, y`.
- **Effect:** none to see: the board is always centred, and both are the same there.

### A computer opponent does not see the nearer edge of a low ceiling

- **Where:** `Com_CheckHeight`, `src/battle/com_move.c`.
- **What it does:** for a ceiling ahead it takes the direction to the nearer edge and then lowers `up`, if `up > d[1]`. That is never true there: `up` is at most 0 and `d[1]` above 0.
- **Probably meant:** `if (down < d[1]) down = d[1];`, as for the farther edge.
- **Effect:** only the farther edge decides how steeply the computer descends.

### An angle stands where a sine is expected

- **Where:** `Com_CheckHeight`, `src/battle/com_move.c`.
- **What it does:** before the start of a path it sets `up` or `down` to a quarter turn, 1.57, and later calls `asinf` with it, which is only defined up to 1.
- **Probably meant:** -1.0 and 1.0.
- **Effect:** not checked; it depends on what `asinf` returns there.

### The zoom of the camera for both fighters is not always set

- **Where:** `FighterView_GetBoth`, `src/battle/fighter_view.c`.
- **What it does:** `zoomRate` gets its 1.0 only below a distance of 100.
- **Probably meant:** 1.0 for every distance.
- **Effect:** none on the PS2, because the compiler made it 1.0 for every distance; another compiler may not, so a native build has to set it (the shape of the source is inferred from the code).

### The English win lines of Super Saiyan 2 Goku are off by two

- **Where:** the voice files of the English disc, played by `AdxSe_Play`, `src/sys/adx.c`.
- **What it does:** the eight win lines of fighter 2 lie two files early, at 28 to 35.
- **Probably meant:** 30 to 37, as for every other fighter and in the Japanese files.
- **Effect:** after a win it speaks to the wrong opponent: "Sorry, Grandpa" to Gohan. The PC version puts it right.
