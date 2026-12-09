---
id: 0045
title: Deku Tree vines are flat cards
status: fixed
symptom: the Deku Tree's climbable vine walls and hanging vines are painted on flat cards
state_items: S003
tags: vines,render
created: 2026-11-27
updated: 2026-12-09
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

The climbing walls (`dg01_tuta_01*`) are the player's choice since 2026-12-08 (the options menu's
"Climbing vines": the card with its joins fixed, the relief, the designed bark vines, or ivy grown
over the card), in relief by default: the card's painting, its
joins fixed, inflated by a round profile of its distance to its edge and drawn by the host GPU
over the card in the card's own texture and colour, shaded from a normal map of the relief, the
tree's wall showing through the gaps (`docs/plans/3d-vegetation.md`, "The climbing walls in
relief"). Proof at room 0's wall, scene 0 (`scratch/lanes/vines/proof/relief-*`). Collision is the
card's, untouched. The designed bark vines before it (`woven-*`) are the "Custom" choice. The first
relief (4 units high at most) did not read as 3D in the videos; it stands about a vine's width off
the wall now, with darker undersides and feet and a blended shadow
(`scratch/lanes/vines/proof/relief2-*`).

The hanging stems under the ledges (`dg01_tuta_02`) were first tried as crossed ribbons baked into
the rooms, which read in play as the same flat stems, only dimmer, and were not taken. Since
2026-12-09 the moss card is cut where its stems begin and the stems hang in 3D in every style, drawn
by the host GPU as the ivy's stem steps and leaves and swinging in the lawn's wind
(`docs/plans/3d-vegetation.md`, "Every climbable vine wall, and the Deku Tree's hanging stems";
proof `scratch/lanes/vines2/proof/`). The same styles now cover every climbable vine wall OoT3D
has.

## The misaligned segments: the pack's art (2026-12-08)

The user confirmed (2026-12-08) that the row where the climbing wall card's pieces meet, as in
`scratch/lanes/vines/proof/climb-card-seams-offline.png`, is the "misaligned segments" they saw.

The card's own UVs jump at its piece edges by design: room 0's wall card (mesh 9, 337 triangles)
has 74 shared edges whose two sides take different texels, a quarter of the texture across
(u 0.25 beside 0.5) or half of it up (v 0.25 beside 0.75). The game's 256-texel art is painted to
join at exactly those rows and columns: texture row 64 continues into row 191 and row 192 into
row 63 as closely as two neighbouring rows do (2 to 5% of the alpha-tested texels differ), and
column 64 into 127, column 128 into 63 likewise. The pack's 2048-texel redraw keeps the silhouette
but not those joins: its row 512 against 1535 differs in 7% of texels where its neighbouring rows
differ in 0.1%, and no sideways shift lines them up (best shift 0 to 2 texels), so it is not a row
or column offset that `pack_fixes.py` could move. Drawn alone, the card in the game's texture
flows across the join and in the pack's breaks there
(`scratch/lanes/vines/proof/climb-seam-game-vs-pack-offline.png`, left game, right pack; the
entrance column at x 115, y 152). Measured with `scratch/lanes/vines/py/seams.py`.

So the segments are the pack's art, not the game's geometry. Fixed (2026-12-08) in the pack's
image itself: `pack_fixes.py`'s `join` crossfades the two rows and the two columns that meet into
the same art (`sets/pack-fixes/henriko-oot3d-5.0a.toml`); across a join 0.2 to 0.3% of the
alpha-tested texels differ now, as between neighbouring rows. In play:
`scratch/lanes/vines/proof/relief-seam-before-after.png`.
