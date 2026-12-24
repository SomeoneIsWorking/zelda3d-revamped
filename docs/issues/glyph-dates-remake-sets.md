---
id: 0110
title: Every kit build makes both games' sets look out of date
status: resolved
symptom: after installing one game's set, the other's options lose Gameplay and Controls until it is set up again
state_items: S016
tags: tooling,kit,setup
created: 2026-12-24
updated: 2026-12-24
---

# Every kit build makes both games' sets look out of date

Found 2026-12-24 (Fedora desktop) in the pictures of `inputtest achievements`: OoT3D's options held Display and System
alone, minutes after its set was installed.

**Cause:** where `rsvg-convert` is missing, ImageMagick draws the kit's glyphs, and it wrote the time into every PNG. The
sets' digest (`set_inputs.py`) covers the glyphs, so each kit was another one: the app set both games up again after any
build, also when nothing of theirs had changed.

**Fix:** `glyphs.py` leaves the date chunks out. The same glyph drawn twice is the same file, with the same pixels as
before, and installing one game leaves the other's set current.
