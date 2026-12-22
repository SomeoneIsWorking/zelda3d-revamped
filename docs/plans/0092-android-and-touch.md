---
id: 0092
title: Android, played by touch
status: in-progress
created: 2026-12-22
updated: 2026-12-22
---

# Android, played by touch

Both games on an Android tablet or phone, set up in the app from the player's own dumps and played by
touch, with a pad taking over when one is used. Asked for 2026-12-22; the test device is the
tablet (arm64, Android 12, Maleoon 910: Vulkan 1.2, no BC textures, no logic op, 12 GB). It is slice 3 of
[every platform](all-platforms.md).

## Design

### The app
- The same C++ app as `libmain.so` under SDL's activity from `shared/android-port`, with the core
  built by the NDK into its own per-revision prefix like every other target. One APK, arm64-v8a.
- The player's data lies in the app's own external files folder, laid out like the desktop's user folder.

### The setup
- The Python setup is carried, not rewritten: CPython has supported Android since 3.13. The
  interpreter ships as an executable in the APK's native library folder, the one place Android lets
  an app run a program from, so `ToolProcess` starts it as on a desktop. The standard library, our
  tools, numpy and Pillow (both cross-built with only what we use) are unpacked from the APK's assets once
  per version. The patches come prebuilt, as in every package.
- This replaces the condition in [setup in the app](setup-in-app.md) that Android waits for the C++ rewrite.
- The player picks the folder that holds their dumps through Android's own folder picker.

### Touch
- `HostDevice` gains Touch: the last device used decides what is drawn, as the pad and the keyboard
  do now. A touch brings the controls up and a pad hides them; there is no setting.
- In play the HUD is the buttons: `hud.toml` gets a touch layout whose rings lie under the thumbs, with
  the action's word, the items and their counts in them, so nothing is drawn twice. The left
  side holds a stick that appears where the thumb lands; dragging the free right side turns the
  camera. Attack, action, target, shield, view, the item slots and Menu are all there.
- Contacts are owned as in `shared/touch-ui`: a touch that begins on a control stays its own,
  several at once.
- Pause screens, the options, file select and the picker take taps where the mouse clicks today.
- Sizes are physical (from the display's density) and stay inside the safe area.

## Parts

1. The app and the APK: the core and the app for arm64, the activity, `z3dmods package --android`, a boot
   to play on the tablet with a set copied there.
2. The setup on Android: the interpreter, its wheels, the folder picker, a set made on the tablet
   that matches the desktop's.
3. Touch: the device, the controls, the menus.
4. Together on the tablet: from a fresh install to play in both games, by touch and with a pad; its
   pace measured; then the APK on a release.

## Progress
