---
id: 0108
title: "Deku Link's bubble does not come from the mouse"
status: resolved
symptom: "MM3D: the left mouse button aims Deku Link's magic bubble but blows none"
state_items: S012
tags: mm3d,input,mouse
created: 2026-12-24
updated: 2026-12-24
---

# Deku Link's bubble does not come from the mouse

Reported 2026-12-24 on GitHub (issue 2; PC, keyboard and mouse, default keys, version not named): as Deku Link the
magic bubble does nothing at the Bombers' balloon, whatever the picture's options.

Reproduced 2026-12-24 (Fedora, `z3dmods inputtest bubble-mm3d`, Deku Link with a full meter in South Clock Town): the
left mouse button held brings up the aim and no bubble; the pad's X blows one up and sends it.

## Cause and fix
While the game aims an item, the app turns the left mouse button (and the pad's RT) from the sword button into the
one that fires: the slot pressed last. The bubble is aimed and blown with the sword button itself, so the moment the aim
came up the game saw the button let go, and a further press went to a slot, or nowhere when none had been pressed.
`PadInput` now keeps what took the item out, a slot or the sword button, and fires with that. The same held for Zora
Link's fins.

Seen in the window 2026-12-24 (Fedora, real mouse and pad): the bubble grows and goes with the left button, also after a
slot was pressed, and with X; Zora Link's fins are aimed and thrown (`fins-mm3d`); the bow and the Slingshot fire as
before (`fire-mm3d`, `fire`).

The bubble needs magic, which the Great Fairy of North Clock Town gives in the first three days; without it the
button does nothing in the original too.
