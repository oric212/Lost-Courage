# Compiler lessons

What the original compiler makes of which C, learned from functions that match. Each entry begins with what the comparison shows, or with the C in question; the names in brackets are functions where it was seen.

To use it, find the section for the first `!` line of `fdiff.py`. New lessons go into the section where one would look for them, in one or two sentences.

## Check these first

- Every called function's return type and parameter order. A wrong prototype looks like a register problem.
- The order of statements and of declarations. It decides which value gets which register.
- `switch` against `if` chains, nested against joined conditions, early returns. They give different branches.
- Signedness: it decides `slt` / `sltu`, `lb` / `lbu`, `lh` / `lhu`. `long` is 64 bits.
- `extern` types. Globals of up to 8 bytes go through `$gp`, but only when the type is complete.
- The file. Whether a called function is defined earlier in the same file changes its callers.
- Constants. The decimals of a float are cut off, not rounded, and `fdiff.py` does not see a wrong one: write enough digits and check the image.

Most of these come from the BT3 project; its [guide](https://github.com/z3xox/Tenkaichi3Decomp/blob/main/docs/decomp_guide.md) has more.

## Sections

- [Working method](#working-method)
- [Branches and conditions](#branches-and-conditions)
- [switch](#switch)
- [Loops](#loops)
- [Exchanged registers](#exchanged-registers)
- [Constants](#constants)
- [Arithmetic](#arithmetic)
- [Addresses, pointers and arrays](#addresses-pointers-and-arrays)
- [Bits, bytes and 64-bit values](#bits-bytes-and-64-bit-values)
- [Calls, parameters and results](#calls-parameters-and-results)
- [Structures and the stack](#structures-and-the-stack)
- [Order of instructions](#order-of-instructions)
- [Packets for the graphics chip](#packets-for-the-graphics-chip)
- [Files, inline functions and data sections](#files-inline-functions-and-data-sections)

## Working method

- Code in front of a function does not change the compiler's result for it: `EdgeWall_Build` and `Bolt_Draw` come out the same behind 0 to 960 extra statements.
- Several differences that all move or add one instruction are usually one cause: read the first `!` line.
- Grids on Windows: variant names must differ in more than upper and lower case.
- Grids that vary a parameter's type: take the header's prototype out, or the file does not compile and the grid says 9999.
- When only a few lines differ, write 10 to 40 variants of the function (order of statements and declarations, `if` / `switch` / early return, index or pointer, a helper) and compare them all at once with `fdiff.py`; that settles most of them. After two or three rounds without progress, note the function in open_questions.md and go on.
- `fdiff.py` counts a few differing instructions but lists none: the call goes to another function with the same arguments (`Vec3_Sub`, not `sceVu0SubVector`, `KiDisc_CreateHeld`).
- The link says `undefined reference` to a name that is no longer anywhere: a C file with `INCLUDE_ASM` is not assembled again when a symbol is renamed; delete its object under `build/src/`.
- `fdiff.py` does not see strings either: two exchanged ones print `OK` (`DuelChara_Draw`). Only the image shows them.
- An operand that seems wrong in the original may be wrong in the source: `x` in place of `y` in `Menu_DrawBoard` cost 1,300 shapes. Read the bytes literally first.
- `li a0,24` in the slot of a plain `beq` also counts when the branch is taken. In `ShotFx_GetHitAction` that was wrong C, not another order.
- A function that resists all variants: let the compiler write its dumps (`-da`) and read why it chose the register or the order, then write a source with that property. The last eight functions fell that way within an hour, after thousands of blind variants.

## Branches and conditions

`beqz`, `beqzl`, `movn`, `movz`, `sltu`, `xori` where ours has another one.

- `xori v0,v0,0x0` in front of `movn` behind a test of a range, where ours has only `movn`: the body changes the variable in two statements, `f |= 2; f |= 4;` (`CharaList_Build`).
- Registers of a whole function differ while its code is the same: a chain `a || (b && (c || d))` may have been nested `if`s, each with its own copy of the body and of the `else`. The compiler merges the copies, but they count when it hands out registers (`CharaList_Build`, both conditions).
- A counter that steps back and starts again at the end: `*x = *x - 1; if (*x < 0) *x = N;` as two statements (`CharaList_MoveLeft`).
- Two arms that choose only one argument: repeating the whole call in both gives a branch, a variable gives `movn` (`BattleTask_ChangeStage`).
- `movn` and `movz` swapped: write the condition the other way round.
- A load whose value is never used: both arms of an `if (a == b)` became the same, because equal values may stand for each other (`HudHealth_Update`: `if (last == now) shown = now; else shown = last;`).
- `if (a) {call; Fit; Move;} else {call; Fit; Move;}` written out in full in both arms: the compiler merges the equal ends itself, and keeps one address register (`HudKi_Update`, `HudCombo_Run`).
- `sltiu v0,v0,1` where a plain comparison gives `xori`: the source is `if (a < b) x = 0; else x = 1;` (`HudTeam_Slide`).
- `negu` / `slti` / `movn` for an absolute value: `if (h < 0) { h = -h; }`; a `?:` gives `bltzl` / `negu`.
- `if (w < 4 && h >= 4) w = 4; if (h < 4 && w >= 4) h = 4;` shows as `movz` behind crossed `slti` (`Menu_DrawTree`).
- A comparison whose result nobody uses: `if` and `else` with the same statements (`HudRadar_WriteField`).
- The result sits in `v0` from the start and other values go to `v1`, `a0`: one early `return 0;` for each check and `return 1;` at the end (`ScreenFlash_GetPhase`, `Streak_SetPos`).
- A value between limits as two `slti`, `xori r,r,0`, `movz`, `movn`: `if (n < 3) { n = 3; } else if (n > 16) { n = 16; }`, not `?:` (`KiBlast_StartTrail`).
- One instruction differs and the listing shows nothing: a branch goes to another label. If it skips `move v0,zero`, the source has `if (!test()) { return 0; }` (`EffectHit_SphereVsSphere`).
- Two equal ends of branches that are not merged: the statements stand in another order in one of them (`EffectHit_ClashPass`).
- `bc1fl` or `beqzl`: its delay slot runs only when the branch is taken. Read the other way with the registers from before (`StgCol_UpdateFighter`: the stored value is the limit, not what the slot loads).
- A block of statements behind the later branches, reached from two places, with addresses built from an earlier base: it stands twice in the source and was merged (`Com_Queue`).
- `li v0,1` far in front of `if (flag) { if (n == 0) return 0; n--; } return 1;`: the source has the `return 0` in the `else` (`if (n != 0) { n--; } else { return 0; }`, all `StgBreak_Update*`).
- `beqz` over a single `li` where ours has `movz`: write both assignments in both branches (`if (!a) { width = 256; } else { width = 256; x = 256; }`); the common one is merged later.
- `move $v0,$zero` in the delay slot of the first test, results in `v0`: every test returns on its own (`if (x == NULL) { return NULL; }`), no `&&`.
- `movn` where ours branches around `|=`: the joined value is calculated first, then assigned in the `if` (`Com_GetPad`).
- `movz` on the result of a comparison without `xori`: the inline check returns in an `if`/`else if` chain (`if (y > MAX) { return 0; } else if (y <= 0) { return 0; }`), not joined with `&&` (`Storm_IsOnScreen`).
- `movn` where the original branches around one addition: both ways end in the same code, written twice (`if (x) { p += n; f(p); } else { f(p); }`, `WeatherPtcl_Draw`), or both ways load the value themselves (`Weather_Init`).
- `li`, `movn` or `movz` for a 0 or 1 that a test already gives: the original has `if`/`else` with two stores (`Snow_Init`, `state`).
- A `?:` written straight into an argument converts an integer branch in its own register; through a variable it does not.
- An early `return` inside an `if` block and an `else` branch give different jumps when both end in the same call: with the `return` each path keeps its own call (`ShotCine_GetCamFile`).
- The same instruction in the delay slot of a branch and again in the arm behind it: every arm of an `if` / `else if` / `else` sets the variable itself, with the common case first (`ShotRelay_UpdateFx`, `ShotStick_UpdateFx`).
- `c.lt.s 0,x` and then `c.lt.s x,0` in front of one block: `x > 0.0f || x < 0.0f`, not `x != 0.0f` (`Corona_UpdateParts`).
- `slt x,(a register that is known to be 0),y; movz y,1,x` is `if (y < 1) y = 1;` on a whole number read before; as `y ? y : 1` it gives one `movz` (`Swarm_SetEnd`).
- `return (flags & 1) && flags;` gives `sltu` and `movz` without a branch (`Comet_IsReady`).
- `ld` of two neighbouring words before `beqz` is `if (a || b)` over two `s32` members, joined by the compiler (`ShotHit_Update`).
- `beqzl; break 7` without its division: an `if (a % b == 0) { }` with an empty body (`LimbSwarm_Move`).
- `x = c ? a : b` stores once, `x = b; if (c) x = a;` stores twice (`stage_rings.c`).
- `c.le; bc1t` over a long arm: the short arm comes first in C, and its statements stand once more at the end of the long one (`blade_trail.c`).
- A compare whose result is not used: an `if`/`else` with the same statement in both arms (`fighter_view.c`).
- `slt v0,zero,x` with `movz`: `if (x < 1) x = 1;`, not `?:` (`fighter_hit.c`).
- `lui; and; sltiu 1` where ours has `sra; xori`: `if (x & bit) a = 0; else a = 1;`, not `!(x & bit)` (`fighter_fx.c`).
- `andi 0xFF` behind two arms: `u8 x = c ? a : b ^ 1;`, not `if`/`else` (`fighter_fx.c`).
- `sltiu v0,v0,2` with `beql` behind a test for NULL: `if (work != NULL && (u32)side < 2) { ... } return 0;`; early returns or `side >= 0 && side < 2` do not match there (`fighter_side.c`).
- `movz` in front of a NULL test: the `?:` stands in the argument of the call.
- `slti; bnez; li v0,1; b; move v0,zero` in each case: `if (!a || b >= 7) { return 0; } return 1;` (`fighter_pad.c`).
- `x = 0; if (!f()) x = 1;` and `x = !f();` give different code (`Fighter_WritePlace`).
- A choice between two calls stays a branch around `li` with one shared `jal` when both arms also hold the copy behind it: `speed = f(5); flight = speed;` in each (`FighterShortDashSmash_Update`).
- `c ? 0x2C : 0x2A` as a result can come out with its constants exchanged; two `return`s match then (`fighter_react.c`).
- `li a0,A; li v1,B; movz v1,a0,v0; b`: `if (!f()) { return A; } return B;`, not `?:` or a variable (`fighter_guard.c`).
- `addiu -1; sltiu 2`: `x == 1 || x == 2`; a `switch` gives `slti` and `blez` (`fighter_guard.c`).
- `bnezl` around a choice: `if (!(x & bit)) { n = c ? A : B; } else { n = B; }`; the other order loads B in front (`FighterRapidShot_Update`).
- `sltiu`, then `movz` with a 1 loaded before a call: `x = 0; if (a) { x = 1; } if (!f()) { x = 1; }` (`FighterBlast_Update`).
- `beqz` straight to the shared return: `!(a || b || c)`, not `!a && !b && !c` (`fighter_wish.c`).
- `move a0,v0; lb; bnez; move v1,v0` on the result of a call: `return p->a != 0 ? p->a : p->b;` (`fighter_param.c`).
- `sltu v0,zero,v0` at the end of a yes-or-no function: `if (flags & 4) { return 1; } return 0;` together with early `return 0;` for each test in front (`ItemWish_IsOver`). `(flags & 4) != 0` gives a shift.
- `sw` in the delay slot and a test of the register: `if (--x < 0)`. With `x--; if (x < 0)` the field is read again.
- `srav; andi 1` instead of `sllv; and` for `a & (1 << n)`: the mask is unsigned (`chara_pose.c`).
- `if (f) { if (g) A else B } else B` differs from `if (f && g) A else B` (`PassMenu_Run`).
- `if (--p->wait < 0)` differs from `p->wait--; if (p->wait < 0)`, which reads the field again.
- `x = 0; if (f & 0x1000) x = 1;` gives `sltu`, `? :` a shift.
- `li v0,-1` at the very top of a function: separate `if (x) return -1;`, not `||`.
- `x = 0; if (p) { ... }` keeps the 0 of an earlier comparison in a saved register, `if (p == NULL) { x = 0; } else { ... }` does not (`Figure_ControlEnemy`).
- `cond ? a * 2 + 1 : a * 2` reads `a` in each arm, `a * 2 + (cond ? 0 : 1)` once in front (`Lesson_Draw`).
- `r & (c ? A : B)` loads `r` once, `c ? r & A : r & B` twice (`DuelRule_Control`).
- `xori r,r,0` in front of `movz`: `if (b) x = A; else if (a) x = B;`, not two `if`s (`TourTable_Draw`).
- Two flag tests that ours merges into one `andi 3`: nest the `if`s instead of `&&` (`UltimateRating_Init`).
- The same assignment written in both arms is not the same as one behind the `if` (`Stage_Draw`).
- `if (i >= 7) { break; }` and `if (i >= 7) break;` can give different code (`HudHealth_Update`).
- A call with its own condition in each arm of an `if` is written out twice; a shared flag that is tested behind the `if` gives other registers (`StgCol_MoveFighter`).
- `if (!a && !b) { ... } return 0;` and `if (a || b) return 0; ...` share their ends differently (`Battle_CheckEnd`).
- `xori; bnez` for `x != 1` on a `u8`: the result goes into a variable that was set before (`Fighter_IsTouching`).
- `beq x,y,L; nop; b M`, the slot not filled from `L`: the condition is written the other way round, with a whole statement in each arm (`ShotRow_Fire`).
- A comparison of floats whose result nobody uses: an `if` whose arms became equal late.
- A compare without a branch, and a constant loaded again behind it: both arms are the same and contain a call; they are merged after the instructions are ordered (`Bolt_SetPoints`).

## `switch`

- In a `switch`, `return 0` inside a case and `break` to a `return 0` behind it give different code. When the logic is clear but the exits differ, try each case both ways (`BattleTask_ReloadStage`).
- `sltiu` in a `switch`: its value is unsigned; the order of the comparisons changes with it (`BattleState_CheckPause`, `HudRadar_UpdateItemRing`).
- `slti` 8, then `slti` 6 for "6 or 7": a `switch` with two cases (`Is6Or7`).
- Tables of cases can be read from the image: write the `switch` in the order of the bodies' addresses (`Com_GetAction`).
- A `beq` with 1 followed by `slti 2`, `bnel` to the default: the `switch` has a `case 0: break;` in front (`ShotSlot_GetFrame`).
- `beqzl; li $v0,1; jr ra; move $v0,zero` shared by the arms of a switch: every test on its own as `if (...) { return 0; }`, then `break`, and one `return 1` behind the switch (`BodySpark_IsOnScreen`).
- `beq x,1; beqzl x; beq x,2` in a switch over 0, 1, 2, where ours has `slti`: the value is unsigned (`SoftPuff_Start`).
- `beq 1; slti 2; bnez` with only two real cases: a third `case` stands with the `default` (`particle.c`).
- Two `li 1` for two fields set together: one of them is `state++` in `case 0` (`stage_dust.c`).
- `sltiu` twice in front of the branches: a `switch` on a `u32` with a range of cases (`fighter.c`).
- Comparisons where ours has a jump table: a `case 0: break;` too many or too few changes the choice, and with it the constants in front of the loop (`Fighter_DealPartDamage`).
- Cases with the same body: two labels on one body give `beql` with the shared value in the delay slot, or a range test; bodies written out separately keep two `beq` (`FighterVanishDash_Begin`, `fighter_react.c`).
- `slti` twice for a range, where `if (a < x || a > y)` gives `sltiu`: a `switch` that lists every value (`FighterRushClash_Begin`).
- Two arms of a `switch` with the same end are merged, but not in the original: set the variable first in its arm, not last (`FighterSkill_Begin`).
- A comparison `slti` with a value that no case seems to need: the higher cases exist and hold only `break` (`FighterFusion_Begin`).
- Only the instructions that load from the jump table stand in another order: it depends on the names and declarations in front of the function, not on its own code. Include another header, or change a declaration (`FighterBlastCaught_Begin`). No other kind of difference was found to depend on this.
- A `switch` whose value is tested for 0 first, and final calls that stay `jal`: `if (x == 0) { return; }` in front of it (`Shop_StepScene`, `SaveScreen_Step`).
- `fdiff.py` counts differences but lists none: also branches that go to another copy of the same ending. `return 0;` in each arm instead of one behind them, or the reverse (`Mc_Write`, `Mc_CheckFiles`).
- Two `case` with the same body leave an unused `li` of the second value (`Lesson_DrawTitle`).
- `slti n,2` and `bltz n`: `switch (n) { case 0: case 1: ... default: ... }`; the test `n >= 0 && n < 2` gives one `sltiu` (`Title_Control`).
- A saved register that is set and never used: a `case` with the same body as `default` (`StoryMap_Update`). `case A ... B` puts single values in front of ranges (`StoryItem_IsFound`).
- A test without a branch, `addiu -1; sltiu 10`: a `switch` whose cases only copy one variable to another (`Gsc_PrintCmd`).

## Loops

How a loop is entered and left, its counters, lists.

- A last call stays `jal` with `jr` behind it, where ours becomes a jump: it stands in a loop over a list of one entry, `for (i = 0; i < 1; i++)` (`PassView_Step`, `ScreenLine_Open`).
- Inside a loop, write an index such as `id < N ? 0 : 1` where it is used. The compiler moves it out of the loop itself, as `li` / `movn`; assigned to a variable before the loop it becomes `xori` / `sll` (`File_GetSize`).
- A loop with one test at its top and a jump back to it: `while` with `i++` as the last statement and `menu->items[i]` written out each time, not an item pointer (`Menu_FindMenu`, `Menu_FindChosen`).
- A list walked by a loop that starts with a jump to its test, or keeps two counters: index the parameter (`sprite[i].flags`), do not step a pointer (`Sprite_WriteCopy`, `Sprite_SetFlagsAll`).
- A list walked with the next pointer read late and copied (`lw v0; bnez; move s1,v0`): `for (link = &list->first; *link != NULL; link = &item->next)` with `item = *link` (`Bolt_Move`, `Bolt_Free`).
- A loop whose exit leaves the function: `return` and `break` give different loops (`Sprite_LoadTexture`).
- An empty loop that counts down: ours drops every `for` without a body; `loop: i--; if (i >= 0) { goto loop; }` stays (`CharaBurstSet_Update`).
- A body that jumps into the middle of its loop: the loop is a `for (;; part++)` whose exits are all `break` (`EffectHit_SphereVsChara`).
- A loop whose first tests stand at its end, behind a jump: `for (;;)` with the tests as `return` and `break` at the top.
- A loop with a `break` that comes out twice, once in front of the loop: the exit is a `goto` behind the block (`Com_Choose`).
- A pointer that walks a list has the register of the counter: the compiler keeps the copy with the later last use. `next = cur + 1; effect = cur; cur = next;` keeps `cur` (same function).
- A palette loop that counts up although nothing seems to use the counter: the original wrote `clut[i * 4 + 1]`, not a moving pointer. A zero stored from a float register (`swc1`) instead of `sw zero`: a float variable holds 0 at that point (`f32 dot = 0.0f;`).
- `move $s3,$sp` behind the constants in front of a loop is an index (`out.pos[num]`) that the compiler turned into a pointer; a pointer variable of the source would be set before them. So write `planes[i]`, not `plane++`.
- `move $v0,$a0; move $s1,$v0`: a `for` over a list that starts with the parameter.
- An inner loop over the corners of a triangle whose pointer is set after those of its fields: the outer loop steps an array of triangles, `tri->vtx[k]` (`Surface_DrawParts`).
- `lw $v0,0($s0); bnez $v0; move $s1,$v0` at the end of a loop over a list: it tests the link itself, `while (*link != NULL) { item = *link; ... }` (`AuraSpark_FreeAll`).
- `move v1,zero; move s3,v1; slt; beqz` in front of a loop where ours has `blez`: the counter was copied from another variable set to 0 (here the one that later lives in `v1`), and a test on a constant, dropped by the compiler, stood between that and the loop (`ShotToss_Update`).
- `move s3,s6` for a second zero: `events = i = 0` (`ShotToss_UpdateFx`).
- Two loops in one function whose counters get different registers: two counters (`DashAura_Begin`).
- A loop that is entered in its middle, with the end of its body in front of the first test, is a `for` whose body leaves through several tests of their own: `if (a) { isOff = 1; break; } if (b) { isOff = 1; break; }`. Joined with `||` the loop comes out in the usual order (`Comet_DrawRibbon`).
- A counter that is only counted up and never read still had a reader in the source, one that the compiler dropped late: a test whose body sets a variable that is not used afterwards. Without the test the counter vanishes too. Its place decides the register of the counter (`Comet_DrawTailStrips`, at the end of the body).
- A counted loop with a call that goes upwards with `slti` where ours counts down: the counter had one more reader that left no code, such as `if (i > last) last = i;` with a `last` nobody reads (`ShotSweep_UpdateMarks`, `ShotOrbit_UpdateBursts`).
- Taking an entry out of a list with `move a0,v0; move v0,v1`: `next = NULL, prev = NULL` at the top, though only the last branch uses them (`LimbPoint_Remove`).
- `sw a0,0(sp)` that nothing reads: a list walked with `for (link = &list; *link != NULL; link = &item->next)`, where `list` is the parameter (`SimList_GetLast`).
- `while (1) { if (i >= n) break; ... i++; }` keeps the test at the top; `for` copies it to the end (`movie_sprite.c`).
- The outer and the inner counter use each other's registers: declare the inner one for the whole function and share it between the loops (`CharaEdit_Draw`).
- A loop over an array with one element keeps the call inside from becoming a tail call (`ItemText_Step`).
- `while ((x = f()) == NULL) { }` tests the result, `do { x = f(); } while (x == NULL)` reads `x` again (`TeamSelect_Init`).
- A loop over 16 steps that counts up instead of down: the store goes through a structure (`out[j].a`), not `out[j * 4 + 3]`.
- Constants calculated behind the loop's first branch: write the whole index inside the loop, without a running variable (`CharaModel_NumberColors`).
- The saved registers are stored in another order in a function that is one loop: `for (;; p++)` instead of `while (1) { ...; p++; }`, or `while (1)` instead of `for (;;)` (`chara_pose.c`).
- Edges of strips as `((base + (i + 1) * 16) << 4)`, not `base + i * 256`: only the first becomes a counter of its own (`motion_blur.c`).
- `s32 w = 32, step = 32; num = 512 / step;` keeps the check for a division by zero (`warp_ring.c`).
- `if (x <= 0) { x = 0; break; }` whose block stands in front of the loop: the counter's step is written before that test (`StorySelect_Init`).
- `li` constants of a `switch` in a loop stand later than ours: `do { } while (!isDone);` instead of `while (!isDone)` (`TrainingMode_Run`, `PassMode_Run`, `Tour_Run`).
- Each loop of a function may need a counter of its own, declared in its block (`chara_guide.c`), or one of them is used for something else later (`Lesson_Control`).
- A walk `for (i = 0; i < work->cursor; i++) p = p->next;` gives `blez`, `addiu -1`, `bnez`.
- `while (1) { n = ...; if (n < a) { id = n; break; } }` differs from `do { } while (n >= a); id = n;` (`DuelChara_Control`, `Title_Control`, `tour_chara.c`).
- A plain `break` out of the main loop moved the whole loop; `if (a != DONE) { continue; } goto end;` did not (`DuelChara_Run`).
- `for (i = 0; i < 1; i++)` leaves no code but separates the blocks: it turns `bnezl` into `bnez`, changes registers and what is moved out of loops (`main`, `GreetingMode_Run`, `ClipPoly_DrawCur`; inferred from the bytes).
- Offsets -4 and 0 from a pointer in a loop: the source has a pointer to the second field, `s32 *y = &pos[i - 1].y` (`HudFrame_Update`).
- An index that goes through an `s64` copy, `s64 n = i; ... (s32)n * 32`, becomes a counter or pointer of its own (`CharaShadow_DrawFrame`).
- `addu` with a register whose value is a known constant, where ours has `addiu`: the code behind the loop stands inside it, in the block of the `break` (`TexParts_Read`).
- The same value is loaded into the same register in several blocks, where ours takes others in some: the loops between them run to a variable, `s32 num = 30; i < num` (`HudRadar_WriteField`).
- `move v1,zero; sw v1,n(sp)` for a counter on the stack, where ours has `sw zero`: it is set in its declaration as well as in the `for` (`Sprite_Write`).
- Two pointers of a loop stepped in another order: an index made of the counter at the top of the body, `n = 21 + i`, not a second counter (`HudHealth_Update`).
- The counter and the start of a strip have each other's register: `x` is a variable of its own, stepped by 32 at the end of the body (`GsReg_DrawVeil`, `Sprite_ClearScreenAlpha`).
- The same store in both arms, not joined, in front of the step of a loop: the step belongs in the `for` header, not at the end of the body (`Flash_Emit`).
- An address that is stepped through the loop, where ours is calculated each time: `a[i]` is written out at every use, not kept in a pointer (`Fighter_FillResult`).

## Exchanged registers

The same instructions, but two values have each other's register.

- Saved registers swapped between two values that are otherwise equal: their number of uses differs. Compute a part shared by both arms of an `if` once, in front of it (`AdxSe_Play`).
- One variable for two unrelated uses can cost a register copy: give each use its own (`Battle_Update`).
- Saved registers swapped between two variables: a variable set in two `case` blocks may be two variables (`BattleTask_RestoreFighter`).
- Two saved registers swapped after a run of calls: try the order of the statements that use the results (`Menu_Update`: `frame = 0` came first).
- Two counters of one loop in swapped registers: swap them in the `for` (`num++, digits--`, `HudNumber_Set`).
- A value kept in a register where ours takes the stack: a second branch with the same statements, merged later, gives it more uses (`EffectHit_ClashPass`).
- Two saved registers swapped in the whole function: `*.lreg` of `-da` lists uses and length of each variable; the larger `log2(uses) * uses / length` gets the first register. A variable declared inside a `case` block can settle it (`Com_UpdateFind`).
- `lw s3; move s2,s3`: a value read once and copied to a second variable, with other statements between the two (`Com_CheckHeight`).
- Each result of an allocator stays in `v0` and goes straight to `a0`: every use has its own variable in its own block, not one shared variable (`StgBreakScene_Update`).
- Registers of a whole function swapped because a parameter is recalculated (`width *= size * 0.0625f`): give the result a variable of its own (`Spray_DrawSprite`).
- The parts of a float expression are calculated in `$f0` and only the result goes to a saved register, where ours stays in the saved one: the variable is declared at the top of the function and used by several blocks or loops, not declared in each (`WaterSplash_Add`, all four large functions of `water.c`).
- The address of a local taken before a loop and kept across it, or registers off by one all through: the code was written out twice, not shared by an inline function (`SolarFlare_UpdateFight`, `SolarFlare_UpdateScene`).
- A quotient whose dividend and divisor have each other's register: both as locals, the divisor first (`Corona_UpdateSet`).
- Two values start equal, but the original keeps the source in a register of its own: assign them after the statement that uses the source (`alphaStep = (a1 - a0) / num; alpha = a0; last = alpha;`, `FocusLine_DrawScreen`). Two float registers swapped in the same function: the position of the two stores in front of the divisions.
- The same loop in several arms of a `switch`, with the saved registers of `task` and `work` swapped: the loop is written out in each arm and shares one `line` and one `i`; an inline function gives each its own (`FocusLines_Update`).
- Only the numbers of the registers for reloads differ over a whole large function: one stack slot is read from another variable than in the original. Look which argument register is stored there at the beginning (`Trail_DrawBent`: `param`, not the first argument).
- A value on the stack in one loop and in a register in the next: two variables (`stage_hit.c`).
- A pointer that is set in several blocks stays apart from its copy only when it is declared outside of them, as `packet` in `ADD_REG` (`pic_tex.c`).
- A parameter that is calculated again has a variable of its own (`rate` in `eft_prim.c`).
- Exchanged saved registers around two arms that do the same: write the arms out twice (`Fighter_UpdateTouch`).
- Two constants or addresses with the same number of uses and the same length of life get their registers in the order of the compiler's hash table, which depends on names and numbers: a tie. Look for a form that changes a length by one instruction. In `Reward_Draw` it was the position 0, 0 of the digits, kept in two variables `x` and `y`. The dump `.lreg` shows uses and lengths.
- Such a tie also turns when the file's constants (`LC0`, `LC1` ...) get other numbers. Extra texts in front to reach this are no solution: they land in the image. A test over all open functions found none that depends on it.
- A result stays apart from the parameter it is made of: a store that is overwritten, `alpha = 0; alpha = x * fade;` (`StageObj_GetAlpha`).
- `sum = a + b; if (x > sum)`: a sum with a variable of its own changes the registers behind it, and so does one variable for the whole function instead of one for each block (`ColObb_VsObb`).
- Buffers in blocks of their own share one place on the stack. If the original has a place for each, they belong to the function, or to one block that goes on to its end (`StorySelect_Draw`).
- `x &= m; x |= y;` differs from `x = (x & m) | y`, and `mark--` before its uses from `mark - 1` in each.
- A variable at the top that several blocks or cases share gets one register, a variable in each block others.
- One variable used again for an unrelated value shifts the registers: the flags in the counter `n` (`HudFrame_SetFlames`), one variable for length, cosine, quotient and root (`Quat_PackDir32`), the parameter `up` as target of the last step (`Mtx_MakeFromDirDown`).
- A value used in both arms, calculated again in each by an inline function (`Quat_Slerp`).
- The constant 1 of a bit test in a variable of its own, `s32 hit = 1; isHit = result & hit;` (`RushBall_PostUpdate`), or a 1.0 that goes through one, `f32 on = 1.0f; isFront = on;` (`Emit_DrawSprites`).
- Two saved registers with the same uses and length: join or split a `pkt += 2` that stands behind two arms (`ShockWave_CopyScreen`).
- A light or pointer that both arms of the last `if` set: write it in both (`HudKi_Update`).
- A copy of a pointer vanishes that the original keeps: a dead assignment after its last use, `packet = NULL`, makes the variable outlive the block (`Bolt_Draw`). It does nothing in C, so try natural forms first.
- `x + (zero << 4)` with a local `zero = 0` is only folded in the last pass and leaves a plain copy of the register (`Glow_DrawSprite` and its kin).
- The saved registers of a whole function are rotated: look for one store that stands inside an `if` instead of behind it (`Flash_AddPart`).
- Two float registers: write a product out twice instead of naming it, or split a sum into two statements (`HitSpark_Emit`).
- Float registers of a whole function: a late `x = f(x)` gets a variable of its own (`Com_CheckHeight`).
- Words that are built again: into new variables, not in place (`CharaModel_MoveTex`).
- Two values with equal use counts exchanged: compare their lengths in `.lreg`. An `s32` result cast to `u64` adds a sign extension that prints nothing but lengthens lives, so look for functions declared `u64` that return `s32` (`Bloom_Draw`).
- The copy of a parameter (`move`) comes late and its register counts from there: `order = layer;` survives only if `layer` is assigned again afterwards (`Prim_SetBlendList`).
- A saved register that nothing uses, or a value in a lower one without a visible reason: a test whose body sets a variable that is not read again (`if (x) { v = 0.0f; }`). It leaves no code, but `x` counts in the allocation. The body must not fit a `movn`: a float, a load or two assignments (`Swirl_Step`, `ItemFusion_BuildList`).
- Loop counters in a higher register than expected: another loop of the function, also one that looks like an inline helper, uses the same counter (`Lightning_Add`).
- A constant that lands in a saved register too early: the variable that takes the result is used for something else in another block (`Bolt_SetPoints`).
- A float register that no variable name explains: a value shares preferences with the result of the instruction where it dies. A block that appears twice with other constants is an inline function with pointers for its results; `0.5625f` was `0.75f` squared (`Camera_MakeField`).

## Constants

Where a constant is loaded, and how often.

- Two constants loaded in the other order, both in front of an address: they are local variables declared ahead of the pointer (`s32 h = 0x28, w = 0x200;`, `ScreenLine_Step`).
- A constant loaded after the values it is used with: it sits in a variable of its own (`half = 0.5f`).
- A constant that is a local variable (`s32 powerMax = 6000;`) is loaded by its own `li` before every use, and a division by it keeps the `break` check.
- Float constants loaded in another order in front of a loop: variables set there, in the order of the loads (`range = RAND_RANGE; round = TWO_PI;`, `Streak_AddParts`).
- A constant index kept in a register, with `base + index * 4` built from it, though nothing loops: the index is a variable of its own in that block (`s32 n = 4; work->ring[n]`), not a literal and not the counter of the loops before (`PowerFx_Update`).
- A constant built long before its only use, in a block of its own: it was hoisted out of a loop, also one that runs once (`do { } while (0)`, `StgCol_SplitStep`).
- A float in `.sdata` read with `lui` instead of `$gp`: a literal near the largest number (`3.4028233e38f`); the compiler stores one copy for each function (`HIT_FAR`).
- `li v1,30; slt` instead of `slti`: the limit is a variable, compared from the left (`Com_RunSeq`).
- A constant is loaded in front of a loop where the original loads it inside, or the other way round: the loop pass compares the constant's use with the number of instructions in the loop, so a few instructions more or less anywhere in the loop decide it. `-da` writes `*.loop`, which says "moved" or "not desirable" (`Com_MeasurePath`: `flags = path->flags[i] & ~1; path->flags[i] = flags;` with an `s32` counts one more each than `&=`).
- A constant loaded inside a loop, before a branch that does not need it: a variable of its own (`single = 1;`) set there (`BtlScene_CheckStageChange`).
- `mtc1 $zero` in front of the first test of a function: a float variable declared with `= 0.0f`, although it is set again before its real use.
- A constant loaded before a branch and used behind both ways: a local variable set at the top (`f32 height = 270.0f;`, `Stage_GetStartPos`).
- A constant used twice in a loop is hoisted when the loop has at most 256 instructions. `-da` prints the number ("real insns"); one more instruction decides it (`StgBreak_DrawModel`: `if (test()) { n++; }` instead of `n += test();`).
- `addiu $v0,$v0,0`: a constant argument of an inline function came through a variable that was set before a branch (`Geyser_Draw`).
- `sw $zero` for 0.0 where ours keeps it in a saved register: choose the value before it with `? :` instead of `if` (`Cloud_Load`).
- `li $v0,0x8F00; slt` where ours compares with 0x8EFF: the bound was a variable (`bottom << 4`), folded later (`Surface_IsOffScreen`).
- A constant loaded into a saved register inside a loop, or shared by two calculations while others are loaded again: it is a variable (`dist = 0.0f` at the start of the loop, `spread = 3.0f`), not a literal (`WaterTrail_Add`, `WaterWake_Update`).
- `li $v0,1` again although another register holds 1 already: the first 1 came from an expression that only later turns out constant, `(rand() & 1) / 2 + 1` (`Bolt_Start`). An unused call of `rand` in front points to it.
- An integer in `.sdata` that is read with `lui; addiu; lwc1; cvt.s.w`: no variable of the game. The compiler put the constant there itself, because an `s32` set in front of the loop (`fade = 50`) found no register and is needed in the FPU (`Smoke_TaskDraw`, `LightTail_Draw`).
- The assembler cuts float constants off instead of rounding them. If `romdiff.py` shows a last digit off by one, write the constant with one more digit (2 pi here is `6.2831853f`).
- A constant loaded inside a loop right before its use, with the operands in source order (`mul.s $f12,$f3,$f12`), while other constants sit in saved registers: a variable set before the loop that found no register (`f32 step = ...;`, `ShotPress_AddRing`).
- `li v0,160` / `bne` and later `slt v0,v0,v1` instead of `slti 161`: the constant is in a variable set right in front of the test (`ShotFall_UpdateModel`).
- `li` of a constant right before its only use, while ours moves it up between other instructions: a variable set as the first statement of the loop (`blend` in `EftRay_DrawPoly`). `-da` shows it: in `.greg` the order of the registers, in `.lreg` uses and length of each; equal priorities are decided by one instruction. The priority is `floor(log2(uses)) * uses / length * 10000`, rounded down; from the lengths follows by how many instructions the original must differ (`Emit_DrawSprites`).
- A constant is loaded once and kept over calls in one arm, loaded again right before the last call of the other arm, and not reused behind both: the arms end in the same statements, which the compiler merged; write them out in both (`DashFlame_Add`).
- An `li` of a small number at the start of a function, long before its first comparison: a local with that value (`DashAura_AddFlame`).
- Float constants of a call loaded straight into `$f12`, `$f14` and copied from there, while ours takes them out of the loop: a parameter behind them has a conversion with a branch (`float` to `u32`). Write the conversion in the call and put the floats in front of it in the parameter list (`SoftPuff_Draw`).
- When a constant is loaded anew in one branch and taken from a saved register after it, the statement that uses it stands once behind the branch, not in it (`part->move[3] = 1.0f` in `Comet_AddParts`).
- A constant that is loaded before the address of its target, together with the next call's argument, was a local variable like the ones beside it (`numI` in `StageFx_Init`).
- Constants moved out of a loop come in the order of their first use; `f32 high = 96.0f;` right in front of its use changes that order (`stage_dust.c`).
- `li 1` in front of a `switch`, in the register of a later result: that variable starts at 1 (`SideSwarmFx_Update`).
- A constant step loaded before the field it is added to: the macro has the start value as an argument instead of reading the field (`StageFx_UpdateF`).
- A constant that is loaded at the top of a loop instead of in front of it: its variable is set again later in the loop, even if that value is never used (`stage_add.c`).
- A constant as the first factor, and constants moved out of a loop in other registers: `step = PI;` in front of the loop, before the start value is set, then `step * i` (`stage_hit.c`).
- Zeros stored from a float register: `v[3] = 1.0f; v[0] = v[1] = v[2] = 0.0f;` (`EftTask_Init`).
- `mtc1 $zero` behind a call: the variable was set to 0 in front of the call (`FighterFx_AddFocusLines`).
- 1/6 and 1/3 are written `0.16666668f` and `0.33333335f`: the compiler cuts `1.0f / 6.0f` off instead of rounding it.
- A float constant that is loaded again instead of shared: `if (c) x = 1; else x = 0;`, without `x = 1` in front (`fighter_hit.c`).
- Two float zeros exchanged: another declaration stands between them (`FighterLongDash_Update`).
- `li s0,10000` behind a call, used only once: a local constant that is set before the call (`fighter_wish.c`).
- `li 1` in front of a branch: `x = 0; if (c) { x = 1; }` (`fighter_wish.c`).
- Floats in `.sdata` that nothing reads, with the same values in `.lit4`: `const f32` globals (`body_sim.c`).
- `x = v == 0.0f ? usual : v` instead of `if` / `else`: constant and value share a register, and 0 is loaded again for each test (`CharaModel_Setup`).
- `fdiff.py` does not compare constants. The compiler cuts floats off: π as 0x40490FDA is `3.14159265f`, `3.1415925f` gives ...FD9; 2π is `6.2831853f`.
- A constant is loaded anew behind a call: its first use overwrote its own variable, `max = 1500; max = radius + max` (`StageObj_Break`).
- A constant that the original calculated must be written as its product, `9.8f * 15.0f` or `1e-6f * 1e-6f`, since the compiler cuts decimals off (`rigid_body.c`).
- Without small data (`-G0`, the overlay) a float is built from two halves in `$1`; `sony_as.py` does that when it gets `-G0`.
- The compiler cuts floats off instead of rounding them, so a constant may need one digit more or a last digit one higher than printed: 1388.8889f. `fdiff.py` does not compare the constants, only the image does.
- A float constant in a variable of its own that is set at the top gets no saved register, but it is loaded where it is used, into `$f1` (`Fighter_Turn`).
- `li` of a constant directly in front of its only store, behind the argument of the next call: a variable that is set at the top of the function (`partNum` in `TexParts_ReadPair`).

## Arithmetic

Floats, rounding, division, the order of terms.

- `w < 0` kept in a register and used by several `movn`: plain signed divisions of the same value, `w / 16` and `w / 64` (`Film_SendPicture`).
- Constants loaded but never used, or a division check (`beql`/`break 7`) without its division: the source divides the same value again, or divides and ignores the result (`Battle_RestoreFighter`: `idx = chara / 9;` before each use).
- `x += 143; x -= cut;` as two statements keeps the two additions, `x += 143 - cut` regroups them (`HudHealth_SetBar`).
- `power = a / b; power = power * c + d;` as two statements gives other float registers than one (`HudShake_Hit`).
- Float to `u8`: through `(u32)` it compares with 0x4F000000 first, through `(s32)` it converts directly.
- `(x + 0x700) << 4` keeps the addition in front, `(x + 0x700) * 16` becomes `x * 16 + 0x7000` (`Menu_DrawPicture`).
- `y += n;` and `n` added in every use differ in when arguments are loaded (`Menu_DrawPicture4`).
- A whole chain of float operations in one register (`mtc1 $f20` ... `mul.s $f20,$f20,...`): the variable is declared inside the block and set once there (`HudRadar_WriteField`).
- A float parameter that is multiplied in its argument register, while another one is saved first: the first result goes into a variable of its own, `h = height * scale;` (`LightTail_DrawGlow`).
- A long sum is added in another order: the compiler regroups one expression, but not separate `sum += x;` statements (`Com_UpdateTargetParts`).
- A division of two constants that is still done at run time: the divisor was set in front of the loop or a branch and the quotient is taken where the compiler no longer knows it.
- `mov.s` of a product that was calculated in front of the loop: the variable is set twice, `size = 2.0f; ... size = scale * size;` (`WaterSplash_Add`).
- Rounding up: `s16 to = end == whole ? whole : (s16)(end + 1.0f);` with `s32 whole = (s16)end;` (`HitSpark_SetTracks`).
- `x = a * f(b) + g(c)` in one line evaluates the calls in another order and other registers than a separate `x = g(c);`. Try both when only float registers differ.
- A quotient put in a variable before it is passed on (`half = n / 4; f(half)`) swaps the two registers of the rounding step.
- `subu`, `sll 1`, `sra 1` after a halving: `(n + n % 2) / 2`, half of n rounded up.
- Sums such as `(a + b * r) * size - x` that collect in a register higher than the loads: a variable takes the sum, is multiplied in a statement of its own, and is reused for each target (`STEP_TO` in `corona.c`).
- A formula with many products whose order nothing else explains: the products are locals of their own, in the order of the `mul.s` (`Rope_MakeTurn`).
- `product + part->x` and `part->x + product` choose different float registers; when only the numbers of the registers differ, swap the two sides (`Swarm_DrawStrips`).
- `(a + b) + (c + d)` from left to right: `a + b + c + d` with four loads comes out as two pairs in the original too; write the plain sum first (`Trail_DrawStraight`).
- A constant divisor loaded once for the division and once more for the check `break 7`: the literal stands twice in the source, `rand() % 360` each time, no variable (`stage_dust.c`).
- A float that is calculated and compared but never used: the same clamp stands once more behind the loop (`StageFx_DrawListE`).
- `step * i` with the step as the first factor: `step` is a variable, not a constant written in place (`stage_add.c`).
- `mul.s` by a scale only after the next `rand()`: `speed *= scale;` is a statement behind the next value's (`stage_hit.c`).
- `x + (t = -(f32)w)` keeps `neg.s` and `add.s`, `x + -(f32)w` becomes `sub.s` (`pic_anim.c`).
- One division check instead of two when a number is rounded up: `rest = x % 10; if (rest) { x = x - rest + 10; }`.
- A quotient that is calculated before a call has a local of its own (`fighter_param.c`).
- A limit written as a macro that repeats its argument, `(x) < 0 ? 0 : ((x) > 0xFF ? 0xFF : (x))`, matches where a variable or an inline function does not (`movie_draw.c`).
- A second `mult` with exchanged operands: the source writes the product twice in different order, `(row + 1) * height` and `height * row` (`Menu_DrawPart`).
- A 64-bit word of several fields that is put together in steps, `tex0 = a; tex0 |= b; tex0 |= c;`, is scheduled differently from one expression (`Menu_DrawPart`).
- `mult` where a literal gives shifts: the size is a variable, `bottom * i`. `cond ? right / 2 : 0` with a variable puts the 0 into a register in front of `movn` (`Ripple_DrawNet`).
- `x * 1.0` that is not left out: the 1.0 is set on one path only (`FighterView_GetBoth`).

## Addresses, pointers and arrays

`addu`, `sll`, offsets, and which pointer a loop steps.

- `(array + i)->m` adds the index first (`addu v0,idx,base`), `array[i].m` the base first or the member offset (`Battle_Restart`).
- `addu rX, base, index` with the base first: a pointer to the array element was stored in a variable (`side = &gBattle->side[i];`), not indexed in place.
- `p = &gBattle->result; p->unk8[f()]` reads `gBattle` before the call, `gBattle->result.unk8[f()]` after it (`BattlePhaseOver_Begin`).
- Two addresses in a loop where one counter should do (`addu a0,s1,a2`, `addu a1,t1,a2`): the elements are plain arrays (`corner[i][0]`), not structs (`Sprite_Transform`).
- `addu` with the offset first (`addu v0,s0,v1`) where ours has the base first: the element is an array member, or the address was built as a number, `(T *)(i * sizeof(T) + (u32)base)` (`Bolt_AddPoints`).
- A constant table read as `*(table + 10)` and as `table[10]` gives different address code (`HudClock_Update`).
- `addu` of index and base in the other order: a pointer taken first, `out = &pkt[odd];`, before the value is calculated (`HudRadar_WriteSearch`).
- Addresses in a loop as (object + 4) + (index * 16 + offset), each in a register of its own: the array's elements are structs `{ f32 x, y, z, w; }`, not `f32[4]` (`Streak_MoveStreaks`).
- A field stepped with a pointer that is taken out of the loop, while ours indexes, or the other way round: write `PuffPart *part = &puff->part[i];` inside the loop instead of `part++` (`BackPuff_MoveParts`).
- `list + (num << 6)` and then the offset of the array: `*(list->tri + list->num)`, not `list->tri[list->num]` (`StgCol_CollectCb`).
- A field is read through the outer struct once (`0xBE4(a0)`) and through the pointer afterwards: the first test is written `com->path.num`.
- `x = cur; cur += n;` on a pointer in a structure: copy it to a local, step the local, write it back (`EftHitArena_Alloc*`).
- `sll` and `addu` for an array in each round where ours steps a pointer: try an array of structs instead of `[n][2]`.
- `sll; addu` for each field where ours steps a pointer, also with structs: `((f32 *)((u32)array + (i << 4)))[n]`.
- `addiu $a2,$sp,0x18; addu $a3,$a2,index`: the offset of a field is added to the array before the index. The array holds structs of `s32` (4-byte alignment), not vectors aligned to 16 (`Surface_DrawTriClipped`).
- A value converted from the same field twice where ours does it once: something was stored through a separate pointer in between (`s16 *num = &wall->quadNum`).
- A global pointer read in front of a branch, used behind it and then read again: only the first store goes through a local copy (`snow->stage = ...; gSnow->texFile = ...`, `Snow_Init`).
- A field read again on every path although nothing changed it: the original goes the whole way each time (`slot->def->kind`), without a local for the middle pointer (`ShotSlot_GetFrame`).
- Pointer or index into an array decides which addresses a loop keeps; which use takes which can be searched for (`EffectHit_CharaPass`).
- `Item *p = &work->item[i];` in a loop addresses with base and offset; `work->item[i].x` folds the offset into the pointer.
- `addu` with base and index in the other order, everything else equal: read through a pointer declared first, `f32 *base = work->width; base[i]` (`AuraFlame_GetWidth`), or through an inline function that returns the element's address (`Aura_SetColor`).
- An array of four numbers on the stack that ours steps through with a pointer, where the original adds the index each time: a structure with `x, y, z, w` (`AuraFlame_DrawAll`).
- `addiu $v0,$s0,0x20; addu; lwc1 4($v0)` where ours folds the 4 into the constant: the vector is a struct or union aligned to 16, and the code names its member (`pos.v.y`), not `pos[1]` (`ShotTimed_FollowEvents`).
- The address of each field of an array element kept in a register of its own: an array of a plain structure; with `aligned(16)` or `f32 [4][4]` it becomes one base with offsets (`Emit_DrawSprite`).
- `addiu` of the link's address in both arms and one load behind them: `link = &part->next` stands in each arm (`Corona_UpdateParts`).
- The offset of an array inside a structure is added to the index (`base + (i * 16 + 0x160)`) and the member's offset to the base: the elements are plain structures `{ f32 x, y, z, w; }` without the 16-byte alignment, not `VuVec` (`DashAura_MakeTables`).
- A global pointer read again in every turn of a loop, with only its address part kept: the code names the global each time (`CoronaPart_Add`).
- Corners on the screen as a structure `{ x, y, z, w }` instead of `IVec4` keep the compiler from walking a pointer through `screen[i].w` (`Arc_Draw`).
- Fields of a structure read again in one arm of a `switch` while the other arms reuse them: that arm works on its own copy of the pointer (`particle.c`).
- Pointers to the current and the last element, set at the top of the loop's body, fix the steps of its addresses (`Ribbon_Move`, `Ribbon_Draw`).
- A comparison of a pointer with -0x10: a member array at 0x10 is tested as an address, `desc->unk10 == NULL` (`limb_swarm.c`).
- `addiu v0,sp,x; addu` for only the fourth member of a screen position: the element is `{ s32 at[3]; s32 w; }` without alignment (`Flash_DrawParts`).
- A global pointer copied from one register to another right away: one local that is set from the global twice (`SideSwarm_Start`).
- A field that is read again after a test: a store through a variable index stood between, `timer[n]` (`stage_add.c`).
- `tex0 = tex[i].tex0` in two arms with the operands of `addu` exchanged: a local `entry = &tex[i]` in each arm (`pic_anim.c`).
- Addresses added as (base + offset) + (index + k): an array inside `file->flight[idx]`, where `flight` is an array in the structure, not a pointer (`fighter_view.c`).
- The global pointer is read before both arms that choose an offset: copy it to a local first (`fighter_wish.c`).
- `sltu; sll` for an index: put the comparison in a local first; `x[a != 0]` gives `movz` (`fighter_param.c`).
- `addu base,index` with offsets 4 to 12 behind it: an inline function returns the element's address (`Place_Get` in `fighter_param.c`).
- The offset of an array element's field split into a constant for the address and a remainder of less than 16 in the load (`320` and `4(v0)`): the element's type is aligned to 16 (`Pad`, `CharaEdit_Control`).
- `i = flags & 1` where the original selects between two constants with `movz`: the flags are unsigned (`GameEdit.flags`).
- `ids[i * 2]` instead of `*ids; ids += 2` keeps a loop from being counted down (`movie_shape.c`).
- `base + offset` where ours adds `offset + base`: keep the address in a local variable before reading a field through it (`TeamSelect_SetFaces`).
- An index with one part behind `?:`: write the common part outside of it, `item[top + (isChoice ? line - 1 : line)]` (`ItemList_Draw`).
- `beqz; move $a0,$v0` before a pointer is used: test the global itself, then read it into the local variable.
- A field is read again at each use: write some of the reads through an inline getter or as `b[-1].x`, the others directly (`chara_pose.c`).
- `x[i] = ({ s32 v = F(); v; });` works out the target's address before the inlined call, `x[i] = F();` after it (`Title_Draw`).
- `p->inner.array[i]` gives `addu`, then `addiu offset`; an array directly in the structure gives them the other way round (`ultimate_chara.c`).
- `f[1 + i]` becomes one offset; a field followed by an array of its own (`s32 floor; s32 next[2];`) keeps `4(reg)`.
- `base + 4` and `i * 4 + (offset - 4)` for two neighbouring arrays: they are one two-dimensional array (`UltimateRating_Step`).
- A screen position as `struct { s32 x, y, z, w; }` steps other pointers than an array of four (`FocusLine_DrawTris`).
- An address that is calculated twice: two pointers to the same place, the second used from the middle on (`Thrown_Init`), or the field read again (`ArcFx_Jump`).
- A pointer set to NULL and then set again (`Rope_PlaceModel`).
- `base + 8` in a register of its own, then the offsets 1792 and 1796 from it: an array `s32 [n][2]`; with a structure the second number gets `base + 12` (`HudBlast_Update`).
- Values on the stack are read again after a store through a pointer: the pointer is assigned twice, even if the second time is dead, and the compiler no longer knows where it points (`EdgeWall_Build`).
- Neighbouring arrays of a structure are separate, not one with two dimensions (`Small_GetReact100000`).
- An address made twice, `addu a0,base,idx; move v1,a0` or with its operands in both orders: the array is a member of a structure behind the pointer (`Lightning_Add`).

## Bits, bytes and 64-bit values

- Testing one bit: `return (x & 8) != 0;` gives `sra`/`andi 1`; `if (x & 8) return 1; return 0;` gives `andi 8`/`sltu` (`BattleResult_IsQuit`).
- A full `lw` where only a halfword is needed: the value went through an `s32` variable first (`BattleTime_Update`).
- A chain `a | b | c | d` of 64-bit parts comes out regrouped: build it with `|=`, one statement for each part (`Sprite_Write`, `Sprite_LoadTexture`).
- Packed 64-bit values with every part shifted and cast on its own (`(u64)r | ((u64)g << 8) | ...`) come out in the original order; ready-made constants for some parts do not.
- `li v0,255; subu` without `andi`: the byte value is kept in a `u32` (`HudCenter_Fight`).
- `li s5,-9; and` instead of `andi 0xF7`: the byte went through an `s32` variable (`Com_MeasurePathDist`).
- `andi 1; andi 0xFF`: a flag that went through a `u8` (cast or inline function).
- Both `andi` of `if ((x & 8) && !(x & 4))` in front of the first branch: `flags = x; has = flags & 4; flags &= 8; if (flags && !has)` (`Surface_BuildPalettes`).
- `andi 0x80; sltu` for a flag that ours takes with `sra; andi 1`: the test went through an inline function (`WaterDrop_Update`).
- `andi 0xF; dsll32; dsra32` for each of two fields of a register where ours shares the mask: an inline function takes the field out (`Tex_GetSize`).
- `sll` and `dsll` for the same field of a packed register value: the macro does not cast its argument, `((a) << 24)`, and the callers give different types (`WeatherPtcl_Move`).
- `dsll` and plain branches where ours makes `movn` chains of 32-bit values: the mask is a `u64` (`Shot_GetAttrMask`).
- `sltu $v0,$zero,x` for one bit of a flag word: `if (x & bit) return 1; return 0;`. With `return (x & bit) != 0;` the compiler shifts the bit down (`Shot_IsSlotFlag2000`).
- `flags & (1 << n)` in a `static inline` keeps `sllv` / `and`; written out it may become `srav` / `andi 1`. A mask that is used again in the same block is a local variable.
- Two `|=` in a row give other code than one with both bits.
- `if (x & 1) y; else if (x & 2) y;` keeps two tests. Joined with `||`, the compiler makes one mask of them (`ShotSweep_PostUpdate`).
- `flag = 0; if (x & bit) flag = 1;` keeps the test in a saved register across a call, `(x & bit) != 0` as an argument does not.
- `li v0,1024` / `or` instead of `ori`, or a last call that is no tail call though it could be one: the function works with or returns 64 bits (`ShotEvent_GetBits`, `ShotEvent_IsHeld`). With a 32-bit result: `isOn = 0; isOn |= F(x); return isOn;` (`LimbFx_HasGlow`).
- `ld` of a 32-bit field for a test of several bits: they are bit fields, tested with `||` (`Aura_GetFlameFlags`).
- Two `andi` of one word in front of both branches, the second test first: `x & a ? !(x & b) : 0` (`ShotBeams_UpdateRain`). With `&&` they become one mask.
- `if ((x & 1) && !(x & 2))` on a field becomes one 64-bit test (`ld; dsll; bne`). Separate `andi` tests come from nested `if`s; equal arms written out twice are merged again (`ShotRelay_PostUpdate`).
- `x >> 8` calculated anew in every branch where ours shares it: the code shifts a value up and down again each time, `(order << 8) >> 8` (`Emit_AddSprite`).
- Two `or` with constants that ours joins into one: the first is part of a variable's initial value, the second of the statement that stores it (`Emit_SetHead`).
- `x & (1 << n)` as `sllv` and `and` instead of `srav` and `andi`: a local `s32 bit = 1;`, shifted and used for the test and for setting (`ArcFx_SendTex`).
- `x & (1 << n)` tested at once becomes `(x >> n) & 1`; stored in a variable first, it stays a shift and an `and` (`Comet_SendTex`).
- `slt` instead of `sltu` against the number of entries of a table: the quotient of the two `sizeof` is cast to `s32` (`EftSets_Init`).
- `andi 1; andi 0xFFFF` on a flag test: an inline function that returns `u16` (`Swirl_HasFlag`).
- `lhu` from an `s32`: `(u16)pos[0]` (`pic_tex.c`).
- `lw; sll 24; sra 24; dsll32 24; dsra32 n`: an `s32` handed to an inline function that takes an `s8`, then widened to 64 bits (`ModelTri_GetPrim`).
- `daddu` with a constant like 0xF4343160: the constant is cast to `u64` (`eft_prim.c`).
- `ld` for testing a bit but `lw` for setting it: a union of `s32` and bit fields in a structure aligned to 8 or more (`CharaFlags` in `fighter_side.c`).
- `sllv` and `and` in front of a call: `s32 bit = 1 << n;` as a statement of its own before it.
- `li; xor; movn` or `xori v0,v0,0` where ours has a plain `xori`: the arm sets its bits in several statements `mask |= bit;` (`FighterTargetMove_GetNext`, `FighterIdle_GetNext`).
- Two `andi` of one word stay apart when each test has its own `continue`.
- Two halves joined with `daddu` instead of `or`: `lo + ((u64)hi << 32)` (`scene_model.c`).
- `x & (1 << n)` becomes `srav`, `andi 1`; with `s32 bit = 1 << n;` it stays `sllv`, `and`.
- The order in an `a | b | c` chain decides which known parts are joined, and with that the registers of the whole function.
- `u64 y = expr; y | K` uses the register again; `(u64)(expr) | K` takes a new one (`Ripple_DrawNet`).

## Calls, parameters and results

Order of arguments, prototypes, tail calls.

- `f(g(x) - 1)` and `v = g(x); f(v - 1)` load the other arguments of `f` in a different order (`Voice_FadeOut`).
- A register one higher than expected after a call: the called function returns a value, also where the caller ignores it (`BattlePhaseDemo_Update`; `ShotRay_SetNoHit` in `ShotScene_UpdateRay`).
- An unused `move v0,zero` on an early exit: the function returns `s32`, with `return 0;` there and no value at its end (`HudPortrait_Update`).
- An empty delay slot after a call whose arguments were set long before: the callee has one more parameter than its body uses (`HudState_Reset`).
- Arguments loaded in an odd order: a float parameter may stand between the integer ones (`Menu_DrawName`).
- A load in a delay slot whose register nobody reads: a further argument of the called function (`Menu_DrawButtons`).
- One scratch register off behind a call whose result is not used: declare the called function with its return value (`Struggle_AddFx`).
- Calls at the end that are `jal` although nothing follows: an earlier branch ends with its own `return` (`EffectHit_HitCharaMulti`).
- `jal` although the call is the last thing and its result is returned: one of the two functions returns a type smaller than `s32`. Yes/no functions often return `u8` (`Com_IsMotion`).
- `v0` and `v1` swapped around a library call: look for a missing prototype first; `ninja` warns about a pointer made from an integer (`Com_Term`).
- `nop` behind a `jal` whose argument register was set in front of an earlier branch: the original calls without the argument, through a declaration without prototype (`BtlScene_IsEffectHidden`).
- `jal` and a normal exit where ours ends in `j` (a tail call): the function has an early `return;` somewhere. Turn `if (a) { ... }` around into `if (!a) { return; }` (`EftHit_SetTaskFlag`, `EftHit_NotifyBlastTask`).
- `mul.s $f20; mov.s $f12,$f20` in front of a call, after a second `rand()`: both random numbers are taken into variables first, the calls that use them follow.
- `mov.s $f12` before `move $a2`: the float comes before that argument in the prototype.
- A callee that copies 16 or 64 bytes behind each of its pointer arguments onto its stack before it does anything: the parameters are structures passed by value (`EdgeWall_DrawTri`, `EdgeWall_DrawClipped`).
- Values read back from the stack instead of from their registers for a call: a conversion to `u32` among the arguments splits the block; the parameters after it in the prototype are read again (`SolarFlare_Draw`: the texture coordinates come before the scale).
- A tail call where the original has none: put the last call into `do { ... } while (0);` (`Thrown_Term`).
- Arguments are put into their registers in the order of the parameters, floats and integers mixed. Where a float is set between two integer registers shows its place in the parameter list; the called function's own saves (`mov.s`, `move`) confirm it.
- The loads for a call stand in another order than ours: the order of the prototype's parameters decides it, floats before or after the integers (`EftAim_TurnTo` in `ShotFall_Update`).
- `jal` at the end where ours jumps (`j`) to the last function: an early `return` in front of the last block (`ShotProp_UpdateModel`).
- Float arguments loaded before or after an integer one that needs a calculation: the order of the parameters in the prototype decides, floats and integers mixed (`KiDisc_Create`, `ShotHit_Create`).
- A caller that differs in a few instructions after the call: the callee returns something, though this caller ignores it (`FocusLines_AddFlash` in `ShotCine_Update`).
- Constants loaded into argument registers in another order than ours, everything else equal: the parameters have another order. Whole and float parameters are numbered apart, so the registers do not show it; try the floats in front of the whole ones (`BodySpark_Add`, `LightFx_Init`).
- A call at the very end that is a `jal` with the usual epilogue instead of a jump (`j`) had something behind it, for example `task = NULL;` on a parameter (`ShotHit_Update`).
- Saved float registers rotated over a whole function: an integer parameter stands between or behind the floats in the prototype (`StageFx_AddA`).
- A `rand()` whose result is not used is a random value that the original drops; the call has to stay (`stage_add.c`).
- Only the registers of a function's float arguments and one spill differ: the order of parameters in the prototype. Two files can match only with different orders (`StageFx_DrawSprite` in `stage_dust.c` and `stage_hit.c`).
- The return type in a prototype changes registers behind the call even if the result is not used: `void *memcpy` against `void memcpy` (`pic_anim.c`).
- Values kept in registers across a call to an empty function: the function is declared `__attribute__((const))` (`EftTex_CheckNum`; only this form matched).
- An integer argument prepared before the floats stands before them in the prototype.
- A call whose argument is not prepared: the function has no prototype there (`Fight_IsRingStage` in `fighter_hit.c`).
- Two calls that differ only in a constant stay apart: an inline getter with a local, `if`/`else` and one `return` (`GetOther` in `fighter_other.c`).
- The order of arguments at a call changes when their assignments stand as statements before it (`FighterShortDash_Update`).
- A sum whose result is not used keeps a last call from becoming a jump and changes the order (`Movie_Open`).
- `slti $v1` where the original has `slti $v0`, just behind a call: the called function has no prototype in ours, so its unused result keeps `$v0`. `-Wimplicit` lists such calls (`TeamSelect_Draw`).
- With ints and floats mixed, the order of the parameters in the prototype decides what lands in the delay slot (`Sim_Add`).
- Values are not read again behind the call of a small function in the same file that touches no memory: it is `static` (`StageObj_GetFade`).
- Values stay in registers over a call, and are only read again behind the path of `sqrtf`: the function is declared `__attribute__((const))` (0x28DBB8, used by `ColObb_VsObb`).
- `jal` and `b` at the end instead of a jump: the function is not `void` but has no `return` (`list.c`).
- A test register `$v1` instead of `$v0` behind a call: the called function had no prototype (`SceneIntro_Init`).
- Several `$v0` against `$v1` in one file: look for calls without a prototype first, with `gcc -Wimplicit` (`StorySelect_Control`).
- Commands that return `u8` and take `u32` have no `slti` between the cases 1, 0 and 2. An extra one means `case 0: break;` (`demo_cmd.c`).
- `1 << n` stays `sllv` with `and` when mask and word each have a variable; otherwise it becomes `srav` with `andi 1` (`StorySelect_Run`).
- `for (i = 0; i < 1; i++) f();` or `do { f(); } while (0);` around the last call prevents the jump `j`. In a long function, `f(); return;` gives `j`, the same call at the end of a chain of `if` gives `jal` and `b`: this shows where the original returns.
- An empty function (`jr ra`, `nop`) may stand unseen at the end of the one before it, and `fdiff.py` does not miss it; compare the size of `.text` (`tour_menu.c`).
- Ordinary calls with a shared end where ours jumps with `j`: declare the function `s32` without a `return` (`StageSelect_Control`).
- A last call stays `jal`: an early `return;` in front of the last `if` (`TourTable_DecideLast`). `return -1; end: return ret;` with `goto end` in `ItemFusion_FindResult`.
- A wrong return type in a prototype, `void` where the function returns `s32`, changes the order of the instructions in front of the call and the registers (`ModelTest_Load`, `Battle_CheckSwitchMember`: `TaskQueue_Add`; `StgCol_MoveFighter`: `StageObj_Break`). Compare every prototype of a function that resists with the definition.
- Values read from the stack stay in registers over a call of a small test function: it has `__attribute__((const))` (`Streak_IsOff`).
- `lw v0; bnez v0; move a1,v0`: an inline getter with its own test for NULL, called twice (`Blade_CopyColor`).

## Structures and the stack

Alignment, copies, frame size.

- A frame 16 bytes larger than the variables need: a local array of four words that nothing uses, or `s32 pos[4]` for a pair (`ScreenLine_Step`, `ScreenText_DrawFitColor`).
- Constants of a local initialised struct loaded after a call: the variable before it is initialised by that call in its own declaration (`BattleHud_Draw`).
- Structs copied with `ld`/`sd` instead of `ldl`/`ldr` hold something aligned to 8 or 16 bytes (`Sprite`).
- `move a1,zero` ahead of `move a0,...` before a `memset` that clears a vector inside a parameter, or only registers around it: the vector is a union (`VuPoint`, `param.pos.f`), not an array or a structure. The compiler then schedules the arguments differently (`Struggle_AddFx`, `TwinFx_AddRings`, `CharaBurst_AddRings`).
- A larger frame than the original, because the parameter structure of one block does not get the place of an earlier one: put another pair of braces around the block with the declaration (`{ { RingParam p; ... } }`), or around all of an `if` body's part that uses it. The compiler gives a place back only when the outer block ends (`KiBlast_Init`).
- A table on the stack is cleared with `memset` and then gets a few values, where ours copies it from read-only data: at least three quarters of the *written* values are zero. Write all four components of each row (`StgBreak_DrawFlat`).
- Constants of a settings struct stored in another order, or in other registers: its vectors are a `union { f32 f[4]; ... }` aligned to 16, not `f32[4]` (`Geyser_CreateSmoke`).
- Two spilled locals whose stack places are swapped: swap their declarations (`WeatherPtcl_Move`).
- One variable at function scope and one in each block give different stack offsets: compare the frame size first.
- `param = (T){ ... }` builds the value aside and copies it; an initialiser does not.
- A stack frame that is too small by the size of a known struct, with everything else matching: the original declares one that it does not use (`ShotTwin_AddRays`).
- Fields or `memset` arguments of a parameter struct set in another order, everything else equal: its vectors are `union { f32 f[4]; s64 d[2]; }` aligned to 16, not `VuVec` (`ShotOrbs_AddOrb`, `ShotRope_AddRope`, `ShotCine_UpdateFlashes`).
- `ldl` / `ldr` of a table on the stack: an initialised local array of `s32`; its piece of `.rodata` ends with the last entry, not at the next aligned address (`Rope_UpdateNodes`).
- Two structures of 16 bytes copied into neighbouring places with the addresses computed first are two `memcpy` calls; assignments compute them in another order (`Trail_SetTex`).
- Exchanged stack slots of values kept through a loop: calculate the index inside the inner loop (`BladeTrail_Draw`).
- A float stored in an unused element of a local that is passed by value is dropped together with the copy in front of it; written as `*(s32 *)&v[3] = 0` both stay (`pic_anim.c`).
- `VuPoint` or `VuVec` as the type of a member filled by a struct literal: the wrong one rotates the registers of the whole function (`vanish_fx.c`).
- `memset` of two bytes as a real call: the size is a variable (`fighter_move.c`).
- A copied structure whose registers are off by one from the source's address on: `memcpy` in place of the assignment, or the reverse. Both occur in one file (`CharaEdit_Init`, `CharaEdit_TakeNew`).
- A small array that lands in another slot than in the original: its size is wrong. A block's variables take the first free slot that they fit into (`digit[8]` in `CharaEdit_Draw`).
- Local arrays in separate blocks do not share their place, so a frame that is too large can mean one array used for two purposes: the text in the last loop of `TeamSelect_Draw` stands in the array of clips.
- Arrays in sibling blocks keep their places until the block around them ends; another pair of braces around a group gives them back (`Shop_Draw`).
- `sw zero` for a `u8 digit[4]`: `memset(digit, 0, 4)`; `= { 0 }` gives a real call.
- Variables of sibling blocks share their place on the stack only if each block is its own `{ }` inside the branch (`StageSound_Update10`).
- A constant array copied with `ld` needs `aligned(16)` in its type (`chara_glow.c`).
- `memset` in front of the stores of a compound literal: a member is left out; write each, also zeros (`OptionMenu_Draw`).
- In a large stack frame the places follow the order in which the source creates the values. The contents of the places side by side gave the order of the statements of `OldPassword_ReadBytes`.
- `memcpy` between two arrays of one structure uses one base register, an assignment two.
- Equal lists `{ ... }` of one type share one copy in `.rodata`; a type of its own in each function gives one each (`tex_file.c`).
- A local array takes the place of an earlier one only when the block around the earlier one has ended (`DuelMenu_Draw`, `TrainingMenu_Draw`).
- Values made of one variable, stored in an array in an unexpected order, with `v0` and `v1` exchanged: the array has an initialiser, `u32 key[4] = { a, a * 2, a * 3, a * 4 };`, not four assignments (`Password_MakeItem`).
- Two float registers exchanged after vectors with start values in braces, or start values of plain variables between the wrong `memset` calls: the vectors are `VuPoint`, not `VuVec` (`FocusLine_DrawClipped`, `Swirl_DrawBand`).
- `T v[n] = {...}` and a structure around the array store the first element at different places (`FilmTex_BuildStrips`).

## Order of instructions

Stores, loads and delay slots that stand elsewhere.

- Stores right after a call come out rotated: the last one in the source is often the first in the code (`Battle_SetSide`).
- Addresses that are calculated before a test although only the branch uses them: written after the test, the scheduler moves them up. With a pointer variable before the test the same instructions come in another order (`Jet_SendTex`; there also `((TexEntry *)tex)[idx]` for offset first).
- Start values of a long loop may be moved across several calls. Their order decides where each one lands: try every order in front of the first call (`Menu_DrawSkills`).
- `sb` to a field directly before a call, in `v0` where ours takes `v1`: `if` and `else` around the call before it set the same value (`HudCenter_Ready`).
- `obj->tex->flags & (1 << obj->idx)` with the two loads swapped: `s32 sent = obj->tex->flags;` declared in front of the mask (`LightTail_SendTex`, `Streak_SendTex`).
- Values loaded in front of the first branch although a later one needs them: locals set at the top (`StgGround_TestTri`).
- The last assignment lands in the delay slot of `jr`: the field stored last in the listing need not be the last one stored; also try the first listed one as the last statement (`Com_InitMove`).
- A plain load (`lw`) in the delay slot of the first branch: it comes from in front of the branch, never from behind it, because a load may fault. The source reads the value before the test (`StgBreak_FixModel`).
- Fields of a vector stored in the order 2, 3, 0, 1 through a pointer of its own (`addiu v0,a0,16`), or three loads in front of three stores: an inline function that sets the vector (`Break_SetVec`).
- Four equal floats stored in the order 0, 3, 1, 2: they are the members of an aligned vector struct, not of a plain array (`ShotVolley_SendCloud`).
- One statement moved across a call can settle the order of loads behind it: set the default before the call, not after it (`ShotGather_UpdateFx`).
- A run of stores of one constant in another order: the last statement is often moved to the front. Try the orders of the statements with a script (`ShotHandSlot_Init`, `ShotPiece_StartPiece`).
- Two pointers copied into other registers right before two stores, and a `nop` behind the final `jr`: locals set to `NULL` at the top get the values, and the stores stand in `do { } while (0)` (`EmitPart_Remove`).
- Stores of floats scheduled in another place although all else fits: move the statement whose value is computed from an argument (`delay * FRAMES`) between the byte stores; a grid over its position finds it (`DiscPuff_Add`).
- A pointer into a structure that is computed in the delay slot of the first branch was set above it: `start = &desc->start` among the declarations, not inside the `if` (`Swarm_UpdateSet`).
- A global set in the delay slot of `memset`: `D = alloc(); memset(D, ...)`, not `D = memset(alloc(), ...)` (`fighter.c`).
- `li` in the delay slot of the first branch: the variable gets its value in its declaration, although a call follows (`FighterAirCombo_Begin`).
- `do { } while (0)` around a block moves what stands in the delay slots.
- The four fields of a rectangle: `top`, `bottom = top + 64`, `left`, `right = left + 64` (`ItemList_Draw`, `TeamSelect_Draw`).
- The order in which the fields of a rectangle are set decides more than their stores: `top` before `left` gave the registers of a whole loop (`StorySelect_Draw`). Try all orders first; it is quick.
- Three `else if` arms with the whole code repeated in each let a later call's arguments move in front of the test.
- Loads that stand later than ours, behind stores to a local structure: the pointer came in as an integer parameter, so the compiler cannot rule out that they overlap (`ChargeFx_Init`).
- `li v0,1` stands early and is stored at once: the variable is set twice in the function, `on = 0` at the top and `on = 1` later (`ShotSweep_AddMark`, `ShotOrbit_AddBurst`).
- A constant that is loaded before a copy or a loop: it sits in a variable that is set at its declaration (`ArcFx_Init`, `CharaBurst_Start`, `StageFx_AddColorBurst`).
- Two neighbouring stores exchanged: `a = b = value` puts the store of `b` there (`Fighter_Restart`).
- `do { } while (0)` round some statements keeps the scheduler from moving others across them.
- Stores and loads of a structure stand later or earlier than ours: the scheduler empties its list of memory accesses after about 32. Each nested level of a braced initialiser (structure, union, array) counts as one and leaves no code (`ShotCine_Flash`). In `.sched`, look for the instruction that all later loads depend on.
- Two address registers swapped in a run of calls: split the float calculation in front of them into two statements (`x = a + b; x *= c;`, `Bolt_SetPoints`).

## Packets for the graphics chip

- Packets for the graphics chip are one flat struct of words filled by a compound literal (`include/sys/gs.h`, `BattleHud_SetDrawEnv`). Nested arrays or structs, or a condition moved out into a variable, give different code.
- Packets of register values: a `u64 *reg` and a shared `u64 value;` that is set before each store, both declared in a block of their own for each packet (`ScreenTex_DrawBack`, `ScreenPatch_Draw`). Coordinates: `(i * 32 + 0x700) << 4` and `0x7000 + (x << 4)` give different code.
- Two registers for one packet (`move $t4,$a3`), one of them the same for all packets of the function: one pointer variable for the whole function, and in each block the start of the packet of its own.
- `move $v0,$v1; addiu $v1,$v1,size` when a packet is allocated: `cur = (Packet *)gPacketCur; packet = cur++; gPacketCur = (u8 *)cur;`.
- The same register for all values of a packet (`li $t8; sd $t8` again and again) while the register numbers have their own: `value = ...; packet[4] = value;` with one variable for the function.
- `addiu $t0,$a3,0x10; ... sd 0($t0)` in a packet: the tag is written through a pointer declared together with the packet (`Water_DrawSprite`).
- Which constant of a loop gets the saved register depends on whether a packet's register number or its value is stored first (`Bolt_Draw`).
- Several packets in one function whose pointer stays in `$v0`: each has a variable of its own in its own block. One variable for all moves to another register (`Snow_Draw`).
- `move $v1,$v0; addiu $v0,$v0,0x40` for a new packet: a cursor variable is read, copied to the packet pointer, moved on and stored back (`ShotTimed_Draw`).
- All registers of a packet's fields shifted by one: another order of the first stores, `tex0` before `prim` (`particle.c`).
- A field that is loaded in front of all stores of a packet is assigned first, one loaded at the very end last (`Prim_DrawRect`).
- The order in which the fields are joined with `|` follows from the macro: `GS_RGBAQ(r, g, b, a, q)` with `q` last. The sizes of clamps and scissors come from variables, not from constants.
- A register with two values: `if (c) pkt[0] = tex | A; else pkt[0] = tex | B;`, then `pkt[1]` once; with `? :` the store comes too late (`stage_select.c`).

## Files, inline functions and data sections

Which file a function belongs to, and what the linked image shows.

- A floating-point constant in `.lit4` and the tables a file uses belong to it: split those sections in the yaml too (`battle_state.c`).
- A constant table that stands behind the initial values of a local array in the read-only data was declared `static` inside the function, after that array (`HudClock_Update`).
- Tables padded to 16 bytes in the read-only data: a new original file starts there (`hud_combo.c`).
- Data of a function that stays in assembly, between data of functions in C: give it as a named constant or an `__asm__` line in the `#else` arm (`HudFrame_SetFlames`).
- A function is `OK` in `fdiff.py`, but the image differs in it: a delay slot depends on whether a function before it is C or assembly. `INCLUDE_ASM` it until the other one matches (`Streak_Draw`).
- The image is shifted by 8 bytes behind new tables: let the next `data` piece begin right behind them, not at the next multiple of 16.
- `beqzl` where ours has `beqz` (or the reverse) and a call follows directly: the called function is in another file (or the reverse: earlier in the same file). Rename our definition to test it (`Com_IsHit`, `StgCol_TraceZone`).
- Hand-written vector-unit code (`src/sys/vu0.c`): a C function around one `__asm__ volatile`. Signs of it: `addi`, `beq $0,x`, `vnop`, `lui`/`dsll` pairs. The compiler makes the frame, the copy of the fifth argument, `sltiu` at the end. Our assembler adds a `nop` behind `cfc2`, `ctc2` and `mtc1` that the original's did not: put the block in `.set noreorder` with its own `nop`s and end it with `.align 2`, `.set reorder`. A `div.s` behind an `mtc1` without `nop`s belongs to the block as well. More than 10 operands (`+r` counts twice) do not work: give them as inputs.
- Functions at the end of a file that others call or contain: written as `__inline__` without `static`; the compiler puts them behind all others. Too large ones are called, the rest is copied in (`Surface_AddLitTri`).
- Three `lw` in front of the tests of an inline check: it takes the values (`s32 x, s32 y, s32 z`), not the pointer (`Spray_DrawSprite`).
- A kind of attack is one file: slot class and shot class in `.data`, the hit entry, the pictures, `Init`, `Term`, `Update` with a `switch` over six states, `PostUpdate`, `Reset`, `Draw`, then the slot's four functions. Start from the nearest finished file, for example `src/battle/shot_ball.c`; most functions differ only in offsets.
- A table of jumps is padded with zeros to 8 bytes; the padding belongs to the next piece of `.rodata`.
- Small initialised data stands in source order, strings where their function is compiled. A string in front of variables means the variables are declared below that function (`gFileState`).
- The address of a local array is kept in a saved register (`addiu s3,sp,16`) where ours computes it again at each use: the array belongs to the function itself, not to an inline function it calls (`LimbFx_TaskUpdate`).
- The same constant loaded again straight into `$f12` for every call, where ours shares a saved register: the call stands in a small inline function (`Aura_SetColor`).
- A bit test that jumps past the same test further down (`bnez` to behind it, `sll` of the next index in the delay slot): both use one inline helper with the index and the part as separate arguments, `1 << (line * 2 + end)` (`ShotNodes_Follow`).
- `lw; sll 24; sra 24` of an argument on the stack where ours has `lb`: a small inline function takes it as `s8` (`Emit_SetHead`).
- `beqzl` with the load of the next part in its slot, where ours has `beqz` with the load of `gPacketCur`: the result of the test was kept in a variable. `isOff = !Vu0Cur_ProjectPoints(...); if (isOff) { continue; }` instead of the call inside the `if` (`Arc_Draw`, `Corona_DrawStrips`, `Corona_DrawFlat`).
- A function that becomes C brings its constants along: its `.rodata` needs a line in the yaml. One that goes back to assembly leaves its literals there: end the file's `.lit4` before them.
- An address computed anew in every turn where ours moves it out of the loop: a macro, not an inline function (`REMOVE_TRACK` in `particle.c`).
- Inline functions that are not static are also emitted at the end of the file, in the order of their first declaration. `fdiff.py` does not see a wrong order, the image does (`Blade_SetVec`, `Blade_IsOff`).
- A `li.d` into a whole register is turned into a load from `.rodata` by `scripts/sony_as.py` (`NodeSwarm_Init`).
- A function that matches only when the function it calls is in another file: the compiler knows which registers a finished function of the same file leaves alone. A sign of a file border (`SwirlSet_SetOneView`).
- A file that matches as a whole and not after it is cut: a prototype stayed behind in the other part, and the function is now called undeclared (`Prim_DrawRectTurned`).
- Limiting and easing a variable matched only as macros on the variable, not as inline functions (`fighter_view.c`).
- `beqz` where the original has `beqzl`, one instruction only: the function that it calls stands earlier in the same file (`FighterView_Update` behind `FighterView_StepFlight` in `fighter_view.c`). The order of two arguments can differ for the same reason (`fighter_hit.c`).
- Jump tables are aligned to 16: zeros between two of them are no border of a file.
- `beqzl` where the original has `beqz`: the called function must stand in another file, the opposite of the case above (`FighterCombo_GetNext` in `fighter_act.c`).
- The order of an inline function's parameters gives the order of its products (`Fighter_LimitSpeedToOther`).
- A function under `INCLUDE_ASM` needs a prototype when C behind it calls it (`Fighter_Stop` in `fighter_steer.c`).
- `beqz` for `beqzl` in several functions of a block at once: the small helpers that they call stand in front of them in the same original file. That finds file borders: `fighter_blast.c` begins with the helpers at 0x230BB0.
- VU0 code by hand whose last instruction stands in the slot of `jr`: `.set reorder` a few instructions before the end of the `__asm__` (`Glow_SetPoint`).
