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

## Done

- A file is loaded from the title by the game's own load (2026-12-30): `z3dmods run --harness <game> <name> load:0 ...`,
  the REPL's `debug file <n>`. OoT3D reads its three files and starts the one asked for (`FileSelect_ReadSlots`,
  `FileSelect_LoadSlot`), MM3D calls `FileSelect_LoadGame` with play's own save buffer (`patch/<game>/debug_tools.cpp`). Seen in
  both games: the file is played about 4 s after the boot, then a warp in MM3D. MM3D stops with an error when the file does not
  exist, as its loader does not look; `--card FOLDER` lays a test's saves over the run's copy.
