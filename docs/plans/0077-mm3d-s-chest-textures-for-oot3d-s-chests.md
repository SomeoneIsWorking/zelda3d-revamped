---
id: 0077
title: "MM3D's chest textures for OoT3D's chests"
status: done
created: 2026-12-18
---

# MM3D's chest textures for OoT3D's chests

Asked for 2026-12-18 (Fedora, MM3D): `<user>/bug-reports/20261218-211544`.

The report suggests using MM3D's chest textures to settle OoT3D's chests, and possibly other things (issue chest-textures).

## Design

The two games' textures are laid out differently, so MM3D's cannot go on OoT3D's chest as it is. Both
chests are the same model, though (`tr_box`: a lid and a body with the same pivots, axes and size).

- At install (`tools/z3dmods/chests.py`, the set's `chests`) OoT3D's treasure chest, small and big,
  takes the lid, the body and the texture of MM3D's brown chest, from the player's own MM3D dump, and
  the image of it from the player's MM3D texture pack. Its material stays OoT3D's, so it opens, fades
  and shines as before.
- The boss key's chest stays OoT3D's: neither pack redraws the fancy ones.
- Without that MM3D dump, or with OoT3D's pack but not MM3D's, the chest stays as it is
  (issue chest-textures' corrected image); the install says so. The app finds the dump beside
  OoT3D's in the same folder.

## Progress

- Built 2026-12-22 and drawn offline beside the old one: lid and body in place, every face outward.
- Seen in the game 2026-12-22 (harness on the Ally), in the Deku Tree: closed, opening and open.
