# MM3D: the single-screen menus' slot cells look wrong

User, 2026-12-04 (Fedora desktop), with crops of two slot cells (the ocarina on D-pad Right, an
empty X): these have visual problems, then: the selection border cuts into the prompt, the glyphs above
draw correctly and the ones below are cropped.

Cause: `tools/z3dmods/menu_atlas.py` draws each slot's button glyph centred 19 px down a 24 px
cell with a 6 px radius, so it reaches 1 px past the cell: the second row's glyphs past the slot
bar piece's bottom, where the atlas cuts them, and every glyph past the ring drawn around the cell.
