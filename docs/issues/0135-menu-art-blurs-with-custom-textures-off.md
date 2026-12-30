---
id: 0135
title: The single-screen menu's art blurs with custom textures off, and the game's page shows through
status: resolved
symptom: "with custom textures off the inventory's cells, counts and LB+ are smeared and the game's own item page is faintly visible behind them"
state_items: S012
tags: hud,menu,oot3d,mm3d
created: 2026-12-26
updated: 2026-12-30
---

# The single-screen menu's art blurs with custom textures off

Seen 2026-12-26 on Fedora (`scratch/runs/prompts-0132/p2.png`, bottom row), OoT3D, any device.

The menu's atlas in the game's own files is a small stand-in; the sharp one is its custom texture. With custom textures
off the stand-in shows: counts cannot be read, the panel lets the game's page through. The prompts had the same fault
and are now drawn into the game's files at a size of their own (plan 0132); the menu's atlas wants the same.

Reported 2026-12-30 for MM3D too (GitHub issue 7, French, a 4K window, with textures said to be on): the cells, caps and
prompts are the blurred stand-ins on a white panel.

Cause: the option "Texture pack" turned off the core's custom textures as a whole (`custom_textures`), and the menus' own
images are custom textures as well.

Fix (core 40c3c0596): the player's pack, and the images made from it, go under `pack/` in the game's textures folder, and the
option turns only those on and off (`custom_texture_pack`); the app's own images are always used. The setup's source is part of a
set's digest, so an older set is made again.

Seen on macOS, 2026-12-30, in both games, with their packs and without: v0.15.1 with the option off has the reported look; now
the Items tab is the same to the pixel with it on and off, through the options, F7 and from the start, and the world's textures
change. A v0.15.1 set with a pack was made again with all of the pack under `pack/`.

Not known: whether the option was off for the reporter, who says textures are on; their picture is also whiter than ours. With it on,
the same look comes only when `pack.json` in the game's textures folder names textures by another hash than the set was made with,
which was done by hand. A pack copied into that folder instead of being chosen in the app could do it.
