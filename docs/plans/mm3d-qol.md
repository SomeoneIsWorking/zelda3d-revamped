---
id: 0022
title: MM3D QoL in our patch: Quick Text and optional autosave
status: done
created: 2026-11-14
updated: 2026-12-25
---

# MM3D QoL in our patch: Quick Text and optional autosave

The same two switches OoT3D has ([oot3d-qol.md](oot3d-qol.md)), written for Majora's Mask 3D's
own code, in the same MIT `code.ips` as its cutscene skip. Each has a row in the game's options
(`patch/mm3d/options.toml`): Quick Text on, autosave off by default.

## Quick Text
Built (`patch/mm3d/quick_text.cpp`). MM3D compiles a message into elements and a printer
reveals them (decomp/mm3d `docs/message.md`), so the shape is not OoT3D's layout hook and the
two share no code. Before every update in which the printer is printing, the patch calls the
printer's own instant-on method (what control code 0x27 does, and what the game does itself
for a message flagged to print at once, such as the owl statue's question). The rest of the box
then prints in that update. Delay codes still pause, and a box still waits for A.

Seen 2026-11-14, the carpenter in South Clock Town on the same frame after A: with
`--option quick_text=0` the box holds "Hey" (`mm-qt-off`), with the option on both lines
(`mm-qt-on`). With the guard's three-box message in the carpenter's entry (`mm-qt-box`): each
box is whole when it opens, the swamp in green, and the third shows "..." for half a second
before "A sword?", as its delay code asks.

## Autosave
Built (`patch/mm3d/autosave.cpp`, option "Autosave after each scene change", off by default).
When a scene change that began in play has finished (no cutscene, scene change or text box, the
HUD up), the patch saves as an owl statue does: `Play_SaveAtStatue(play, entrance)` with the
scene's own entrance (`CommonData.entrance`, its layer bits cleared as a statue's are), then
`SaveFile_StartWrite` on the play state's writer. The writer is polled with
`SaveFile_UpdateWrite` every update until it is idle, which frees the write's job, and no save
starts while one is being written (decomp/mm3d `docs/save.md`).

Which save: MM3D writes one file per slot, and its load reads `statueSave` from it.
- A statue save (`statueSave` 1) resumes the cycle where it was: the entrance and the clock as
  saved, the cycle's progress kept. MM3D's load does not delete it, so unlike the N64 game's owl
  save it is permanent: it loads again after every reset.
- The Song of Time's save (`statueSave` 0) is the cycle's: its load starts the cycle over at the
  dawn of the first day in South Clock Town. Made in the middle of a cycle it would keep that
  cycle's items and flags at the first dawn, a state the game never makes.
So autosave makes the statue save. Not during the final hours (from midnight of the third day):
a file saved there could leave no time to play the Song of Time before the moon falls, and the
clock tower's roof and the moon are entered from there.

Seen 2026-11-14:
- Off against on (`mm-q-as1`, a new file at South Clock Town's owl statue): with the option off
  a scene change writes nothing (save count 2); with it on, West and East Clock Town, the Laundry
  Pool and Termina Field each write the file once (count 3 to 6). The file on the card holds
  `statueSave` 1 and the entrance 0x5400; the writer is idle with no job after each.
- Many scene changes (`mm-q-as3`): 25 warps around Clock Town write 25 times (count 2 to 27),
  then Termina Field, then Link walked back through the gate into West Clock Town: a write each
  (29). The writer's job is freed after every write; the game plays on.
- The final hours (`mm-q-as5`, day and time poked): on the third day at 7:40 a scene change
  writes the file (count 3); at 1:30 that night the next writes nothing and the file keeps the
  daytime save.
- Reload in the window (`z3dmods inputtest autosave-mm3d`): a file given six hearts and saved by
  autosave on entering Termina Field boots from File 1 into Termina Field at the gate, with six
  hearts and the saved clock (6:29).

## The features the base mod brought
All of them stay when the set moves to the game's own code (decided 2026-12-25): what was on in the mod
is on, what was an option is one with the same default. The list is from the mod's site, README and
release notes and from its behaviour, not from its source. Each is an override at a game function's
entry, unless the table says the game does it. They are in the switch, not in the present set
([mm3d-single-screen.md](mm3d-single-screen.md), "The game's own code as the base").

| Feature | Our override | State |
|---|---|---|
| **Forms** | | |
| Zora swims fast with A, no magic | `zora_swim.cpp` | done and seen; measured |
| A key changes between fast and slow swimming; ZR held swims slowly | `zora_swim.cpp`, `pad_commands.cpp` (ZL) | done and seen; the action changes with each |
| Zora comes up when A says "Surface" | the game's own action | the game's own; not watched |
| Deku keeps more speed over hops | `deku_hops.cpp` | done and seen; 5.60 to 3.21 over five hops, 5.60 to 3.00 without |
| Transformations on the D-pad | `slot_items.cpp`: any mask in any of our eight slots | done and seen; the fixed Left, Up, Down, ZR+Up are not kept, see below |
| Goron rolls as in the N64 game (A let go ends it), beside the new way | `goron_roll.cpp` | done and seen |
| **Time and saving** | | |
| Notebook news at once | `notebook.cpp` | done and seen; 0.4 to 0.8 s where 3 s passed |
| "Do you want to save?" after the Song of Time | `autosave.cpp`, option "Save after the Song of Time": Ask (as in the mod), Always, Never | done and seen; Yes saves |
| That save starts with "Dawn of the First Day" | `autosave.cpp` | done and seen |
| Inverted Song of Time at a third of the speed | `slow_time.cpp` | done and seen; 180 units where 540 passed |
| Owl statues opened by the sword | `n64_rules.cpp` | done and seen |
| **Bosses** | | |
| No eyeballs on Odolwa, Goht and Gyorg | `boss_changes.cpp` | done and seen; Odolwa with and without; Goht and Gyorg have the same override, not compared |
| Odolwa: rebalanced, no endless guard | `boss_changes.cpp` | done, not seen |
| Goht and Gyorg: rebalanced | `boss_changes.cpp` | done, not seen |
| Twinmold: fewer rounds, Red keeps the hits counted when it burrows | `boss_changes.cpp` | done, not seen |
| Softlock in Twinmold's intro | `boss_waits.cpp` | done, not seen; rare; cannot be brought about at will |
| Softlocks in Gyorg's first (one) and second phase (two) | `boss_waits.cpp` | done, not seen; the same |
| **Ice arrows** | | |
| Ice floes on any water | `n64_rules.cpp` | done, not seen |
| No sparkles where a floe can be made | `n64_rules.cpp` | done, not seen |
| **Buttons** | | |
| Select: Items; ZR+Start: Gear; ZR+Select: Map; ZR+A: Ocarina; Start: Notebook | `pad_commands.cpp` | done and seen |
| ZR+X, ZR+Y: the items on I and II | `pad_commands.cpp`, `slot_items.cpp` | done and seen; ZR+X; ZR+Y goes the same way |
| Start or Select between "Play your instrument" and the song list | `pad_commands.cpp`, `ocarina_screen.cpp` | done and seen |
| ZL goes through the arrows with the bow out | `arrows.cpp` | done and seen; all four, no magic taken before an arrow is nocked |
| ZL also leaves the Pictograph Box | ZL is View and back | done, not seen |
| Notebook: X or Y between the schedule and the events; Select opens the map | `notebook_menu.cpp`, `notebook_screen.cpp`, `pause_menu.cpp` | done, not seen |
| An item put on a button with one press | `item_menu.cpp` | done and seen; every slot, one press |
| Faster aiming (an extra download of the mod, not in the normal one) | none here: the app turns the look from the sticks (`app/src/stick_aim.cpp`), up to 120 degrees a second where the game has about 72, so it is faster already | done, for every player |
| **Less repeated and less told** | | |
| Elegy and Soaring are played back once a session | `song_replays.cpp` | done and seen; in town |
| Elegy statue faster, and it does not push Link off a switch | `elegy_statue.cpp` | done, not seen; the statue was watched in Ikana Canyon; a switch was not |
| Stone Tower's blocks: 40 units a tick both ways | `n64_rules.cpp` | done, not seen; the mod's exact speed is not known |
| Free camera while targeting, talking and playing the ocarina | `mouse_camera.cpp` | done and seen; targeting and the ocarina; talking not |
| L leaves the free camera while Zora swims or Goron rolls | `mouse_camera.cpp` | done, not seen |
| Platforms of the Deku Palace and Woodfall always move | `n64_rules.cpp` | done, not seen |
| Captain Keeta at the N64 game's speed | `n64_rules.cpp` | done, not seen |
| Leaving the Swordsman's School during a training | `n64_rules.cpp` | done and seen |
| The Bombers do not run up to Link | `interruptions.cpp` | done, not seen |
| The Sheikah stone is quiet in scenes | `interruptions.cpp` | done, not seen |
| **Fixes** | | |
| Heart container fanfare with the fourth piece | `n64_rules.cpp` | done, not seen |
| A sound before the title screen | `sound.cpp` | done, not seen; tells that the patch runs |
| The console's sound setting is kept | `sound.cpp` | done, not seen |
| Infinite Sword Glitch | `sword_glitch.cpp` | done, not seen |
| Mask Storage, Ocarina Dive | the game's own; our slots press its buttons | the game's own; not watched |
| Softlock: an owl statue hit right after the ocarina | `n64_rules.cpp`: the statue opens only in plain play, not while a song ends | done, not seen |
| Goron transformation while Mystery or Moldy Milk is carried | the game's own rule for its buttons, which our slots press | the game's own; not watched |
| Crash with ZR held in a scene change; arrows and L-targeting; Soaring softlock; credits crash; notebook softlock; missing HD HUD textures | - | not needed; faults of the mod's own code |

Two of the mod's buttons clash with ours:
- The D-pad's four transformations and the Ocarina on its Right. The D-pad is four of our item slots,
  and those hold the masks or the Ocarina if the player puts them there; Down holds the Ocarina at first.
- D-pad Up and Down for the Zora's swimming, for the same reason. ZL does it.
