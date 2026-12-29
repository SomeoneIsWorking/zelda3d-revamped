---
id: 0145
title: Simulated input stays inside the app, and a file is loaded by the game's own code
status: in-progress
created: 2026-12-29
---

# Simulated input stays inside the app, and a file is loaded by the game's own code

The shared rule since 2026-12-30: no simulated input that can reach another program. No virtual pad or uinput device, no events to the
desktop, no `adb input`. Input inside the product is allowed: the harness's button, stick and touch steps, and the app's test pad,
which SDL makes in the app's own process.

- `z3dmods inputtest` and `updatetest` send their keys to the X server of the headless Gamescope they start, where the app is the only
  program. `Session` refuses any other display before it sends one (`input_test.py`).
- A file is loaded from the title by the game's own load: `z3dmods run --harness <game> <name> load:0 ...`, the REPL's
  `debug file <n>`. OoT3D reads its three files and starts the one asked for (`FileSelect_ReadSlots`, `FileSelect_LoadSlot`), MM3D
  calls `FileSelect_LoadGame` with play's own save buffer (`patch/<game>/debug_tools.cpp`). Seen in both games: the file is played about
  4 s after the boot, then a warp in MM3D. MM3D stops with an error when the file does not exist, as its loader does not look;
  `--card FOLDER` lays a test's saves over the run's copy.

Left: the scenarios of `inputtest` that only walk menus and name no fault a player would notice go.
