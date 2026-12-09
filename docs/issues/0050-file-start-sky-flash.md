---
id: 0050
title: File select's sky flashes after a file's fade
status: resolved
symptom: starting a file fades to black, then one tick shows the file select sky at full brightness, then black again before play
state_items: S001
tags: oot3d,fade,file-select
created: 2026-12-08
updated: 2026-12-09
---

# File select's sky flashes after a file's fade

Found 2026-12-08 by the pauseframe lane, recording every present of A on File 1's Start (Ally
harness, `interp:off` and `on`): after the page fades to black, two presents (one tick) show the
file select sky undimmed with nothing over it, then black until play. Present on main before the
pauseframe fix (`scratch/lanes/pauseframe/before-interp-off-file-sky-flash.png`, presents 67 and
68) and after it (`after-interp-on-file.png`).

## Cause

Our own `topFill` (`patch/oot3d/top_touch_screen.cpp`, 2a873b7), not the game, the widening or the
replay: with the patch off the same presents are black, and they flash with interpolation off
as with it on. File select's main (`FUN_0045D018`) queues the touch screen's fill and then the
top screen's, which `topFill` leaves out while file select is up. On the last tick the touch
screen's update, which runs after the main and before the frame's passes, ends file select
(`active` 0 at 0x431040, then `gameMode` 0), so The One Screen sees it gone at the touch screen's
pass and shows the top screen's own pass alone: the sky, its fill left out. Ordered by write
watches on the fade queue's count, `gameMode`, `active` and the renderer's command word (decomp
docs/file_select.md, "The hand-over to play").

## Fix

`topFill` leaves out only a see-through top fill. File select's fade alpha is held at exactly 1.0
for the two ticks before the hand-over, so the hand-over tick's top fill is opaque and drawn; an
opaque fill under the touch screen's opaque one is black either way, so nothing darkens twice.

## Proof

Ally harness, File 1's page, A on Start, every present recorded with the game mode and `active`
peeked after each (`scratch/lanes/flashmenu/`, `steps.py` and `frames.py`): on main presents 67
and 68 are the undimmed sky (mean 126 of 255) with interpolation off and on
(`proof/fs-main-interp-off-59-72.png`, `proof/fs-main-interp-on-59-72.png`), with the patch off
black (`proof/fs-main-patchoff-59-72.png`). With the fix every present from 65 to 147 is black,
interpolation off and on (`proof/fs-fix-interp-*-59-72.png`), and the fade's presents 0 to 64
read the same as main's, sides and middle alike (`proof/fs-*-interp-*.txt`).
