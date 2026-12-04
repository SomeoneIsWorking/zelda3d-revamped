# MM3D: a pressed slot does nothing in harness runs

Found 2026-12-04 (Fedora desktop) while proving the Songs tab's Play.

At South Clock Town's owl statue on a new file, after the opening's scene is closed, with the
items poked in: the harness's `slot:5` (the ocarina's slot on D-pad Down) does not bring the
ocarina out, on c3e5d07 before the Songs tab (run `songs10`) and after it (`songs9`); the Fire
Arrow assigned to slot Y in the Items tab and pressed with `slot:0` after closing is not drawn
either (`songs11`). The assignment itself works: the slot shows the item and the HUD's Y holds it.

The Songs tab's Play (`patch/mm3d/song_menu.cpp`) plays its song through the same path as a song's
slot (`slot_items.cpp` `playRequested`), so it is unproven until this is understood.

Not yet known: whether the harness's slot press reaches the patch (`SlotLink.held` over the
0.15 s the step holds it, unpaced) or the patch's use of it is refused (`inPlainPlay`, the lanes).
Next: watch `SlotLink.held` and the touch buttons' bytes over the press.
