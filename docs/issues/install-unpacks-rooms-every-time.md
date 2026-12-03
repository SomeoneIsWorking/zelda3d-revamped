# `z3dmods install mm3d` unpacks every room each time

Seen 2026-12-03 (Fedora desktop): a patch-only change takes 5 minutes to install (288 s of user
time). py-spy shows `lzs.unpacked` under `install._rooms`: every room file is LZS-unpacked in pure
Python on every install, though the ROM and the base mod's rooms have not changed.

Expected: an install whose rooms' inputs are unchanged reuses the rooms it made last time, and a
patch change costs only the patch's build.

Owner: `tools/z3dmods/install.py` `_rooms` and the room passes after it (`_floored_rooms`,
`_faded_rooms`, `_grassed_rooms`, the stairs layers).
