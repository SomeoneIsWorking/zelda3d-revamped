---
id: 0045
title: Deku Tree vines are flat cards
status: open
symptom: the Deku Tree's climbable vine walls and hanging vines are painted on flat cards
state_items: S003
tags: vines,render
created: 2026-11-27
updated: 2026-12-08
---
# Deku Tree vines in the OoT3D pack

Reported 2026-11-27, Fedora, OoT3D with Henriko Magnifico 5.0a (1080p), after the chest fix:

> Okay, umm can you also check the vines inside deku tree?

## Checked

The game's textures were dumped inside the Deku Tree (entrance 0x0, `--no-textures --dump-textures`).
Each was paired with the pack's image by legacy hash and overlaid
(`z3dmods packcheck`, plus alpha overlays at the game's size). Shots were taken of the same frame
with the pack on and off.

- `ENVIRONMENT/tex1_256x256_8BC39A50612FF5DA_13_mip0.png`, the climbable vine wall. The pack's
  alpha silhouette lies on the game's: the strands, holes and bottom fringe sit on the same texels.
  The pack paints the strands thinner, with dark shading between them inside the same opaque area,
  and yellower, so in the game the wall reads as thin strands over more bark. That is the pack's
  style, not a layout error.
- The same texture's right column (x 180-256) holds small plant sprites, and the pack redrew them as
  different plants. Rows 0-37 of the game's ferns with cyan tips are empty in the pack, so any face
  sampling them shows nothing. The brown stalk and grass blades below became lavender and ivy, the
  leafy vine network became ferns, and the white flowers became grey sprigs. The positions match,
  except that the empty top rows have nothing in them at all.
- `ENVIRONMENT/tex1_256x256_D8AEAA8DA8F551D8_13_mip0.png`, the hanging moss and vines under the
  ledges. The alpha matches the game's to the texel. The pack fills the hanging stems with moss
  instead of drawing leafy stems with hooked ends.
- The slatted gate (`762EDC2ED8E718FB`) and the spider web (`BA78BEA733EEFE64`) are redrawn
  designs: rope bars on the gate and a different radial web.

## State

No layout error like the chest's was found in the vine textures. Still open: which faces sample the
sprite column's empty top rows, so whether any plant is missing in play.

## The user's memory of it

User, 2026-11-27 (Fedora), after the shots above looked fine:

> the screenshot looks fine, but misaligned segments were seen before, like the grass issue
> reported earlier; if that one is fixed, this may be fixed as well

So the vine defect is probably the same as `ground-texture-seams.md`: segments that don't line up
where the faces meet, rather than a texture drawn off the game's layout.

## 3D vines (2026-12-08)

The hanging stems under the ledges (`dg01_tuta_02`) are 3D since 2026-12-08: crossed ribbons
below the moss, the moss kept as a card (`docs/plans/3d-vegetation.md`, "Vines in the Deku Tree").
The climbing walls (`dg01_tuta_01*`) are still cards: tubes made from the alpha followed the web
between the holes, not the painted vines, and were taken out; the same plan section has the
evidence and what is next.

Rendered alone with the pack's art, the wall card's quads meet with their texture rows misaligned
(`scratch/lanes/vines/proof/climb-card-seams-offline.png`): likely the segments the user remembers.
Not fixed here.
