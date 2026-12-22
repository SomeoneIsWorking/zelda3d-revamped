---
id: 0098
title: "OoT3D: the ocarina screen takes no button"
status: investigating
symptom: "with the ocarina out, RB does not open the song list and A does not quit"
state_items: S001, S012
tags: oot3d,ocarina,input
created: 2026-12-22
updated: 2026-12-22
---

# OoT3D: the ocarina screen takes no button

Found 2026-12-22 on the Ally by `inputtest slots`, run paced: the D-pad's Down brings the ocarina out with its
prompts (A Quit, RB song list), then RB, A and B do nothing; the ocarina is still out a dozen seconds later. A probe
in `PadInput::readHost` shows each of them held about 0.15 s in what the app hands the core (RB `0x8000`, ZR; A `0x1`;
B `0x2`), so the press is lost past the app. Four runs of four. The same scenario's shots of 2026-12-10 (Fedora) show
RB opening the list and the song played, so a change since then did it.
