---
id: 0097
title: "A button held as a pad connects is a press"
status: resolved
symptom: "the title picker starts a game by itself as it opens"
state_items: S008, S012
tags: input,picker,tests
created: 2026-12-22
updated: 2026-12-23
---

# A button held as a pad connects is a press

Seen 2026-12-22 (Fedora, `inputtest stage`): the picker picked OoT3D 8 ms after it opened, before the test had
pressed anything. Another program's virtual pad was there with A held.

Cause: a pad is opened by its SDL event, in the picker's first poll, so what it holds was not in the state the
picker starts from; the next read took it for a press. The input tests also opened every pad of the system, so
another program's presses reached them; one that holds a button hides the test's own presses of it.

Fix: `PadInput` keeps, for each pad, the buttons held as it came, and reads them as up until they are let go
(`HostPad`). With `Z3D_TEST_PAD` it opens the test's own virtual pads alone.

Seen after it (Ally, five foreign pads connected): `slots` and `setup-wrong-dump` open the test's pad alone, and each
press of it is read. `slots` also left the unpaced scenarios: at two to four times the speed a 0.2 s push of the stick
moved the cursor several cells.

Shown 2026-12-23 (Ally): `inputtest held-pad` connects a pad to the picker with A already down (the test pad's
`/attach?held=`). The app logs the held button, picks nothing for three seconds nor as A is let go, and picks on
the next press. `stage` passes too; it now starts the checkout's app, not the installed shortcut.
