---
id: 0096
title: "A game can close the app as it starts"
status: resolved
symptom: "the app ends about a second after a game is picked; the log says: core stopped (status 11) Failed to load savestate"
state_items: S016, S017
tags: core,windows
created: 2026-12-22
updated: 2026-12-22
---

# A game can close the app as it starts

Found 2026-12-22 in v0.9.0's Windows package under Wine, by the play test: OoT3D's setup ended well, the game
booted, and the app ended 1.1 s later with `core stopped (status 11) Failed to load savestate`. Nothing had asked
for a savestate.

A second start of the same package, the set in place, ran OoT3D at full speed to its file menu; going back to the
picker ended the app the same way. v0.9.0's notes say so, with starting it again as the way round.

Cause: the core's `Core::System` left its pending signal (`current_signal`, `signal_param`) without a first value,
with the title id, the window pointers and `debug_next_process`. The emulator's own instance is static, so zeroed.
The app makes one of its own for each game, on the heap in v0.9.0 and on the stack since the picker was redone, and
there the signal is what the memory held before: `Load` on that run. The core then looks for a savestate that does
not exist and stops. It is not Windows's alone: any system can start a game over such memory.

Fix: core `6f4890e81` gives each a first value; the app is pinned to `cba26bc26`, which holds it.

Shown 2026-12-22: the Windows package built on `6f4890e81` ran under Wine as a user named Łukasz, set up both games
and started each in the same run, and in a second run played OoT3D to Link's house, went back to the picker and
played MM3D to the lost woods. On Linux with `cba26bc26`, `inputtest stage`,
`setup`, `slots` and `slots-mm3d` pass, the last two in play in each game.
