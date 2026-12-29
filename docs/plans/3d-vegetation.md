---
id: 3d-vegetation
title: Real 3D grass and vines
status: in-progress
created: 2026-11-27
---

# Real 3D grass and vines

User, 2026-11-27 (Fedora): two mod plans for much later, real 3D grass and 3D vines instead of
flat textures.

Scheduled for much later, after the current reports.

User, 2026-12-02 (Fedora), after the grass line was traced to two ground textures meeting: fix it,
and make 3D vines and real shadows too. The vines are now wanted, not later (`real-shadows.md`
for the shadows).

- **Vegetation:** grass drawn as real 3D blades where the game draws a flat grass texture on the ground.
- **Vines:** vines as 3D geometry where the game draws a flat vine texture (for example the climbable
  vine walls and the hanging vines inside the Deku Tree, `docs/issues/deku-vines.md`).

User, 2026-12-02 (Fedora), circling the grass tufts in a colour-probe shot of Kokiri Forest: these are
the ones to replace with real 3D grass. The tufts are `s04_kusa_03` (room `spot04_0`,
mesh 2): flat crossed cards with an alpha-tested grass texture standing on the ground. They are to
become real 3D grass.

User, 2026-12-02 (Fedora), after the ground fade landed: the 2D grass (the green ones in the UV shot)
is to be replaced with real grass. The same `s04_kusa_03` tufts; now the next work.

`s04_kusa_03` is 163 upright quads, about 65 units long and 15 tall, along the ground's edges,
alpha-tested and drawn both sides. Real blades at about one per 3 units come to about 4000 blades,
40k indices: more than room 0's model has left under its 16-bit limits. A room's mesh entry has a
second model slot (+0x0C), empty in every OoT3D room: pointed at a model, the game draws it
(probe, 2026-12-02: a copy of Kokiri room 0's model with the grass lifted 40 units drew over Link).
The grass goes in a second model there, with its own 16-bit budget.

## Grass: built (2026-12-02)

`tools/z3dmods/grass.py`, run by `install` after the ground fades (and in each stair layer): every
upright alpha-tested card whose texture matches the set's `grass` pattern (`^s\d\d_kusa_\d\d$` for
OoT3D) becomes a clump of blades along its foot, each blade one leaning triangle wearing one of the
card art's painted blades (a column's longest opaque run) and the card's colours, darker at the root.
The cards are dropped (`Cmb.without_mesh`).

OoT3D: 22 card meshes in 15 rooms (Kokiri Forest, Kakariko, the graveyard, Zora's River, Lake
Hylia, the Lost Woods, Gerudo Valley and Fortress, Lon Lon Ranch), 1000 to 7700 blades a room.

Proof: Kokiri Forest's clump by Saria, before and after on the same steps (`scratch/runs/grass0`,
`grass1`): the painted tuft is gone and blades stand in its place. A warp tour through every scene
with grass (`scratch/runs/grass-tour`) loads and draws each.

Not yet: MM3D (its set names no grass), the vines, wind.

User, 2026-12-02 (Fedora), after the grass blades landed: the grass may spread around as part of
the vegetation task. The blades are to grow beyond the game's own cards: spread over the
grass ground as part of the vegetation work.

### The cards go (2026-12-14)
User, 2026-12-14 (Fedora, Kokiri Forest), in a bug report: the game's own grass can go, our lawn
looks much better. `grass.py` now only drops the cards; the clumps are gone with them. Proof,
harness on the Ally (`scratch/runs/grass1`): Kokiri Forest shows the lawn and no cards.

The same day, a white tuft stood on the carpet in Mido's house: the patch drew the lawn's marker in
every scene, and where the install laid no lawn the core had nothing to put in its place and drew
the marker itself. The install now marks lawn scenes in `scenes.bin` (`vine_walls.HAS_LAWN`), and
`lawn_grass.cpp` draws the marker only there. Mido's house shows no tuft (`grass1/13-mido.png`).

### The cards are an option (2026-12-29)
The option "3D grass" (Display, World) turns the lawn off, so the cards have to be there to come back. The setup no
longer drops them: `grass::withCardsApart` moves them to a mesh entry of their own, its model named `z3d_grass_cards`,
and the patch's call in `Room_Draw` leaves that model out while the lawn shows. Every scene setup of the 15 rooms shares
one mesh header, so the entry is there in all of them.

## Spread grass: built (2026-12-02)

Tufts of 40 blades also stand over each room's repeating green ground (an opaque floor mapped by
`ground_uv` whose texture is green), on faces gentler than 35°, each blade wearing the ground's
texture and colour where its tuft stands, both sides drawn. Card blades and tufts are models of their
own (`Cmb.alone`: just their materials and textures) in extra culled mesh entries of the room
(`Room.with_entries`, mesh header type 2), halved at the median blade until each model's 16-bit
ranges hold it.

Room memory caps the count. A loaded room takes three times its file in the system arena
(`decomp/oot3d/docs/notes/arena.md`); Kokiri Forest leaves 6.8 MB of it free and Kakariko with its
stepped room 4.3 MB, and a Kokiri room grown to 3.8 MB stopped the game on load (status 17, an
allocation it did not check). So grass adds at most 1 MB to a room file (`ROOM_GROWTH`, 3 MB of
arena), about 75 bytes a blade. The game's own clumps take their blades first, the tufts the rest:
Kokiri Forest's main room keeps 8700 card blades and gets 101 tufts over its 18.7 million square
units of lawn, so the tufts stand far apart.

Proof: Kokiri Forest's bank (`scratch/runs/spread4`): tufts on the slope right of Link. A warp tour
through every scene with grass (`scratch/runs/spread-tour`) loads and draws each. The blades over
Kakariko's sky are not ours: they draw the same with the room before grass (`kak-nograss`).

Next: a lawn needs tens of times these blades, more than any room file can carry. Dense grass has to
be drawn at runtime by the patched game around the camera (one tuft model repeated over the ground
near the player), not baked into rooms.

## Lawn grass in the emulated GPU (built and replaced 2026-12-02)

The first runtime lawn was tuft models the patched game made and placed itself: a 16-colour
palette of tuft models, the 256 tufts nearest `View.at` each tick, tables held in the system arena
(at most 1 MB, so Hyrule Field kept 193544 of its 349142 tufts). It cost the `z3d` thread 24 % more
instructions in Kokiri Forest (baseline below) and was bound by the 3DS's model queue and arena.
What carried over: tufts over every room's green repeating ground on faces gentler than 35°, one to
400 square units, 80 blades within 9 units; lit as the rooms are (`Lights_DrawRoom`, decomp
docs/frame.md "Models"); the ground's combiner, one stage of texture × vertex colour × 2 with no
lighting (read from the marker's draw in Kokiri Forest).

### More lawn grass (asked 2026-12-02, Fedora desktop)

On the first runtime lawn in Kokiri Forest and Hyrule Field, the user liked it and asked for more
of it, spread wider. The lawn should cover the green ground more densely and reach further.

Built the same day: tufts of 80 blades over 9 units instead of 40 over 5, one to 400 square units
instead of 900 (about 4.5 times the blades on the ground), the table cut to 5 bytes a tuft so the
larger scenes fit (see above).

### Cover the grass, sway, and bend underfoot (asked 2026-12-02, Fedora desktop)

On the dense lawn's screenshots, the user: it looks good; cover the grass surfaces with it if it
can be done without lag. Does it sway in the game? Blades should bend when stepped on and come back
after. There may be rendering techniques for drawing a lot of grass efficiently, such as grouping
objects.

- Cover every grass surface with the lawn, as far as it can go without lag.
- The blades sway.
- Grass stepped on bends under Link and stands back up once he steps off.
- Draw many tufts cheaply by grouping them.

On the grouped-tuft proposal (skinned tufts within the 3DS GPU's limits), the same day, the user:
nothing has to stay within the 3DS. The grass need not stay within what the 3DS
hardware can draw.

## Lawn grass drawn by the host GPU: built (2026-12-02)

The z3d app runs the core of our Azahar fork with its Vulkan renderer, so the lawn moves out of the
emulated PICA200 into a native pass of the fork's renderer; the patch's tuft models go once it lands.

- Data: the install writes each scene's tufts for the host (`lawn.py`: by cell, root, turn, the
  ground's colour times its texture's mean), with no thinning to the guest arena; the app reads them
  per scene and hands them to the fork's renderer, which uploads them once as an instance buffer.
- Where it draws: the patch queues one marker model after `Actor_DrawAll`, one tuft of white
  blades in the lawn's material, lit as the rooms are. The fork's rasterizer recognises the
  marker's draw by its position array (the patch publishes the address) and draws it instanced,
  one instance a tuft: a prologue in the game's own vertex shader turns and places the blade and
  tints its colour output, so the game's projection, view, lights, fog, combiner and depth all
  apply as they do to the ground, frame interpolation's in-betweens and the camera's shake too.
- Found 2026-12-02 in Kokiri Forest: the marker's draw reads position from input register 0
  (float3, the published array), normal 1, colour 2 (ubyte4), uv 3; its uniforms carry the
  projection in c0 to c3 and the view in c20 to c22 (the inverse in c76 to c78, translation equal
  to `View.eye`).
- Per draw: the patch writes the draw's tick count (with an in-between's fraction), `View.eye` and
  `View.at` and the footstep trail into the link block at the marker's draw; an in-between's GX
  commands run inside its replay, so the fork reads the blended values. The fork culls cells
  around the eye and picks a level of detail per cell.
- Look: the ground's colour as now (vertex colour × texture mean × 2 under the rooms' lights) and
  the game's fog; blades get a per-blade lean and taper.
- Sway: a wind phase in the vertex shader, per blade, travelling across the lawn.
- Underfoot: the patch hands the host Link's and other actors' planted feet each tick; blades
  within a foot's reach part away from it and stand back up within about a second.
- Reach and density: blades to the edge of the visible lawn with distance LOD (fewer blades, wider
  far away), counted in draws and blades per present against the lawn off (perf-units).
- Only the z3d app draws it; stock Azahar and a real 3DS get no lawn. The user, the same day:
  plain Azahar and the 3DS do not matter.

Baseline, the PICA lawn (2026-12-02, `perf_run.py --threads`, two runs a side, Kokiri Forest
standing 10 s in the lawn after boot and two warps, harness at render scale 3): the `z3d` thread
retires 88.3 G instructions with the lawn and 71.4 G without (+24 %, spread under 0.1 %), the
Vulkan worker 1.72 G against 0.87 G. The tufts' vertices go through the emulated PICA on the CPU;
the host pass removes that work.

Built the same day (fork `video_core: a lawn drawn at its marker's draw`, `app/src/lawn_host.cpp`,
`patch/oot3d/lawn_grass.cpp`, `tools/z3dmods/lawn.py`):

- Every tuft of every lawn scene is kept (Hyrule Field 349142, 5.7 MB on the host). Each
  blade goes at a distance of its own: all 80 stand to 370 units of the eye, then a share that falls
  with the distance squared, none from 2600 (until 2026-12-22 whole cells stepped at 450, 900 and
  1500: [issue 0086](../issues/0086-distant-grass-pops-in.md)); cells more than about 66° off the
  camera's heading are skipped.
- The marker's blades are grey (1 / `grass.TIP_LIGHT`) so the blade's lit tip stays under the
  vertex colour's clamp at 1; white blades drew the lawn a quarter darker at the tips.
- Sway: two waves across the lawn per blade, in ticks, so in-betweens move with the draw fraction.
- Underfoot: the player's, NPCs' and enemies' feet (`ActorShape.feetPos`, else `Actor.world`)
  press a 16-point trail while on their floor (`Actor.floorHeight`): fully up to 5 units over it
  (a running child foot lands 3.5 to 5 up), none from 9; feet more than 450 units from the eye
  press nothing. A point keeps 0.9 of its press a tick once its foot lifts, gone within about a
  second. Blades within 4 units of a point lean away by their full height and sink by half,
  fading out to 11 units, by the strongest point, not the sum
  ([issue 0001](../issues/0001-lawn-bend-too-strong.md): 24 units, summed, near flat and 45 ticks
  read as a tank rolling over the grass; 9 units at half lean and 0.8 a tick showed nothing).

Proof, Kokiri Forest through `warp:0xEE` (`scratch/runs/hostlawn`, `hosttrail`, `hostsway`): the
lawn covers the clearing to its far edge in the ground's colour; the blades at Link's planted
feet part and stand back up within half a second (`bend3`, `bend7on` against `bend7off`); tips move between frames half a
second apart while he stands. Cost, the baseline's recipe: `z3d` 71.93 G instructions against
71.38 G with no lawn (+0.8 %, spread under 0.1 %) and 88.3 G for the PICA lawn; Vulkan worker
0.905 G against 0.875 G and 1.72 G. GPU work, the core's `[perf] lawn` lines (2026-12-03, a
lawn draw a present): Kokiri Forest 151k blades at p50, 188k at p99, 195k at most, in 31 to 34
draws; Hyrule Field at night (`warp:0xCD`) 148k, 174k, 177k, in 27 to 34 draws. A blade is one
triangle of three vertices.

## Vines in the Deku Tree (2026-12-08)

The Deku Tree paints its vines on two alpha-tested textures, read from the rooms' models: the
climbable walls of woody stems, `dg01_tuta_01*` (`dg01_tuta_01_k` is legacy hash
`8BC39A50612FF5DA`), one mesh in rooms 0, 2, 3, 7, 9, 10 and `ydan_boss_0`; and the moss with leafy
stems hanging under the ledges, `dg01_tuta_02*` (`D8AEAA8DA8F551D8`), in rooms 0 and 3. The right
column of `dg01_tuta_01_k` also dresses the floor's small plant cards, which stay cards.

### Built and not taken: the hanging stems

Not landed (2026-12-08): in play the after frame read as the same flat stems, only dimmer. The
user then said the vines wanted in 3D are the climbable walls; the set no longer names "hang".

`tools/z3dmods/vines.py`, at install, on the grass's path: the geometry is baked into culled mesh
entries of the room (`Cmb.alone`, `Room.with_entries`), so it draws wherever the rooms do, in the
card's own material, lights, fog and texture (the pack's art where it has one). The set names each
kind's textures (`"vines": {"hang": ...}`). The scene's collision is not touched.

- The card keeps its moss down to the row where the stems begin (the lowest texture row at least
  half opaque); its triangles are cut there.
- Below it the texture's alpha is thinned to centre lines (Zhang-Suen), each traced straight on
  through a fork, with its painted half width from a distance transform. A stem is laid back onto
  the card by walking its line from triangle to triangle through the edges that carry the texture
  on: the card repeats one tile many times, so a texel alone does not say which triangle it is in.
- Each stem is two crossed ribbons of its painted width, alpha-tested like the card, so its leaves
  stand out from the side too, swinging in or out of the card's plane as it hangs.
- Size: a room grows by at most `grass.ROOM_GROWTH`; models are grouped by material, so each
  carries its texture once. Room 0 grows by 328 KB (6048 triangles), room 3 by 40 KB.
- Each added entry carries the game's own whole-room sphere (`vines.EVERYWHERE`, centre 0 and
  radius 10000, as every OoT3D room's one entry). The game draws an entry's model moved to the
  entry's centre (issue 0013): room 0's stems under a sphere just round them (centre 5, 482, 85,
  radius 619) were missing at the entrance (run vines-hang) because they drew 482 units up; with
  centre 0 they draw in place (vines-v1).
- Proof, the entrance after `warp:0x0`: `scratch/lanes/vines/proof/hang-before.png` and
  `hang-after.png` (run vines-final), cropped side by side in `hang-crop-before-after.png`; moving
  past them, `hang-moving-sheet.png`.

### The climbing walls in relief, drawn by the host GPU (built 2026-12-08, removed 2026-12-10)

The user, through the coordinator, 2026-12-08: the vines wanted in 3D are the climbable walls
(`dg01_tuta_01*`), drawn by a host pass like the lawn's, the card behind them, collision untouched.
After the designed vines below: fix the 2D vines' seams, then inflate the texture into 3D, and
the wall behind the vines must show through
their gaps as it does on the card, not become a flat brown slab.

What is built:
- Seams: the card's pieces meet a quarter of the texture apart (row 64 against row 192, column 64
  against column 128, `docs/issues/deku-vines.md`); the game's art is drawn to join there and the
  pack's is not. `tools/z3dmods/pack_fixes.py` gained `join`: within `width` texels of the two
  lines each texel is crossfaded (premultiplied) towards the one as far from the other line,
  halfway at the lines. The table (`sets/pack-fixes/henriko-oot3d-5.0a.toml`) joins the vine
  wall's rows across its columns 0 to 192 and its columns, 3 texels wide. Across a join 5 to 7% of
  the alpha-tested texels differed; now 0.2 to 0.3%, as between neighbouring rows
  (`scratch/lanes/vines/py/seam_metric.py`; offline `scratch/lanes/vines/relief/join_cmp.png`).
- Relief (`tools/z3dmods/vine_walls.py`): the seam-fixed painting is inflated as it is. Each
  opaque texel stands out of the card by `LIFT * r * sqrt(1 - (1 - d / r)^2)`, d its distance to
  the painting's edge (erosions alternating square and cross, near round), r = 5 texels and capped
  there, LIFT 1.8: an ellipse taller than wide, so a stem (most are 6 to 10 texels wide, a texel
  about a world unit) stands off the wall about as far as it is wide, its side steep enough to
  show as a silhouette at a slant, and a mass of them is a rounded cushion up to 9 units high. The
  first build (r = 4, LIFT 1, 4 units at most) did not read as 3D in the videos at the game's
  distance (the user, 2026-12-08). The mesh is square
  cells of the texture, 2 texels a side, over the squares the painting covers (a clear square gets
  none, so the tree's wall shows between the vines), each in the card triangle holding its
  middle, merged up to 8 texels where the corners' heights give every height inside within 0.3
  texels. Each cell carries the card's vertex colour and the distance to the room's wall behind
  its triangle (a ray into the room's other meshes; 1 to 2.5 units in room 0). Two 64-byte cells
  make a 128-byte instance; scene 0 has 188k cells (12 MB).
- Normal map: the same relief with the painting's own shading as a little grain (its fine
  luminance against its broad, 0.6 texels high), as normals across the texture's columns and rows
  and out of the card, and in alpha how open each texel is (darker where the relief lies below
  its surroundings, and towards the foot of each vine, its lowest 35%, where it meets the wall). The install writes it beside the pack's image as the card texture's pack
  normal map (`tex1_..._mip0.norm.png`), which Azahar loads with the texture.
- Drawing (fork `video_core: the climbing vine walls in relief`): the marker is two unit squares
  and their shadows; VinePrologue places each corner on its cell, raised its height off the card,
  and hands the card's own fragment shader the cell's texture coordinates and the card's colour,
  so the cell has the card's texture, combiner, alpha test and fog. The fragment shader of a vine
  draw (UserConfig `vine`, `FragmentModule::WriteVine`) then shades it from the normal map
  (bound by `BindVineNormals`, the Vulkan path never bound custom normal maps): relative to the
  flat card, so where the relief faces out it keeps the painting's own light, turned to the key
  light (above, a little to one side, off the wall) brighter, away from it darker, undersides
  (facing the floor) darker still, creases and feet darkest. The shadow squares lie on the wall
  behind, moved away from the light by how far the cell stands off it: the marker's draw is
  recorded a second time (`RasterizerVulkan::RecordVineShadow`) with the shadow squares only,
  blending their colour (0.5, after the fog) times what is drawn and writing no depth, so the
  wall darkens under the vines in their shape; every cell's shadow slides as far (as from 5 units
  off the card) so they tile without overlapping, 0.3 units off the wall so it does not fight the
  wall for depth (an overlapping, wall-level first try read as a checkerboard in the gaps).
- Link climbing: the relief stands further out than his hands and feet, so the vines crossed in
  front of his limbs. The patch writes where the player stands at the marker's draw (`vine_player`
  in the link block), the app hands it to the core each frame (`SetVinePlayer`), and the relief
  lies down within 12 to 26 units of the axis up his body (50 units), so he climbs on the card
  with the vines raised round him.
- Offline preview: `scratch/lanes/vines/py/preview_relief.py` draws room 0 with its meshes in
  their game textures, the card and the relief and its shadow as the core does
  (`scratch/lanes/vines/preview/r2-*.png`: game camera, 45 degrees, close, close at an angle;
  `r2-dolly.mp4`, the camera moving along the wall).
- The shadow was first an ordered 4x4 dither, then a scattered grain at 40% of the texels; both
  read as speckle in the gaps, so it is the blended pass above.
- Deku Tree: 193167 cells in scene 0 (12.4 MB), 26930 in the boss scene (1.7 MB).
- Proof, room 0's wall after `warp:0x0` (`scratch/lanes/vines/proof/`; the app at 60 fps
  presents, 3x):
  - `relief-crop-before-after.png`: `respawn:0x0,0,118,0,-150,0x8000`, left the pack's card
    (run seam-1), right the relief (run relief-4), 2x; the relief has the card's colour.
  - `relief-seam-before-after.png`: the same frames' upper wall at 3x: on the left the vines break
    along the row and column where the card's pieces meet; on the right they run on.
  - `relief-game.png`, `relief-side45.png` (`respawn:0x0,0,190,0,-210,0x9B97`, and
    `relief-side45-crop.png`), `relief-close.png`, `relief-closeside.png`: the preview's views.
  - `relief-orbit.mp4` (sheet `relief-orbit-sheet.png`): the camera swung slowly across the wall
    round Link, 10 s, interpolation on.
  - `relief-climb.mp4` (sheet `relief-climb-sheet.png`): Link climbing it, the game's camera close,
    interpolation on. No flicker between the relief and the card under it: where the relief meets
    the card its height is 0 and its colour the card's.
- Proof of the taller relief (`scratch/lanes/vines/proof/relief2-*`, Fedora, 3x, interpolation on):
  - `relief2-graze-sidebyside.mp4` (sheet `relief2-graze-sheet.png`): `respawn:0x0,0,200,0,-200,
    0x9C00` and `cstick:5000,0,5.5`, the camera swinging past the wall at 60 to 75 degrees off its
    normal, the "Seam fix only" card on the left, the relief on the right (runs relief2-sweep-0
    and -1, the same path).
  - `relief2-graze.png`, `relief2-graze-crop.png` (2x, card left): the grazing still, frame 110:
    the vines stand off the wall with round sides, dark feet and undersides, the wall between them.
  - `relief2-climb.mp4` (sheet `relief2-climb-sheet.png`, still `relief2-climb-close.png`): Link
    climbing it, the camera close, after the merge with ivy (run relief2-climb2): the relief lies
    flat round him, so his limbs stay in front of the vines.
- Proof of the option (`scratch/lanes/vines/proof/`, run styles-3, after the merge with ivy,
  `respawn:0x0,0,118,0,-150,0x8000`): `style-card.png`, `style-relief.png`, `style-tubes.png`,
  `style-ivy.png` and all four in `styles-grid.png`; `styles-switch.mp4` (sheet
  `styles-switch-sheet.png`), 3.7 s at 60 fps: Inflated, Seam fix only, Custom, Ivy, Inflated,
  each switched live by the harness's
  `option:climbing_vines,<n>`, which sets the byte as the menu does (`GameOptions::set` and
  `apply`).

#### The player's choice: "Climbing vines" (2026-12-08)

Two choices since 2026-12-10. The user found the designed and the relief vines mostly bad, and the
cards without seam fixes not worth keeping, so the choices are ivy or the seam-fixed card. The
choices are "Seam fix" (0, the pack's card with its joins fixed) and "Ivy" (1, the default). The
relief and the designed vines are gone with their files: `vine_tubes.py`, the relief half of
`vine_walls.py` (which keeps the cards cleared under the ivy, the patch's plain wall and the
scenes table), the patch's vine marker and the link block's `vine_scene`, `vine_marker` and
`vine_player`; `vine_host` only selects the `vines-ivy` variant. The fork's vine pass
(`vk_vine_pass`, `video_core/vines.h`), its relief and tube shaders and the vine user config
are removed too (fork `video_core: the relief and tube climbing vines removed`, 4e5ce8b20). A saved choice of the old "Inflated"
(1) now reads as Ivy, and "Custom" (2) as the card. What follows is the history.


The user, through the coordinator: the climbing vines are a choice in the options menu, not one
style. `patch/oot3d/options.toml`'s `climbing_vines` (Display, a patch byte with choices):
"Seam fix only" (0, the pack's card with its joins fixed), "Inflated" (1, the default, the relief),
"Custom" (2, the designed bark vines below) and "Ivy" (3, the ivy below, "## Ivy", over the
card with its painting hidden).

- Every style's files are installed side by side: `romfs/vines/relief/` (vine_walls.py) and
  `romfs/vines/tubes/` (vine_tubes.py, the designed vines' generator as it was), each with its own
  `marker.cmb` and `<scene id>.bin`; the tubes' cleared card is the pack's variant
  `variants/vines-tubes/`, the ivy's `variants/vines-ivy/` (installed by `install.py` from
  `room_cache.Rooms.variant_images`).
- The switch is live, no reinstall and no restart: the patch (`vine_walls.cpp`) reads the byte
  every play frame, loads the chosen style's marker the first time it is chosen and draws only
  that one, and hands the style, the marker and the scene on in the link block (`vine_style`,
  `vine_marker`, `vine_scene`). The app (`vine_host.cpp`) loads `romfs/vines/<style>/<scene>.bin`
  when any of them changes and hands the core the scene with its `VideoCore::VineStyle`; it
  selects the pack variant `vines-tubes` while the tubes are chosen and `vines-ivy` while the ivy
  is (`texture_variants.hpp`
  joins it with the HUD's `keyboard`; the core takes several variants joined by '+' and drops the
  surfaces they replace, so the card changes on the next frame). The core keeps both styles' vertex
  prologues and picks one by the style kept above the marker's input register in the vertex
  layout (`VINE_STYLE_SHIFT`); the tubes keep their own bark fragment shader
  (`UseTubeFragmentShader`).
- "Ivy" is the ivy lane's work, merged 2026-12-08 ("## Ivy" below): the patch's `lawn_grass.cpp`
  draws the ivy marker after the lawn's while the byte is 3, and the core's second lawn pass draws
  it once a leaf over the card, its painting hidden (`vines-ivy`); `vine_walls.cpp` draws no vine marker for it. The app
  loads the scene's ivy whenever the patch made the marker, so the switch is as live as the
  others'. The ivy lane's own on/off option is gone; the choice replaces it.

#### The alternative if the relief does not satisfy: leafy climbing vines (built, "## Ivy")

The user shared a reference for a second option, 2026-12-08: custom leafy climbing vines like ivy
draped over a structure, with thin stems running over the wall, dense small leaves on them, and
some hanging off the edges. The ivy lane built it ("## Ivy"), and it is the choice's "Ivy".

#### Designed vines (built 2026-12-08, removed 2026-12-10)

After the first host build the user said these did not look like 3D vines. The
coordinator's brief then: designed vines, not traced ones; a host shader of their own (bark, round
shading, a dark band at the wall, a shadow on it); the card's painted vines hidden. Built (commit
"the Deku Tree's climbing vine walls are designed 3D vines in bark"): trunks, vines and tendrils
designed on each flat face, woven, twisting, splitting, as round bark tubes from 128-byte
segments with their own fragment shader, over the card cleared to plain bark (81416 segments in
scene 0). Proof: `scratch/lanes/vines/proof/woven-*`. Replaced because the cleared card became a
flat slab where the tree's wall showed through, and the vines were no longer the painting's.

Two builds before that were not taken:
- Painted strands traced into curves (a ridge tracer over the art's shading) and drawn as tubes
  wearing the game's painting through the card's own texture coordinates: in play a muddy mesh of
  thin fragments crossing at random angles, the smeared painting wrapped round them, nothing
  reading as round (`scratch/lanes/vines/proof/climb-wall-crop-before-after.png`, right). Tracing
  the painted web reproduces the web's clutter.
- Per-segment colours through the game's combiner: never shown. The first in-game runs of both
  were on a stale app: `z3dmods install` reuses an existing `build/app/z3d` (app.py `binary`), so
  a new core revision needs that binary removed before installing.

### The first try: tubes baked into the rooms

Built and taken out again the same day, because in play they looked worse than the card:

- Tubes along strands thinned from the alpha (`vines.Kind("climb")`, kept in `vines.py`): each
  strand a tube standing off the wall, wearing its own texels, the card's texture cleared under the
  tubes (`vines.Cleared`, the game's copy re-encoded and the pack's copy cleared alike). The vine
  wall's painted vines overlap so much that its opaque area is one web with holes, and thinning it
  gives the middle of that web, not the painted vines: lines that run between the holes where the
  vines run diagonally (`scratch/lanes/vines/proof/climb-alpha-skeleton-web.png`). The tubes
  followed that web and read as a heap of fragments (`climb-wall-tubes-rejected.png` against
  `climb-wall-before.png`, the same steps).
- The painted vines are found by the art's shading instead: a vine is painted lighter along its
  middle, and the luminance's ridge filter (the Hessian's most negative eigenvalue over a few
  scales) draws each vine through the crossings, on the game's 256 texels and the pack's art alike
  (`climb-ridge-response-game-vs-pack.png`). Thresholded and thinned on the game's art it still
  broke into short pieces; the strands need tracing along the ridge's own direction across the
  gaps (or curves drawn once per texture by hand) before tubes can follow them.
- Room 0's wall covers its texture about ten times over (9.8 textures of area): tubes for every
  strand come to about 1.4 MB of geometry, more than the room's 1 MB, so baked, room 0 keeps only
  its widest strands. One tile of tubes drawn once per repeat is instancing: a host pass in the
  fork's renderer like the lawn's, not the room file.
- The card's quads meet with their texture rows misaligned (`climb-card-seams-offline.png`, the
  card alone with the pack's art): likely the misaligned segments the user remembers
  (`docs/issues/deku-vines.md`).

Measured in room 0 with it grown by 984 KB: the system arena keeps 0x3BB3E0 free, its largest free
block 0x385740 (`arena:0x565500`, run vines-after1).

## Ivy

The user's second option for the 3D vines (S003), 2026-12-08: custom leafy climbable vines, like
ivy draped over a structure (reference: thin stems, dense small leaves, some hanging off edges),
on the Deku Tree's climbing vine walls (`dg01_tuta_01*`). It is one style beside the others (the
card, the seam fix, the relief, the bark): the card's painting is hidden under the ivy ("### The
card under the ivy" below), so the gaps between the leaves show the room's own wall, and the
collision is the card's.

Built (`tools/z3dmods/ivy.py`, the set's `"ivy"`; fork `video_core: ivy drawn at its marker's
draw`; `patch/oot3d/lawn_grass.cpp`; `app/src/lawn_host.cpp`):

- Growth, at install, in world space over each card (a mesh whose texture matches, each group of
  joined faces one card, the floor sprites beside the vine art left out): a seed every 700 square
  units of card, 30 % trailing down so the feet are covered; a stem steps 2.5 units, keeping its
  heading, leaning up and wandering, snapped to the card's nearest face; it branches sideways
  (45 to 95°), two deep. A stem that runs off a top edge while climbing hangs from it (55 %, 4 to
  16 steps, out and down); otherwise it runs on 1 to 3 steps past the edge in the card's plane
  (50 %), so the edges are ragged.
- Then the card is covered (`ivy._cover`): points every 3 units over it, and wherever no stem
  passes within 4.5 units (a leaf's reach) a stem of branch length is seeded, any heading, until
  no more than 2 % of the points are bare. The user, 2026-12-09, of Kokiri Forest's patch with
  the seeds alone, its lower half bare rock: the wall needs more ivy; that part hardly looks
  climbable. Kokiri Forest's ivy went from 3187 instances to 6665; the other scenes'
  from 3 to 60 % more.
- Thinned for volume (2026-12-10, the user on Fedora: the covered walls piled up too thick; keep
  the coverage, lose the volume): a seed every 1400 square units (was 700), branching 0.05 and
  0.02 a step (was 0.07 and 0.035), the cover pass's reach 5.5 units (was 4.5), an instance every
  two steps (was every step), leaves standing out of the wall 0.4 (was 0.55). Kokiri Forest
  6665 instances to 2295, the Deku Tree's scene 0 to 102941. Cost (`[perf] ivy blades`, a
  harness run at render scale 3 through the Deku Tree's room 0 and Kokiri Forest's wall, Fedora):
  1.20 M triangles a frame at p50 and 2.72 M at p99 before, 0.30 M and 0.75 M after, the lawn
  0.15 M and 0.22 M on the same run.
- Each instance is a stem segment of two steps with the leaf at its end: the leaf on a 0.3-unit
  stalk, 4 to 7.5 units long (smaller at a stem's tip), alternating sides, drooping and standing
  out of the wall, its blade turned about its midrib. An instance is 40 bytes (`ivy.INSTANCE`,
  the core's `VideoCore::IvyInstance`); a scene's table is by the lawn's 128-unit cells.
- Drawn like the lawn: the patch queues `ivy/marker.cmb` (a 3 by 3 leaf and two crossed stem
  strips, in the card's material, both sides, wearing our leaf texture, 128 square in the guest
  and 512 in the pack) right after the lawn's marker; the fork's second `LawnPass` draws it once an
  instance within 1500 units, never thinned. The card's vertex colour where the ivy stands tints
  it, so it takes the room's light as the card does; the prologue cups and curls the leaf, shades
  its halves, flutters it, and swings hanging stems and their leaves in the lawn's wind.
- Deku Tree: 346069 instances in scene 0 (13.8 MB), 56227 in the boss room (2.2 MB); the install
  grows them in about 40 s.
- Switch: the "Climbing vines" choice's "Ivy" (3) gates the ivy marker's draw (the ivy lane's
  own `ivy` option, on by default, was replaced by it at the merge); any other choice draws no ivy.

Proof, Deku Tree room 0's first-floor wall, harness on Fedora (`scratch/lanes/ivy/proof/`): the
game camera and 45° with the option off and on (`game-before-after.png`, `side-before-after.png`),
the leaves in the room's light and fog as the card is; a 10 s camera move round Link
(`camera-move.mp4`) and a climb up through the ivy to the ledge, where the ivy ends over its lip
(`climb.mp4`). Pacing at the wall, render scale 3: 59.8 presents and 29.9 ticks a second with the
ivy on and off alike.

### The card under the ivy (2026-12-09)

The user, 2026-12-09: the bigger issue is that the painted vines should be hidden under the ivy. Until
then the ivy drew over the seam-fixed card, so the pack's painted vines showed through the gaps
between the leaves. The ivy's darker tone is not a problem to them; the leaves are unchanged.

- `ivy.card_images` makes the pack's variant `vines-ivy` (`ivy.VARIANT`), as the designed vines'
  `vines-tubes`: every card the set's `"ivy"` names cleared to nothing, Deku Tree included
  (`vine_tubes.card_images` without `bark`), its floor sprites kept; and for the opaque cards'
  climbable patches (the vines' `"regions"`, Kokiri Forest's `s04_ie_01x`), the pack's image
  with each patch's texel box painted over with the plain wall beside it (`vine_walls.region_wall`,
  the set's vines `"region_walls"`: Kokiri Forest's cliff rock `s04_kabe_01r`, stretched over the
  patch's tile). The user, 2026-12-09, of a first cut that filled the patch with the blurred colour
  between its painted leaves (near black, a dark slab in the cliff): it should look like the walls
  beside it.
- It is made without a pack too, from the game's own paintings (0120).
- The app (`vine_host.cpp`) selects it while the choice is Ivy, as it selects the tubes' variant
  for Custom: the switch stays live, no reinstall. The other three choices select what they did.
- Every alpha-tested card has the room's geometry behind it (a ray against the card's normal into
  the room's other meshes, `scratch/lanes/ivyhide/py/behind.py`): the Deku Tree's 1.8 to 3.6 units
  behind, the Forest Temple's 3 to 4, Gerudo's 6, the castle's 2, Jabu's 4 (a quarter of its
  points face open water past 100 units, behind the wall seen in the proof), Dodongo's about 94 (a
  stone wall further back). The Deku Tree boss room's card is the same pack image as room 0's.
- The moss cards of the hanging stems (`dg01_tuta_02*`) stay: their painted stems are already cut
  away in every style, what is left is the moss band the 3D stems hang from, and nothing of the
  room lies behind it (no geometry within 100 units), so clearing it would leave the stems
  hanging from nothing.

Proof (`scratch/lanes/ivyhide/proof/`, harness on the Ally, render scale 3, `stills.sh`): each
scene from one camera in the four styles, `<scene>-styles.png` (Card, Inflated, Custom, Ivy), and
`<scene>-ivy-closeup.png` (Card and Ivy cropped from the same frames): `deku-tree-wall`,
`deku-tree-hanging-stems`, `deku-tree-boss`, `dodongos-cavern`, `jabu-jabu`, `forest-temple`,
`kokiri-forest`, `gerudos-fortress`, `hyrule-castle`. Each run switches Card, Inflated, Custom,
Ivy, Card and Ivy again live. Climbs in Ivy (`deku-tree-climb-ivy.mp4`, `kokiri-forest-climb-ivy.mp4`
and their sheets): Link climbs room 0's first wall from y 0 to the ledge at 280 and Kokiri
Forest's from 60 to 201, with the room's wall between the leaves and no hole where the card was.

## Every climbable vine wall, and the Deku Tree's hanging stems (2026-12-09)

The user, through the coordinator, 2026-12-09: the Deku Tree's hanging stems (`dg01_tuta_02*`)
hang as real 3D stems in every style, as dangling strands with leaves swinging in the lawn's wind
in Ivy; every other climbable vine or ivy wall in OoT3D and MM3D takes the four styles through the
same option.

### Which walls

Found from the game, not guessed (`scratch/lanes/vines2/py/inventory.py`, `names.py`): every
room's meshes whose texture is alpha-tested foliage, against the scene collision's climbable walls
(a surface type's wall type, bits 21 to 25 of its first word, 4; `zsi.Scene.surface_types`).
OoT3D's climbable vine art, by the set's `"vines"` `"walls"` pattern:

| Scene | Texture | Rooms |
| --- | --- | --- |
| Deku Tree (0), its boss room (17) | `dg01_tuta_01*` | 0, 2, 3, 7, 9, 10; boss 0 |
| Dodongo's Cavern (1) | `dg_dod_02tuta_0` | 2 |
| Jabu-Jabu's Belly (2) | `jab_05_tuta_01` | 5 |
| Forest Temple (3) | `frs_00_tuta_01`, `frs_tuta_01` | 0; 7, 8, 9 |
| Kokiri Forest (85) | `s04_ie_01x` (opaque, the ivy painted on the wall) | 0 |
| Gerudo's Fortress (93) | `s12_tuta_01` | 0 |
| Hyrule Castle (95) | `s15_tuta_01`, `s15_kabe_02` (opaque, the ivy painted on the wall) | 0 |

Kakariko's climbable walls carry no vine art. MM3D has one climbable vine, on the Road to the
Southern Swamp (`km_pl_03`); Woodfall has none. MM3D has none of the marker, lawn or vine
machinery yet (the patch, its model symbols and the app's host side are OoT3D's), so it is left
for a port of that machinery. Decorative hanging vines elsewhere (no climbable wall behind them)
stay cards.

- Kokiri Forest's wall is no alpha-tested card but the house's opaque wall texture with ivy painted
  on, and only part of it is climbable. `vines.region_rooms` cuts each such mesh (the set's
  `"regions"`) to the triangles that lie on the scene's climbable collision walls
  (`vines.Climbable`), dropping meshes with none and the patches an earlier room already has;
  the relief inflates only its colours inside those patches' boxes (`vine_walls.region_painting`:
  saturated and light, the ivy, not the bark). Ivy and the tubes take the cut patch as a card.
- The pack's seams: the Forest Temple's two textures are laid out as the Deku Tree's (row 64
  meeting 192, column 64 meeting 128): 7 to 10% of their alpha-tested texels differ across a join,
  4 to 6% joined, as the game's own 2 to 4%. Gerudo's `s12_tuta_01` (64 by 128) meets row 32
  against 96, 40% differing, 1% joined. Both are `join`s in `sets/pack-fixes/henriko-oot3d-5.0a.toml`.
  Dodongo's, Jabu's and Hyrule Castle's cards showed no broken join in the stills below and have none.

### How each scene gets its style

- Relief: one marker per climbing texture (`vines/relief/marker<n>.cmb`, its first card's model
  wearing that texture, so the relief draws in the scene's own art). `vines/scenes.bin` (256 bytes,
  a byte a scene id) gives a scene's marker number (low four bits, 0 none), whether it has ivy
  (0x10) and hanging stems (0x20). The patch (`vine_walls.cpp`, `vineScene`) reads it once and
  loads a marker the first time its scene is entered (guest markers are never freed, so a marker
  is loaded once and kept); a scene with no number draws no vine marker at all (an unclaimed marker
  draw would land at the world origin). A card with no vertex normals writes
  `vine_walls.NO_NORMALS` as its normals' distance.
- Tubes: one marker (the largest lit card), its texture shrunk to 8 by 8 (the bark shader never
  samples it) so it is the same for every scene.
- Ivy: unchanged, its tables now made for every scene the pattern finds.

### The hanging stems

`vines.py`'s kind "stems" (the set's `"vines"` `"stems"`, `^dg01_tuta_02`): the moss card is cut
at the row where its stems begin (as the crossed-ribbons try above did) and the cut part is not
drawn as a card any more; nothing else is added to the room (about 15 KB in room 0 and 5 KB in
room 3, for the cut). `vines.hanging_stems` traces the stems in the card's painting column by
column below that row (`painted_stems`) and places each in the world from the card's triangle
under it: it starts at the cut and hangs straight down, swaying across the card as it is painted.
Room 0 has 138, room 3 51.

`ivy.hang` grows them into the ivy's instances (40 bytes, `hang` set so the lawn's wind swings
them, more the further down): a stem step of the painted width a step and a leaf every so often,
hooked at the end. In Ivy they join the scene's ivy (`ivy/<scene>.bin`), with a second strand beside
each and longer runs; in every other style they are their own table, `ivy/hang/<scene>.bin` (4130
instances, 165 KB for scene 0). The patch (`lawn_grass.cpp`) draws the ivy marker whenever either
table applies and tells the app which in the link block's `ivy_table` (1 ivy, 2 the stems alone);
the app (`lawn_host.cpp`) reloads on a change.

### Cost

Measured at install (all of OoT3D, Ally, 2026-12-09):

| Scene | Inflated | Custom | Ivy |
| --- | --- | --- | --- |
| Deku Tree (0) | 224136 cells, 14.3 MB | 81416 segments, 10.4 MB | 354870, 14.2 MB (stems 4130, 0.17 MB) |
| Deku Tree boss (17) | 31460, 2.0 MB | 12905, 1.7 MB | 56227, 2.2 MB |
| Dodongo's Cavern (1) | 99983, 6.4 MB | 43428, 5.6 MB | 115018, 4.6 MB |
| Jabu-Jabu's Belly (2) | 31253, 2.0 MB | 9448, 1.2 MB | 38418, 1.5 MB |
| Forest Temple (3) | 147440, 9.4 MB | 61289, 7.8 MB | 239739, 9.6 MB |
| Kokiri Forest (85) | 3795, 0.24 MB | 971, 0.12 MB | 3187, 0.13 MB |
| Gerudo's Fortress (93) | 19992, 1.3 MB | 5594, 0.7 MB | 23891, 1.0 MB |
| Hyrule Castle (95) | 3963, 0.25 MB | 1102, 0.14 MB | 3045, 0.12 MB |

No scene comes near the Deku Tree, which already ran at full pace, so the relief and the tubes add
no culling; the ivy keeps its 128-unit cells within 1500 units.

### Proof

Harness on the Ally, render scale 3, `scratch/lanes/vines2/proof/` (`stills.sh`, `climb.sh`): each
scene from one camera in the four styles, `<scene>-styles.png` (Card, Inflated, Custom, Ivy):
`deku-tree-wall`, `deku-tree-hanging-stems` (with `-crop`, the stems under the ledge: 3D in every
style, fuller in Ivy), `dodongos-cavern`, `jabu-jabu`, `forest-temple`, `kokiri-forest`,
`gerudos-fortress`, `hyrule-castle`. A climb of room 0's first wall to its ledge in Ivy and in
Inflated (`deku-tree-climb-ivy.mp4`, `deku-tree-climb-inflated.mp4`, with contact sheets): Link
climbs as before (from y 0 to the ledge at 280), stays in front of the vines all the way up, and
the hanging stems swing beside the ledge.

Outside the Deku Tree the designed vines ("Custom") clear their card to nothing rather than to bark
(the set's `"vines"` `"bark"` names the Deku Tree's), so the room's own wall shows behind them; a
bark-coloured card over the Forest Temple's stone read as a flat green panel.
