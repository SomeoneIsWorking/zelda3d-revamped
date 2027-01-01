---
id: 0199
title: No setup step
status: planned
created: 2027-01-02
---

# No setup step

The user, 2027-01-02: there should be no preparation step, aside from such things as shader compiles or some ahead-of-time compile. Instead of
patching the HUD, the app has its own draw code.

The player picks the dump and the game starts. An update of the app prepares nothing again. This goes further than
[setup-in-app.md](setup-in-app.md), which moved the setup into the app, and than [overrides-not-patches.md](overrides-not-patches.md).

## What the setup makes today (v0.21.0), and what takes its place

| Made by the setup | Size, MM3D / OoT3D | In its place |
|---|---|---|
| The game's code with ours over it (`code.bin`, `code.ips`, `exheader.bin`) | 6 / 5 MB | The port's own logic, reached through the core (below) |
| Pictures for the HUD (`z3d-hud-icons`, 220 / 224 files). The app draws the HUD itself already | 11 / 10 MB | Decoded from the dump as the HUD first needs them |
| The game's menu sheets, layouts, prompts and text with our changes painted in (`menu`, `layout`, `prompts`, `message`) | in `romfs`, 68 / 87 MB with the rooms | Drawn by the app, as the ocarina's screen is (0189); the edited sheets go |
| Rooms with stairs, joined ground and Clock Town's sections, and six sets of stairs by size and kind | about 80 / 115 MB for the six | Made from the dump's room as it loads, if that is fast enough (the user: "yes, maybe") |
| Lawn, ivy and vines | in `romfs` | The same, as the room loads |

## The port's own logic
The user, 2027-01-02: overrides work as overrides and it just works as its own game; the port has its own logic forks. That does not mean that the
port may not touch the game's memory: our code reads and writes the game's state freely. It is not a full rewrite of the games either: what we do
not change stays the original.

- Where the port differs, it has its own version of that logic, whole: it decides what happens, and the original's version does not run first to be
  corrected afterwards.
- The bad case is the game doing something other than what we want, and ours correcting it after. Running the original as well is no fault when ours
  only adds to it (the Start skip before a cutscene's step). On 2027-01-02 `hooks.s` has 81 places in OoT3D with 60 ways back into the original,
  and 86 with 74 in MM3D; how many are the bad case is not known.
- Known to be the bad case: the action button's word (0198: ours is written over the game's, and taken out again before the game looks), and
  OoT3D's pause screens (the game lays them out, then `QuadBatch_SetRects` moves the pieces).
- The core keeps a table: the address of a game's function, and ours. When the game calls that function, the core runs ours. This is only how
  a fork is reached; it makes an edited copy of the game's code needless, and with it that part of the setup.
- Our functions stay the C++ they are, built for the console's processor and loaded into a place of their own, so what is written moves over as it
  is. Calling the game's own version goes around the table, in place of today's trampoline.
- To find out first: how the core's recompiler takes such a table without slowing other calls, and what the saved states and a resumed game need.

## Rules
- A thing that is too slow to make as it is needed may be made ahead and kept, as shaders are: out of sight, one piece at a time, and made again
  by itself when it is missing or old. It never holds up the start.
- Each piece that moves deletes its part of the setup in the same change.
- What the player sees stays the same unless the change is meant to be seen.

## Order
Planned only, for now (the user, 2027-01-02).

- [ ] Measure: how long each step of the setup takes, on the PC and on a phone, and each room's models by themselves.
- [ ] Sort every place in both `hooks.s` into: ours alone, ours added to the original, the original corrected by ours. List the last kind here.
- [ ] The corrected ones become logic of our own, the action button's word and OoT3D's pause screens first.
- [ ] The overrides in the core. An update that changes only our code then prepares nothing.
- [ ] The HUD's pictures as they are needed.
- [ ] The menus, prompts and text drawn by the app, one screen at a time.
- [ ] Rooms and plants as they load. First find out if the slowest room is ready within an area change; else it is made ahead.
- [ ] The setup's screen goes; choosing the folder stays.
