---
id: 0049
title: The menus lose presses shorter than a frame
status: resolved
symptom: in the options (and the other app menus) an arrow or A tapped while the menu draws slowly does nothing
tags: app,input,menus,input-test
created: 2026-12-08
updated: 2026-12-08
---

# The menus lose presses shorter than a frame

Found 2026-12-08 (Fedora desktop) when `inputtest debug` failed after the rebase onto the Debug
category: "the app did not log 'options: category ' within 5s". Each run lost a different arrow
press (a Down in the categories, the Right into Debug, the Down to Time); `debug-mm3d` the same.

Cause: the app's menus see a press as a rise in what `PadInput::readHost` reads as held, once a
menu frame, and readHost reads the keyboard's state after `GameWindow::pump` has taken every
event. A press that goes down and up between two reads is never seen held. The menu's frames are
slow over the game (100 to 1100 ms a frame measured on a loaded desktop, the first ones after the
menu's renderer takes the window's surface the slowest), and the tests' taps are 150 ms. A second
press landing in the read after one that showed the first held merges with it, so it is lost too.

## Fix (2026-12-08)

`GameWindow::pump` tells `PadInput::wentDown` each key and pad button that goes down (not a
repeat). readHost reads a menu button pressed when it is held now or went down since the last
read, and one that went down again while the last read showed it held is shown let go for a read
and pressed on the next (`PadInput::shownMenu`), so every menu that compares a read with the one
before it sees each press once.

Proof (Fedora, windowed, on a desktop at load 10 to 28 from other work):
`scratch/lanes/openissues/proof/debug/`. `debug` passes with the latch alone, two Down taps logged
as caught between reads (`debug-1-gamescope.log`), and Load state loads ("debug: state loaded").
`debug-mm3d` with the latch alone lost a press merged with the one before it (`debug-mm3d-t2`);
with the held-back press every menu step lands, each one held back logged (`debug-mm3d-t3`). That
run stops later at Refill, refused because Termina Field's arrival cutscene still played: the game
ran at 0.75 speed on the loaded desktop. It is not a menu fault.

With the commit's build: `debug-mm3d` passes (`debug-mm3d-4`: every menu step, the second warp
refused then taken, the state saved and loaded); `debug` passes (`debug-t`, Load state "debug:
state loaded"); `slots` and `oot3d` pass (`slots-final`, `oot3d-final`). One `debug` run between
them (`debug-final`) stopped at a Warp page row: the app logged nothing for the 5 s after a Down
with the desktop at load 15 to 17, and the next run passed.
