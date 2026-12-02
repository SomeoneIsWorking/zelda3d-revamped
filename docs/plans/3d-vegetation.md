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

## Lawn grass at runtime (planned 2026-12-02)

The room files hold too few blades for a lawn, so the patched game draws them itself:

- Install bakes each room's tufts over its green ground (as `_spread` places them now: position,
  ground normal, ground colour) into a table, about 10 bytes a tuft, one file per room in the romfs.
  A full Kokiri lawn (one tuft to 900 square units) is about 20000 tufts, 200 KB.
- One tuft model (a CMB of 40 blades) goes into an object archive the game always has loaded.
- Each frame the patch places a pool of models of that tuft (`FUN_00372f38` makes one from an
  object's CMB; `FUN_003721e0` sets its matrix, `FUN_00372170` queues it, as
  Bg_Spot01_Idomizu_Draw does) at the table's tufts nearest the camera, each matrix standing the
  tuft on its ground normal; the tufts past the pool's reach are not drawn.
- The baked room tufts give way to the runtime ones; the card blades stay in the rooms.

### More lawn grass (asked 2026-12-02, Fedora desktop)

On the first runtime lawn in Kokiri Forest and Hyrule Field: "This is very good, can we spread it
more? more grass?" The lawn should cover the green ground more densely and reach further.
