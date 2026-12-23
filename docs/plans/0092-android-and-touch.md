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
- The setup is the app's own C++ ([setup in the app](setup-in-app.md)), run in-process on a worker
  thread. The APK carries no Python and starts no other program. The patches come prebuilt, as in
  every package.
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
2. The setup on Android: the C++ setup, the folder picker, a set made on the tablet
   that matches the desktop's.
3. Touch: the device, the controls, the menus.
4. Together on the tablet: from a fresh install to play in both games, by touch and with a pad; its
   pace measured; then the APK on a release.

## Progress

- 2026-12-22, part 3, first version (built on Linux; not yet run in a game): `HostDevice::Touch`,
  contacts owned by Lucent's `touch::Router` (what `shared/touch-ui` itself composes; its own fixed
  controls do not fit a HUD that is the buttons), a `touch` place for each button in both games'
  `hud.toml`, taps in the menus, a `variants/touch` texture set, and fingers in the input test.

- 2026-12-22, part 3, on the Ally: both games go from the title to play by touch, and MM3D puts an item
  on a slot. Confirm, back and skip stay off file select and off a room's change; the input test's
  `touch` scenarios press everything play has (written, not yet passed).

- 2026-12-22, part 3: rebased onto the setup in C++; the touch variant's images are made by
  `app/setup/imaging` (`Prompts::touch`), and OoT3D's BACK gets an arrow over its letter there.

- 2026-12-22, part 3: on the Ally in a window, by touch: both games' whole `touch` scenario, both
  ocarinas, both single-screen menus, the title picker and MM3D's naming pass. MM3D's item screen
  lifted a tapped item instead of selecting it and OoT3D's ocarina did nothing with taps on the top
  screen; both now take them, and MM3D's single-screen menus name no key or button on touch. MM3D's
  ocarina notes carry the marks its songs are written in. OoT3D's still carry pad letters, as its song
  list does, while its Songs tab shows the marks. Left: the tablet, and a phone.

- 2026-12-23, part 3: a song tapped in OoT3D did not play, as The One Screen dropped touched notes; the
  patch now passes them on (built, not yet run in a game). At a phone's density OoT3D's layout is good;
  its `touch-phone` run stopped at the camera check, which looked before the camera was still and now
  waits (not yet rerun). To run once the Ally is back, with the sets built anew: `touch-ocarina`,
  `touch-ocarina-mm3d`, `touch-phone`, `touch-phone-mm3d`, `touch-picker`, `touch-name-mm3d`, `touch`,
  `touch-mm3d`, and for pad and keyboard `slots`, `slots-mm3d`, `menus-keys`, `aim-stick`.
