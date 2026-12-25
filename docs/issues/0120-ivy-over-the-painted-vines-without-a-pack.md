---
id: 120
title: "Without a texture pack the painted vines show behind the ivy"
status: resolved
symptom: "The game's brown vines show between the ivy's leaves when no texture pack is installed"
state_items: []
tags: oot3d,vegetation,setup
created: 2026-12-25
updated: 2026-12-25
---

# Without a texture pack the painted vines show behind the ivy

Reported 2026-12-25 from the Mac (f93e5e0, OoT3D), where no texture pack is installed. The ivy is part of the app and must not
depend on one.

## Cause

The painted vines are hidden by images of the climbable cards that the core loads in place of the game's
(docs/plans/3d-vegetation.md, "The card under the ivy"). The setup made them only when it had found a pack
(`app/setup/install/set_rooms.cpp`), and skipped an opaque patch the pack had no painting of. The images are cleared copies of the
game's own textures; of the pack they need only how it names them.

## Fix

`hiddenCards` takes the pack as one that may be missing: the images are named by their pixels then, as the menus' are, and the
game's own painting stands in where the pack has none. The set must be made again, which an update of the app does by itself.

The Display option "Texture pack: Off" turns off every image the core loads, these among them, so the vines still show with it.

## Seen

2026-12-25, harness, the two walls of the Deku Tree's first room without a pack: brown vines between the leaves before, none after.
