# Real 3D grass and vines

User, 2026-11-27 (Fedora): "Two mod plans for much later:

* Vegetation aka real 3D grass
* 3D vines instead of flat textures"

Scheduled for much later, after the current reports.

User, 2026-12-02 (Fedora), after the grass line was traced to two ground textures meeting: "I want
it fixed and 3d vines and real shadows too". The vines are now wanted, not later (`real-shadows.md`
for the shadows).

- **Vegetation:** grass drawn as real 3D blades where the game draws a flat grass texture on the ground.
- **Vines:** vines as 3D geometry where the game draws a flat vine texture (for example the climbable
  vine walls and the hanging vines inside the Deku Tree, `docs/issues/deku-vines.md`).

User, 2026-12-02 (Fedora), circling the grass tufts in a colour-probe shot of Kokiri Forest: "I mean
these, I wanna replace them with real 3D grass". The tufts are `s04_kusa_03` (room `spot04_0`,
mesh 2): flat crossed cards with an alpha-tested grass texture standing on the ground. They are to
become real 3D grass.

User, 2026-12-02 (Fedora), after the ground fade landed: "I also wanna replace those 2D grass things
(green ones in your UV shot) with real grass". The same `s04_kusa_03` tufts; now the next work.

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

User, 2026-12-02 (Fedora), after the grass blades landed: "You can spread this grass around as part
of the more vegetation task". The blades are to grow beyond the game's own cards: spread over the
grass ground as part of the vegetation work.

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

## Lawn grass at runtime: built (2026-12-02)

The rooms keep only the card blades (`grass.py`); the lawns are drawn by the patched game near the
camera (`patch/oot3d/lawn_grass.cpp`) from what the install writes (`tools/z3dmods/lawn.py`):

- Tufts stand over every room's green repeating ground on faces gentler than 35°, one to 400
  square units, each a tuft model of 80 blades within 9 units. A tuft's colour is one of a 16-colour
  palette the whole game shares: the ground's vertex colour where it stands with its texture's
  mean. Each palette colour is a model in the ground's material, that vertex colour on a flat
  texture of that mean, so the ground's combiner (vertex colour × texture × 2) makes of it what it
  makes of the ground.
- A scene's table (`grass/<scene id>.bin`) holds its tufts in 128-unit cells, 5 bytes a tuft, at
  most 1 MB: Hyrule Field keeps 193544 of its 349142 tufts, Kokiri Forest all 73203 (377 KB).
- Each tick (Play_Update) the patch loads the scene's table when it enters a scene, picks the 256
  tufts nearest where the camera looks (`View.at`) within 320 units and ahead of the eye, and grows
  each colour's model pool to what it picked, at most 384 models in all; spare models of other
  colours are freed first. The draw (after `Actor_DrawAll`) only sets each model's matrix and
  queues it, lit as the rooms are (`Lights_DrawRoom`, decomp docs/frame.md "Models").
- Gameplay_Destroy frees the table and the models before the next scene loads: a field table held
  through the ranch's load stopped the game, and models kept across scenes ran the model memory out
  (the lake drawn black).
- The game's file loader does not check its allocation, so a table loads only where the system
  arena's largest free block holds it, the block of the largest room of the scene not loaded, and
  256 KB.

Proof: Kokiri Forest (`scratch/runs/lawntour2`, `lawnr9`): a lawn of the ground's colour around
Link; a warp tour through Kokiri, Hyrule Field, Lon Lon Ranch, Lake Hylia, Sacred Forest Meadow and
back loads and draws each.

### More lawn grass (asked 2026-12-02, Fedora desktop)

On the first runtime lawn in Kokiri Forest and Hyrule Field: "This is very good, can we spread it
more? more grass?" The lawn should cover the green ground more densely and reach further.

Built the same day: tufts of 80 blades over 9 units instead of 40 over 5, one to 400 square units
instead of 900 (about 4.5 times the blades on the ground), the table cut to 5 bytes a tuft so the
larger scenes fit (see above).

### Cover the grass, sway, and bend underfoot (asked 2026-12-02, Fedora desktop)

On the dense lawn's screenshots: "looks very nice, you can cover the grass surfaces with this
without making it lag if you can". "Also I only saw your screenshots so idk how they behave in the
game, do they sway? and I think we can make it affected by being stepped over like you know then
revert them back after stepped off". "There should be rendering techniques for efficient
multi-grass rendering that I don't know about like object grouping? What do you think?"

- Cover every grass surface with the lawn, as far as it can go without lag.
- The blades sway.
- Grass stepped on bends under Link and stands back up once he steps off.
- Draw many tufts cheaply by grouping them.

On the grouped-tuft proposal (skinned tufts within the 3DS GPU's limits), the same day: "Well we
don't have to be bound by 3DS for anything imo". The grass need not stay within what the 3DS
hardware can draw.

## Lawn grass drawn by the host GPU (planned 2026-12-02)

The z3d app runs the core of our Azahar fork with its Vulkan renderer, so the lawn moves out of the
emulated PICA200 into a native pass of the fork's renderer; the patch's tuft models go once it lands.

- Data: the install's tables stay (`lawn.py`: tufts by cell, ground colour, texture mean), read by the
  host per scene. The host expands each tuft into blades in a vertex shader from a per-instance
  buffer uploaded once per scene: instanced draws, no per-tuft draw call, no PICA vertex work.
- Where it draws: the patch queues one marker model where it queues the tufts now (after
  `Actor_DrawAll`); the fork's rasterizer recognises the marker's draw and records the grass pass
  there, into the game's colour and depth surfaces at the render scale, with the marker's own
  projection and view (so frame interpolation's in-betweens and the camera's shake carry over).
- Look: the ground's colour as now (vertex colour × texture mean × 2 under the rooms' lights) and
  the game's fog; blades get a per-blade lean and taper.
- Sway: a wind phase in the vertex shader, per blade, travelling across the lawn.
- Underfoot: the patch hands the host Link's and other actors' feet each tick; blades within reach
  bend away from them and ease back up over about a second after they leave.
- Reach and density: blades to the edge of the visible lawn with distance LOD (fewer blades, wider
  far away), counted in draws and blades per present against the lawn off (perf-units).
- Only the z3d app draws it; stock Azahar and a real 3DS get no lawn. The user, the same day: "I
  don't care about plain Azahar and 3DS".

Baseline, the PICA lawn (2026-12-02, `perf_run.py --threads`, two runs a side, Kokiri Forest
standing 10 s in the lawn after boot and two warps, harness at render scale 3): the `z3d` thread
retires 88.3 G instructions with the lawn and 71.4 G without (+24 %, spread under 0.1 %), the
Vulkan worker 1.72 G against 0.87 G. The tufts' vertices go through the emulated PICA on the CPU;
the host pass removes that work.
