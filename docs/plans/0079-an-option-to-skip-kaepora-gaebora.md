---
id: 0079
title: "An option to skip Kaepora Gaebora"
status: done
created: 2026-12-18
---

# An option to skip Kaepora Gaebora

Asked for 2026-12-18 (Fedora, OoT3D): `<user>/bug-reports/20261218-212116`.

The report asks for an option to skip the owl's talks.

## Design

- "Skip Kaepora Gaebora's talks" (`skip_owl`), in Gameplay, off by default.
- `EnOwl_Init` is overridden (`patch/oot3d/owl_talks.cpp`): with the option on, an owl who only talks
  is killed as the game kills one already heard, so there is no approach, talk or flight to cut short.
- What the talks set is left clear: the switch (only below 0x20) an owl looks at to be gone the next
  time, so with the option off again an unheard talk is back, and event flag 0x6F by the first one in
  Hyrule Field. No code found in the game's image reads that flag, and his code writes no other.
- Three owls carry Link and stay: Lake Hylia's (`spot06`, type 7) and Death Mountain's (`spot16`, type
  8; type 9 is in no scene).
- The scenes' talks it leaves out: Hyrule Field's four, Zora's River, Gerudo Valley, the Lost Woods'
  two, Desert Colossus' three, Hyrule Castle and Lon Lon Ranch.

## Progress

- 2026-12-22: built into the patch, and seen (harness on the Ally, the actors listed in each scene):
  with it on no talking owl is in Hyrule Field, Hyrule Castle or Desert Colossus, and Lake Hylia's
  and Death Mountain's rides are there; with it off the talks are back. A ride itself was not taken.
