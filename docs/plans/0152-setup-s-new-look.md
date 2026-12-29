---
id: 0152
title: "The setup screen in setup-ui's new look"
status: planned
created: 2026-12-29
---

# The setup screen in setup-ui's new look

Asked for: the setup screens' look is disliked, and the one made for another port is liked. It is setup-ui 38dcec3: one
layout, to which each title gives its picture, emblem and accent colour (its `docs/design.md`).

- Move the pin (`tools/z3dmods/sources.py`), which also brings the drives to its list (0147) and the word `drives`.
- `folder_setup.cpp`: a picture, an emblem and a colour of this app's own drawing; nothing of the games' before a dump is
  chosen, for there is none yet.
- Shown as a picture before it is released. After v0.15.0 and 0139.
