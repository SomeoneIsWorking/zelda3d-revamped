---
id: 0145
title: No test or tool presses a button; the app's owners are asked by command
status: in-progress
created: 2026-12-29
---

# No test or tool presses a button; the app's owners are asked by command

The shared rule since 2026-12-30, without exceptions: no test, check or tool simulates a press, a touch or a pointer move. No
virtual pad, no injected key, mouse or touch event, no `adb input`. What a button would start is asked of its owner by a command
of the control channel, and a check waits for the state the product reports, never for a time.

What breaks it here, and goes; none of it is run any more:

- `z3dmods inputtest` (`input_test.py`, `app_keys.py`): X keys, the pointer, the app's test pad and its fingers.
- The app's test pad (`app/src/test_pad.*`, `Z3D_TEST_PAD`).
- `z3dmods updatetest`: walks the Updates page by keys. It needs a command that asks `AppUpdate` for the update.
- The harness scripts' button, stick and touch steps (`harness.py`, `set_inputs.py`, `routes`): a file is loaded and a place
  reached by calls of the game's own functions (the file loader, the scene change), and what a screen does by the function its
  button calls.

Order: the commands for the release checks first (a file loaded, a warp, a menu page opened and closed, the update asked for),
then the scenarios that name a fault a player would notice, on those commands; the rest is deleted.
