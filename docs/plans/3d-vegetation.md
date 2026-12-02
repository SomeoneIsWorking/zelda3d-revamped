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
