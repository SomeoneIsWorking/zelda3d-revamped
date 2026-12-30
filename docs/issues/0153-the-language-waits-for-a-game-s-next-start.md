---
id: 0153
title: The language and the stepped stairs wait for a game's next start
status: resolved
symptom: "the Language option says it takes effect from a game's next start, instead of at once"
state_items: []
tags: options,language
created: 2026-12-29
updated: 2026-12-30
---

# The language waits for a game's next start

Two options need one. Display, World, Stepped stairs swaps a folder of the game's files, which is opened at boot, and nothing in
the menu says so: play goes on with the old stairs. Its files could be swapped for the scenes loaded from then on, and the scene
Link is in loaded again as the Debug menu's warp does. The other is Options, System, Language: a game asks the system for its language as it boots, loads that
language's messages and layouts then, and the row says so ("from a game's next start", `app/src/options_menu.cpp`). Every option is
to take effect while the game runs, and no text is to ask for a restart.

## Cause

Both are read once, as a game boots: the system's language, with the messages and layouts it picks, and the folders laid over
the game's files. Nothing in either game loads them again.

## Fix

The app boots the game again by itself, out of sight, and goes on at the same place: docs/app.md "The same play over a boot".
One mechanism serves both options and both games, and no text asks for a restart. The row is now "Language" alone.

The first try brought child Link back as an adult: the title's own play state is an adult's, and its end writes that age into
the file just loaded. The patch now gives it the file's age (OoT3D `startSlot`, `patch/oot3d/debug_tools.cpp`).

Seen on Linux (`inputtest boot-options`, `boot-options-mm3d`, `language`, and one-off runs): both games back at the same
place in about two seconds, in the new language, with taller steps in the Spirit Temple and South Clock Town, the file on the
card unchanged; a grotto kept; Gohma's room and Majora's four boss rooms hold the change until Link has left (Gohma's seen
through to the boot after leaving). On the title it boots and speaks the new language. Not tried: a Master Quest file,
leaving a grotto after the boot, Windows, macOS, a phone.
