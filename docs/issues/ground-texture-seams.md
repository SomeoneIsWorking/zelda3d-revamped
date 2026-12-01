# Visible seams in the ground's texture

User, 2026-11-27 (Fedora, 3840x2160, OoT3D, Kokiri Forest): bug report on visible texture seams
(`<user>/bug-reports/20261127-124217-visible-texture-seams`).

The grass shows straight diagonal lines where its triangles meet: the texture does not continue
across them.

The user, the same day, on the Deku Tree vines (`deku-vines.md`): "I remember seeing misaligned
segments, like the grass issue I reported earlier". Then, while this was being traced: "probably an
emulator bug", and "Why don't you use a debugger?"

## Investigation

Reproduced on the report's state, with the pack and without it: the lines are there in both,
fainter in the game's own art. A probe that swapped the texture for a solid colour showed the
ground is `s04_yuka_01r` (256x256 ETC1, pack file `ENVIRONMENT/tex1_256x256_9FAD043B4862D0A8_12`).

- **The model.** `scene/spot04_0_info.zsi`, mesh 3: every triangle's texture coordinates sit inside
  one 128-texel cell of the texture (a quarter), 1 texel in from the cell's edges (0.004..0.496,
  0.504..0.996), wrap `GL_REPEAT`. Across a shared edge the two triangles are a whole number of cells
  apart, give or take those 2 inset texels (offsets of 2, 126, 128, 254 texels).
- **The probe.** A texture coding the position inside each cell and the cell's index (with a grey one
  to divide out the lighting) shows a seam's two sides reading opposite edges of a cell (one side at
  about texel 125.7, the other at about 1.3, in cells (0,0) and (1,1)). Those are the model's own
  coordinates. A real 3DS reads the same ones, so the line is not an emulator defect.
- **The game's art.** Every cell edge of the game's texture carries one strip: column 127 against 0,
  128 or 255 differs by about 3 (unrelated columns about 15), and the art is smoothed for a few
  texels toward each edge. That hides the 2-texel jump.
- **The pack.** The pack's cell edges differ from each other by 7 to 8 (at 1024 px, against 4.7 for
  neighbouring columns), so the pack does not keep that rule.

## Tried, not working

Moving every coordinate 1 texel in from a cell edge onto the edge (room files, at install), and
rebuilding the pack image so that every cell edge fades into one seamless tile, did not remove the
lines. Two boots compared with the same steps, HEAD against the change, both showed them. Reverted.
The harness runs before those boots were not valid tests: the state kept the old room in RAM, and a
state from before the install read stale RomFS offsets (`docs/app.md`, harness user data).

## Cause

Drawn offline with `model_render` (the mesh from above, the model's own coordinates, no emulator),
the lines are in the model. The cells are not only offset: a triangle's cell is turned, mirrored
or scaled against its neighbour's. In `s04_yuka_01r`, 330 of 1143 shared edges run the texture
differently on their two sides. The inset was a small part of it.

## Fix

`tools/z3dmods/ground_uv.py`, run by `install` on every room: a floor laid as such a patchwork gets
new texture coordinates from its vertices' world x and z, at the mesh's own median texels per world
unit. Every shared edge then reads the same texels on both sides, and the hardware's repeat tiles
the texture across the floor. A mesh qualifies when:

- 90% of its area faces up (or down, for ceilings) within 40°;
- at least 10% of its shared edges disagree;
- it wraps with `GL_REPEAT` on both axes, and no other shape shares its coordinates;
- its game texture is ground: opaque (flowers and vines are decals), alike across both axes (a
  road strip, dirt between grass, is not), and seamless across its wrap.

That maps 53 textures in 75 OoT3D rooms and 79 in 98 MM3D rooms.

Proof:

- `model_render` of the installed bytes, before against after: Kokiri Forest's grass with the pack
  shows no line. Dodongo's Cavern, Ice Cavern, Hyrule Field and MM3D's paths are clean too.
- Fresh boots to the report's spot, HEAD against the fix with the same steps
  (`scratch/runs/boot-head`, `boot-planar`): HEAD's diagonal texture breaks are gone.

User, 2026-11-27 (Fedora), after `9a05250`: a screenshot of the grass with a sharp diagonal
line, brighter and yellower on one side, darker on the other, the grass's grain differing across it.
That is the line called vertex lighting below; the note was wrong, it is still open.

The line is where two ground textures meet. At the report's spot, a probe that turned the pack's
`s04_yuka_01r` grey left a V-shaped region in its own grass: room 2's floor (`spot04_2`, mesh 2,
`s04_ha_01x`), whose edge is the line. A grid probe shows `s04_yuka_01r` itself running unbroken.
The two images differ in the game's own art (mean colour 49,60,7 against 23,29,8), and the line
shows in the game without the pack too, blurred. The patchwork fix cannot touch it: the two sides
are different images.

Fixing it means a blend across the edge: a strip of one texture faded over the other, which needs
new geometry and an alpha-blended material at every such edge, or one of the two images replaced.

The Deku Tree vines (`deku-vines.md`) are walls, which this does not map; they are still open.

User, 2026-12-02 (Fedora): the seam should be fixed — the line between the two ground textures. Fixing it
by a cross-fade strip at every edge where two ground textures meet (the first of the two ways above).
