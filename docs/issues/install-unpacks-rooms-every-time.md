# `z3dmods install mm3d` unpacks every room each time

Seen 2026-12-03 (Fedora desktop): a patch-only change takes 5 minutes to install (288 s of user
time). py-spy shows `lzs.unpacked` under `install._rooms`: every room file is LZS-unpacked in pure
Python on every install, though the ROM and the base mod's rooms have not changed.

Expected: an install whose rooms' inputs are unchanged reuses the rooms it made last time, and a
patch change costs only the patch's build.

Owner: `tools/z3dmods/install.py` `_rooms` and the room passes after it (`_floored_rooms`,
`_faded_rooms`, `_grassed_rooms`, the stairs layers).

cProfile of one install (2026-12-03, times inflated by the profiler, 821 s in all): the stairs
layer `_stepped_rooms` 349 s, `_faded_rooms` (`ground_blend.scene`, `pica_texture.decode`) 245 s,
`_read_romfs` 196 s of which `lzs.unpacked` 162 s, `_floored_rooms` 56 s, `hud_icons.build` 86 s.
Every pass is a pure function of the ROM, the base mod and its own code, so each can be kept by a
digest of those inputs.
