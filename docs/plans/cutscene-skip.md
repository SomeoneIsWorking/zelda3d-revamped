---
id: 0020
title: Press-Start cutscene skip (OoT3D and MM3D)
status: done
created: 2026-11-12
updated: 2026-12-15
---

# Press-Start cutscene skip (OoT3D and MM3D)

The user asked for a cutscene skip mod on Start; none exists, so we make one.

## What it does
During a skippable cutscene, Start ends it: the game lands in the state it would reach by watching
to the end (flags, items, time of day, entrance, music), with no other change.

## Design
- Our own MIT `code.ips`, written from scratch, linked with clang/lld (`armv6k`, `mpcore`) against
  the addresses of the code it runs on (vanilla for OoT3D, Project Restoration's v1.0 layout for
  MM3D). It rides on the set's baked `code.bin` (see `docs/mods.md`, "How Azahar
  2126.2 stacks mods"), so it never links GPL or third-party code.
- Each hook in `hooks.s` carries the original instruction in a matching `.expect.<name>` section;
  the installer refuses to install unless the baked code holds exactly that word at the hook.
  Our payload goes after the base payload in `.bss`, and the installer grows `.bss` in the base
  exheader to cover it.
- One press of Start ends the cutscene within the frame it is pressed: the player never sees the
  rest. Inside that frame the game's own `Play_Update` runs again, tick after tick and undrawn, until
  the script has ended, with the scene skip's steps between two ticks
  ([scene-skip.md](scene-skip.md)). Every command the script would have issued runs in order, every
  actor lives through its cues, and the game ends the cutscene itself. It sets no flags of its own.
  The user wants a skip, not a fast forward.
- Whole ticks, since 2026-12-22: the skip first stepped the interpreter alone, so the actors saw
  one tick of a whole scene. The Skull Kid stayed where a passed-over cue had him (issue 0071), and
  Link, whose cued walk is the distance left over the frames left, went a corridor's length in one
  tick and through its wall (issue 0072). The save context matched watching all the same.
  A tick is about a millisecond of the game's time, so the longest scenes hold the picture for a
  second or two.
- Text: a text command holds its end frame while the textbox is open. On a hold the skip closes
  the box once and the ticks go on until the game has finished closing it, for at most 60 a frame;
  closing again every tick stalls the cutscene. A choice is never closed: the skip
  waits there for the player, then closes the answer's own text. A choice box only reports itself
  once it has printed, so the skip reads the held text entry from the script: its type on OoT3D
  (`patch/oot3d/cutscene_script.hpp`), its alternate texts on MM3D, whose scripts mark a question
  only by what follows an answer (`patch/mm3d/cutscene_script.hpp`).
- The press: Start, or the D-pad's Up. In play the app's pad sends its Menu button (Start on an
  Xbox pad) as the item screen's button, OoT3D's D-pad Up (Tab on the keyboard), and the patch
  reports play to the app whenever no menu is up, which holds in every cutscene; so a pad's Start
  never reached the game as Start (bug reports 20261214-175641, -175712). Both skips take either
  (`kButtonsSkip`, `patch/oot3d/game.hpp`); Up does nothing in a cutscene or a held scene, and
  outside them it opens the item screen as before.
- Transitions: the skip refuses to start, and stops stepping, while a scene transition is requested.
- The latch a press sets is released on a scene transition and after 8 play ticks without a
  cutscene, so it cannot end a later scene (issue 0082).
- `patch/common/cutscene_skip.hpp` is the skip; each game's `cutscene_skip.cpp` supplies only its
  layout as a `Game` trait. The functions, globals and offsets it uses are generated from the game's
  decomp (`patch/<game>/symbols.toml`, `tools/z3dmods/symbols.py`); the RE behind them is in
  `decomp/oot3d/docs/cutscene.md` and `decomp/mm3d/docs/cutscene.md`.
- OoT3D: `patch/oot3d/` overrides the interpreter, which only `CutsceneHandler_RunScript` calls,
  and runs the game's from the override. Start counts in normal play, after the first second of the cutscene
  (the game's own title-demo minimum), with no transition pending.
- MM3D: `patch/mm3d/` replaces the interpreter at its three call sites (`Cutscene_BeginScript`,
  `CutsceneHandler_StartScript`, `CutsceneHandler_RunScript`). The title screen's demo is a
  play-state cutscene, so the skip requires `CommonData.setup` to be 0.

## Status
- OoT3D Kakariko intro (warp 0xDB from Link's house, misc stop at frame 255): Start at frame 57 ends
  it the same frame; the landing frame matches watching it to the end, and the save context differs
  only in `naviTimer` (+0x4C) and the counter at +0x15B4.
- OoT3D opening narration (File 1 copy, `poke:0x588EF8,f1ff warp:0xBB`: nextCutsceneIndex 0xFFF1
  into Link's house, as a new file does; script 0x0877CE84, end 4500): Start at frame 74, with the
  first box on screen, closes each box, runs the destination and lands in the nightmare cutscene
  in scene 81 with no text shown. Watched to the same point (scene 81, frame 459/460), the save
  context differs only in the counter at +0x15B4. Same on standalone Azahar in real time.
  From a file made in the same run (`oot-nf2`: File 2 named, "Save completed", A on the list's
  File 2, A on Start): the same script at frame 74 after 10 s, and Start lands in scene 81.
- MM3D's title needs no skip of ours (`mm-q-title`, `mm-q-title2`, `mm-q-title3`, 2026-11-14). From
  boot the game plays its intro (`v_l_mujyura.jdb`, Majora's Mask in the dark) and then, with no
  input, demo scenes of Clock Town (`v_l_clocktower.jdb` and others) without the logo. Start
  during either shows the title at once, the logo and "PRESS START" over the scene that is
  playing (frame 119 of the intro, frame 580 of the demo), and Start again opens file select.
  The game's own Start already ends the demo to the title cleanly, so the patch leaves it alone
  (`CommonData.setup` keeps our skip out of these play-state cutscenes).
- MM3D, new file from boot in the harness: Start on the title demo (frame 650) still opens file
  select and the demo is not skipped. Start at frame 119 of the opening narration (`legend.jdb`)
  closes each box and lands in the Lost Woods script `lw_meetstk.jdb` (scene 101), where watching
  it also leads. Start there at frame 296 ends it and the game runs on into `losthorse.jdb`.
- MM3D against a watched run (A pressed through the text, `waitscript`), compared at frame 100 of
  the next script: the narration and the woods cutscene each leave CommonData's `start`, `scene`
  and `SaveData` (0x1A90 bytes) byte-identical to watching, and the frames match.
- MM3D on standalone Azahar in real time (File 1 copied from a harness run into the player's save
  folder for the run, then removed): Start at frame 107 of the narration runs it to its end (780)
  and the transition within a second; Start in the woods at 118 goes straight to `losthorse.jdb`.
- OoT3D Deku Tree after Gohma (`poke:0x588EF8,f1ff warp:0xEE`, script end 4500): Start at frame
  60 runs to the choice at 499 and waits there; Yes or No (D-pad) lands in the next script in scene
  71 as watching does. At its frame 100 the save context differs from watching only in +0x15B4.
- MM3D milk run raid (`climia_raiders.jdb`, the game's one script that asks; reached from a new
  file with `poke:0x77643E,01 poke:0x776447,80` and day 2, 18:45 poked into the save, then
  `warp:0xCE20`): Start at frame 100 runs to "Do you understand?" at 662 and
  waits. Yes ends the cutscene at 750 in the arrow minigame; No closes Cremia's reply and asks
  again, as watching does after her explanation. At the cutscene's end the save differs from
  watching only where two watched runs differ too (+0x1380..0x1393 and +0x1A88).

- OoT3D Deku Tree's first speech (`Bg_Treemouth`'s script 0, decomp/oot3d `docs/cutscene.md`
  "Where scripts come from"; File 1 respawned into Kokiri Forest room 1, walked to the tree) and
  Inside the Deku Tree's first-visit pan (entrance 0x0000, the entrance cutscene table), 2026-12-15,
  harness on the Ally: Up, as the pad's Menu sends it, did nothing before (both report states:
  frame 224 held, the pan running on). After: Up in the speech's text (frame 224) ends it and the
  mouth's script in the same frame, eventChkInf[0] 0x1000 -> 0x1020 and Link free; Up at the pan's
  frame 120 ends it at its stop (247). Against watching (A through the text), each save context
  differs only in +0x4C and +0x15B4, Link stands in the same place and the item screen stays shut
  (`gHud.state` 2). Runs `ds-cmp`, `ds-pan-skip`, `ds-pan-watch`.

- MM3D, a pad's Start, 2026-12-15: in play the app sends a pad's Start to MM3D as Select (the Items
  screen, `app/src/pad_input.cpp` `kGames`), and the patch says it is in play during cutscenes, so
  the skip never saw Start from a pad. `patch/mm3d/game.hpp` `kButtonsSkip` is Start or Select, as
  OoT3D's is Start or Up. Harness on the Ally, new file from boot (`mm-select`): Select in the
  narration (`legend.jdb`) lands in `lw_meetstk.jdb`, Select there in `losthorse.jdb`, as Start does
  above, and the Items screen stays shut.

## Proof
On real cutscenes in each game, reached through a warp from a copy of the save: one run watches to
the end and one presses Start. Compare the save context (the flag arrays, scene, entrance, time) read
over Azahar's RPC after both land, and look at the frames.
