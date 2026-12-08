---
id: chest-textures
title: chest textures a bit messed up
status: investigating
created: 2026-11-27
state_items: S005
---

# Chest textures a bit messed up

User, 2026-11-27 (Fedora, 3840x2160, OoT3D, Link's house): bug report on chest textures looking
somewhat wrong (`<user>/bug-reports/20261127-124331-chest-textures-a-bit-messed-up`).

User, 2026-11-27 (Fedora): the problem may not be the lid but something near the chest body; pull
the textures with a crop of the chest's front right corner, where the lid meets the body.

## Investigation
The chest draws from one 128x128 atlas (dumped as `tex1_128x128_9905ACF5E7261618_13`, the pack's
`ENVIRONMENT/tex1_128x128_648826B7F68E056C_13_mip0.png`, 512x512). The report's frame at render
scale 9 with the pack and without: the corner face is the game's dark metal latch without the pack
and a flat grey patch with it. The pack follows the game's layout of the atlas except its right
quarter: where the game has a dark metal latch on stone (u 0.92 to 0.97, v 0.69 to 0.86) the pack
has stone and a framed wood panel, and its wood panel beside the band's plates (v 0 to 0.55) is
framed wider than the game's. Faces mapped there take the pack's stone and panel: the grey patch on
the corner and the panel that looks like a block on the lid. The geometry is the same both ways (a
probe texture of coloured cells shows a plain box). The cause is the pack's art in that quarter.

User, 2026-11-27 (Fedora), measuring the two atlases side by side (each at 512 pixels): the front
panel spans 144 in the game's and 146.5 in the pack's, the middle column's arch 33 against 27.5 and
its plank 69 against 58.5. The pack's middle column is drawn about 15% narrower than the game's, so
everything right of the front panel sits off the game's layout, not only the right quarter.

User, 2026-11-27 (Fedora): 27.5 against 33 looks like the worst mismatch, so this pack was
probably made for another version of the game. Against it: the core takes a pack file whose name
is the hash of the game texture's bytes (this pack: the legacy hash, `use_new_hash` false), and
replacing `648826B7F68E056C` with a probe changed the chest, so the game's texture is byte for byte
the one the pack was made from; the pack's folder is this title id (USA). The art was redrawn off
the game's layout for this same texture.

User, 2026-11-27 (Fedora), measuring the middle column whole at 78.5 in the game's against 67.5 in
the pack's: a mistake like this is hard to explain and does not look right, so
another pack may be worth trying.

## Cause
The pack's chest atlas (`ENVIRONMENT/tex1_128x128_648826B7F68E056C_13_mip0.png`) is drawn off the
game's layout of the texture from column 72 rightward: the middle column (arches and plank) is 23
texels wide against the game's 28, the dark gap after it 6 against 8, and the strip right of it
starts 6 texels early, 20 wide against 14, with its dark band and stone 5 texels high (stone from
row 67 against 72). The game samples the image at its own coordinates, so the lid's band took the
column's edge and the corner by the lid took the strip's stone. A per-texel probe (red and green
the texel's x and y, divided by a white run for the lighting) showed the corner reading texels
x 116 to 125, rows 67 to 71: dark in the game's, stone in the pack's.

## Fix
`tools/z3dmods/pack_fixes.py` rebuilds the image from the pack's file on install with its columns
and the strip's rows moved onto the game's (knots fitted against the game's texture,
`sets/pack-fixes/henriko-oot3d-5.0a.toml`), into `z3dmods-pack-fixes/` with the pack's copy left
out. The report's state now shows the lid's band with its silver plates and the dark corner, as
the game draws it, at the pack's resolution; the far chest is unchanged. The pack's own art in the
strip below row 72 (a framed panel where the game has a latch on stone) is kept as drawn.

User, 2026-11-27 (Fedora): overlay the textures and check them for mismatches.

## Remaining mismatches
Overlaid after the fix (edges of the game's in red, the pack's in green; 16-texel blocks matched
on strong edges; row profiles of the front panel): the middle column now lines up. Left:
- the whole front panel's lines sit 1 texel high in the pack: highlight rows 46, 59, 76-77 and 121
  in the game's are 45, 58, 75-76 and 120 in the pack's;
- the latch (rows 80 to 100, columns 24 to 48) sits about 3 texels high;
- the bottom arch (columns 78 to 104, rows 94 to 128) is drawn on a different curve;
- the right strip below row 72 is different art (a framed panel where the game has a latch on
  stone).

User, 2026-12-03 (Fedora, 3840x2160, OoT3D, Inside the Deku Tree, a chest opening): bug report
on these textures also needing the same correction as the other chests
(`<user>/bug-reports/20261203-121224-textures-here-also-need-correcting-like-the-othe`). The large chest's
textures need the same correction.

## The big chest (2026-12-05)
The 2026-12-03 report's state is not in the Deku Tree: Link stands at (-232, 178, 2245) in
Kokiri Forest room 2 (`spot04_2`), opening the Kokiri Sword chest, which is a big chest. Every
chest of `actor/zelda_box.zar` (`tr_box.cmb`) draws from two 128x128 atlases: `cmn_tr_tbox`,
the treasure chest small and big (the pack's `648826B7F68E056C`), and `cmn_fr_bbox`, the boss
key chest, which the pack does not replace. A probe atlas of labelled 8-texel cells on the report's
state shows the big chest's body front sampling texels x 8 to 72, rows 88 to 128, its lid's inside
rows 48 to 72 of the same columns, and its sides the strip at x 120 to 128.

Cause: the pack draws the front panel (x 0 to 72) off the game's rows: its lines half a texel to a
texel high, the lid seam (game row 88) at 85.25 with the frame below it from 93.5 against 96.5,
and the latch plate 25 rows tall (75.75 to 99.5) against the game's 31 (76.5 to 106). The big
chest's lid and body meet at row 88, so the lid's front ended in the body's frame and the body's
top showed the lid's seam and the latch's lower half cut short.

Fix: `pack_fixes.py` now builds each image as one mesh warp, and a band takes a column range
(`from`, `to`) and a `feather`; `sets/pack-fixes/henriko-oot3d-5.0a.toml` moves the front panel's
rows (x 0 to 72) and, over them, the latch's (x 19.5 to 52, feathered a texel) onto the game's.
Row fits of the rebuilt image against the game's (8-texel windows, quarter-texel steps) read 0 to
0.25 texels off from row 72 to 100 where they read 1 to 4 before.

Shown (2026-12-08): the report's state no longer loads (the core refuses states of another core
revision), so the frames are the Deku Tree's big chest in room 0 (333, 360, 253) from file 1,
`respawn:0x0,0,285,360,185,0x2160` (closed) and `respawn:0x0,0,300,360,221,0x20B6` then A (the
opening, which ends in the report's view of the lid's inside), render scale 9, each state shot with
the game's texture, main's image and the rebuilt one. Before, the latch's slot stops at the lid
seam with the body's frame under it; after, the latch runs across the seam as the game's does.
The same frames showed the dark riveted bar the lid's inside starts with (game rows 47 to 53) ending
1.5 texels low in the pack; a knot at the bar's end (`[53.6, 53.1]`, both front bands) puts it on
the game's row, and row fits there read 0 to 0.25 where they read 1.5 to 1.75. The plank seam
under it (row 60) is the pack's own art, drawn strong where the game's is faint.

## The open chest (2026-12-08)
The user's report was clearest with the chest open. Read from `tr_box.cmb` (material
`cmn_tr_tbox`), the faces the open chest shows sample: the rims round the lid's opening and the
body's top at x 115 to 127 from row 73 and rows 1 to 13 left of x 72; the lid's inside at rows 47
to 75; its end caps at x 73 to 108 from row 96; the body's inner floor at x 73 to 96, rows 34 to 93.
- The rims are where the pack paints cracked grey stone; the game's are pale wood (mean colour
  144, 128, 88). Painted first as the riveted iron bar, which the user said should be wood, then as
  floor planks squeezed onto each strip, which the user disliked for how the wood lay on the faces.
  A probe atlas drawn on the rim faces from the model (`scratch/lanes/chests/bin/rimflat.py`) shows
  the game's own UVs are sound: every strip runs lengthwise, all eight corners are mitred, the
  sides share one strip (one mirrored) and the body and lid share the front and side strips. What
  differs is the texel's size on the faces, along by across in model units: front 92 by 62, sides
  73 by 45, back 71 by 57, hinge 71 by 49; with the plank squeezed across, the grain lay 2.7 times
  longer than wide. The model is not the owner: one density at the game's would need a 70-texel
  front strip where the atlas has 55 rows and no free space. Each strip now takes a narrow piece of
  one plank (rows 39 to 88, clear of its edges) sized to put one wood texel on 104 units both ways
  on every face, recoloured by its light to the game rims' colour (`tone`), with the hinge plates
  (rows 0 to 4 and 10 to 13.5) laid back over it as metal (`[[image.copy]]` boxes, read before any
  copy is painted). The front strip, which the lid and body share and which is seen most
  edge-on, read smeared beside the side strip: it takes the plank's most detailed column without a
  dark streak (x 96 to 99.6), sharpened by 60 percent over a texel (`sharpen`). The dark line
  under the lid's top rim is the lid inside's own top bar (rows 47 to 50), dark in the game's too.
- The plank seam under the lid's top bar (row 60.5) is a black line in the pack and a faint dip in the
  game: the wood just below is laid over it at 0.75.
- The red speckle in the rebuilt wood came from `pack_fixes.py:_fixed`: PIL warps RGBA
  premultiplied, and with the pack's alpha near 9 on the wood colour kept about ten levels. Colour
  and alpha are now resampled apart (`_apart`).
- Left as the pack's art: the lower latch plate is a rounded plate where the game's tapers to a
  point (rows 94 to 104.5), and the lid's end-cap arch sits 1.5 to 3 texels further out than the
  game's; neither reads as misplaced.
Shown in the same Deku Tree views, open: from the front left into the lid, from above, the
report's view and from the side; the rims read as pale wood edges, as the game's do.

## The other chests (2026-12-08)
- OoT3D: `tr_box.cmb`'s other atlas, `cmn_fr_bbox` (the boss key chest), and both chests' 32x32
  `_ev` textures have no file in the pack: the game draws its own.
- MM3D (Henriko 3.0b-1): `actors/zelda2_box.gar.lzs` has three 128x128 atlases; the pack replaces
  only `t_box_01` (the brown chest, `4C0E42A14D3C49CD`), not `t_box_02` or `t_box_03` (the gold
  and boss ones). Its edges sit on the game's within half a texel (rows 18.8, 37.9, 57.9, 71,
  72.1, 81, 92.8, 108.9, 121.9 and columns 11.9, 21.9, 46.9, 54.9, 76.8, 103.9, 110.9 in both):
  it needs no fix.
