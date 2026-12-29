---
id: 0063
title: Setting a game up needs the player's own mod downloads
status: resolved
symptom: with an empty mods folder the setup refuses, naming the base mod that is missing
tags: setup,package,mods
created: 2026-12-17
updated: 2026-12-17
---

# Setting a game up needs the player's own mod downloads

GitHub issue 1 (zelda3d-revamped, 2026-12-17): the reporter did not want texture packs, turned
everything off, and the game would not set up without any mods; they asked for a one-click
setup.

Two things stopped it. The first run asked for a mods folder, and the setup refused any base
mod it could not find there. The menu textures were also built only on top of a texture pack:
install.py refused a set with a HUD and no pack.

Fix: the first run asks only for the dumps. A base mod missing from the mods folder is
downloaded from where its authors publish it (tools/z3dmods/mod_download.py, `base.download` in
sets/*.json; Project Restoration's `.7z` is read by tools/z3dmods/sevenzip.py). The texture pack
is optional: without one, hud.py draws the menu edits on the game's own textures. Records:
docs/plans/packed-app.md, slice 9. Input tests `setup-missing-mod`, `setup-different-mod`,
`first-run`.

Since: v0.8.5. No set has stood on a mod since 2026-12-29, so nothing is downloaded any more.
