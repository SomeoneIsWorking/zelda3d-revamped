---
id: 0027
title: Pad features: right-stick free camera (OoT3D and MM3D)
status: in-progress
created: 2026-11-13
updated: 2026-12-29
---

# Pad features: right-stick free camera (OoT3D and MM3D)

The user asked for a right-stick free camera, chord buttons for item uses (on top of Y and B),
Xbox glyphs, and whatever else fits. Glyphs: [xbox-glyphs.md](xbox-glyphs.md). Each feature is our own
code in the MIT patch, with a toggle in the per-game options menu, on by default.

The app feeds the host's right stick to the 3DS C-stick and the triggers to ZL/ZR
(`app/src/pad_input.cpp`), so both features read the New 3DS inputs in the guest.

## Free camera
- OoT3D never reads the C-stick. The patch reads it from the `ir:rst` service's shared memory with
  its own client (`patch/common/ctr.hpp`, `cstick.hpp`, written from 3dbrew's ABI tables).
- The orbit is ours: yaw and pitch from the stick around the game's own look-at point, the radius
  the game's, the eye pulled in front of collision at once and let out again gradually. The
  game's camera still runs first, so its look-at point, quake and setting changes stay.
- It holds only while the game runs Link's follow camera (`Camera_Normal1`, `Camera_Jump1` in
  a jump, or `Camera_Unique1` hanging from or pulling up onto a ledge, as Link does stepping back
  onto Kokiri Forest's fences), read from the game's own settings table: Z-targeting, first person
  and aimed items, talking, climbing, the horse, crawlspaces, cutscenes, scene changes and fixed
  or scripted camera settings hand the view back. L recenters behind Link because Z-targeting does.
  Options: on/off, invert X, invert Y (`patch/oot3d/options.toml`); a Master Quest file's mirrored
  world turns the stick's x around.
- Hooks: `Camera_Update` is overridden; the game's runs first, and for the active camera the
  orbit follows, stepping in `Play_Update`'s call and only placed again in `Gameplay_Draw`'s repeat
  (`play_update.cpp` says which). The One Screen ships an orbit camera of its own on a hook after `Play_Update`; our patch
  takes that hook back so only one camera places the eye (docs/mods.md).
- The OoT3D Randomizer's free camera (no licence for its own code), Ocarina ReFramed (GPL-3.0) and
  Roberto-Nessy's Free Cam (no licence) are evidence only. RE: decomp/oot3d `docs/camera.md`.
- MM3D already turns the camera with the C-stick on New 3DS; the patch adds the invert options
  and the recenter button there only if the game's own does not cover them.

### Status (MM3D, 2026-11-14)
The game's own C-stick camera works in the app (`mm-cstick`, South Clock Town: right turns the
view, up and down tilt it) and L recenters as on the console. Invert X and Y are app options that
turn the stick around before the game reads it (`patch/mm3d/options.toml`, `pad`; `mm-cstick-inv`:
both on, the same stick input turns and tilts the other way). No patch code.

### Status (OoT3D, 2026-11-14)
Built (`patch/oot3d/free_camera.cpp`). Seen on the harness, File 1 as a child:
- Kokiri Forest (`warp:0xEE`, runs `oot-fc6`, `oot-fc8`): the stick turns the view around Link to
  his front, tilts it up to 28 degrees from below and down to 67 from above, and keeps its angle
  while he walks and while he falls; the radius stays the game's (136.7).
- Hand-back on the same frame: L held (the view goes behind Link with the targeting bars), first
  person (D-pad Left), talking. The Market (`warp:0xB1`, a fixed setting) and the Deku Tree's
  opening cutscene (`warp:0x0`) do not react to the stick.
- Dodongo's Cavern's entrance corridor (`warp:0x4`): turning the view through the side walls
  keeps the eye inside the corridor.
- Options poked into the block: invert X and invert Y turn the other way, off leaves the game's
  camera alone.
- 2026-12-14, a report from Fedora: the picture tilted on the Deku Tree lobby's ledge. The view
  kept the game's up vector, which Camera_Update makes for its own eye-to-at direction
  (`Camera_CalcUpFromPitchYawRoll`); once the orbit looked from elsewhere at a steep pitch, that up
  rolled the picture. `place` now makes the up for the orbit's direction and carries over only the
  game's roll (a quake's). Harness on the Ally, the same ledge, the stick turning and tilting the
  view through eight stops (`scratch/runs/slant-old`, `slant-new`): the view's roll measured from
  `View.eye`, `View.lookAt` and `View.up` was up to 3.4 degrees before and 0.00 after.
- Not seen in a run: the horse and a crawlspace (their settings run other camera functions in
  the game's table, so the orbit cannot hold there), a Master Quest file, and the options menu.

## Target switch on the right stick
- Asked for on 2026-12-17: while Z-targeting holds an actor, the right stick should switch targets.
- OoT3D (patch/oot3d/target_switch.cpp, decomp/oot3d docs/player.md "Z-targeting"): a flick of
  the C-stick left or right, past about 90 of its 156 and more across than up or down, picks the
  targetable actor nearest the held one on that side of the screen. It uses the game's tests
  (targetable flag, `sTargetRanges` by targetMode, on screen, line of sight). The pick goes into
  `TargetContext.nextTargetActor` and L into that tick's pressed word, so `Player_UpdateCommon`
  switches with its own lock sound, Navi and camera. The next flick needs the stick back near
  its middle. The free camera hands the stick back while Z-targeting, so the stick does nothing
  else then.
- Runs ts1 (Switch targeting) and ts2 (Hold, `SaveContext.zTargetingSetting` 1): in Kokiri
  Forest, with a second Kokiri placed beside the one held, right takes the second and left the
  first back. In Hold, letting go of L still lets go.
- MM3D: not yet (its decomp is being worked on by another session).
- Not seen in a run: Master Quest, whose picture is mirrored; the pick goes by the projected x.

## Chord item buttons
Replaced by our own item slots, where LB with A, B, X and Y are slots 8 to 11
([pc-controls-hud.md](pc-controls-hud.md)); `chord_items.cpp` is gone from both patches.

## Gyro aim, mouse and controller apart
Asked for (2026-11-25): gyro aim as an option toggled separately for the mouse and the controller.
- The controller's: built 2026-12-29 (`app/src/gyro_aim.*`, `gyro_turn.*`; docs/app.md, "Gyro aim"), with the phone's own
  on Android: "Gyro aiming", its sensitivity and an invert, in both games. RecompLauncher report 233391, GitHub 6.
- The mouse's own switch: not built. The mouse turns the look always, as before.
- The game's own Motion Controls stays held on in MM3D (`patch/mm3d/common_options.cpp`); in OoT3D the look follows
  neither the mouse nor the gyroscope while the player has it off.
- To be confirmed by hand: a real DualSense, DualShock 4, Switch Pro pad or Steam Deck (axes, a real sensor's noise against
  the 0.5 degrees a second of a still hand), a phone each way round, and Android's sensor rate (SDL asks
  for 60 a second, which may show as an uneven turn).

## When
After the title picker; free camera first (OoT3D), then the chord buttons, then the glyphs.
