---
id: 0156
title: Ocarina's minimap stands on a pale square with the texture pack on
status: resolved
symptom: in a dungeon with the texture pack on the minimap's box is a pale grey translucent square and the map in it can hardly be seen
state_items: S012
tags: [hud, oot3d, textures]
created: 2026-12-30
updated: 2026-12-31
---

# Ocarina's minimap stands on a pale square with the texture pack on

Seen on macOS, 2026-12-30, in the Deku Tree with Henriko's pack; v0.15.1 has it too. With the pack off the box is dark and the
map clear.

A dungeon room's minimap is one texture, plate and outline (`menu/map/<dungeon>/<dungeon>_i/`). The pack replaces 44 of the rooms'
239: 20 as the game has them, light on a dark plate, and 24 pale on a pale plate (164 of 255 where the game has 0). The game's own have
a fault too, seen once they are drawn larger than on the 3DS: their clear texels are white, and filtering draws that as a thin
line round the plate.

The setup now writes every room's map anew (`app/setup/imaging/room_maps.cpp`), each clear texel in the colour of the plate beside it. The
pack's images are found by the game's own texels, so all rooms show the one style; the 20 good sharper ones are given up for that.

Seen 2026-12-31 in the Deku Tree with the pack on (`z3dmods inputtest fire`): a dark plate, no line, the outline clear. The other dungeons'
rooms were compared as files, not in play.
