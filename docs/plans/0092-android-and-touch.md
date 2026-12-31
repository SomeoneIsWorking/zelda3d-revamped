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
- The setup is the app's own C++ library (`app/setup/`, [setup in the app](setup-in-app.md)), run in the
  app on a worker thread. There is no Python in the APK. What the setup reads from us is the kit
  (`z3dmods kit`), an asset unpacked into the app's own folder once per package.
- Its downloads and archives need zlib (the NDK's), OpenSSL, liblzma and FreeType, all from
  `android-port`'s prefix.

### The player's folders
- The player picks the folder of their dumps, and that of their mod downloads, in Android's own folder picker.
  The grant is kept across runs. The picker refuses `Download` itself and takes a folder inside it.
- A chosen folder's path is `content://chosen/<dumps|mods>`, the same in every run, and its files lie under it.
  Nothing is copied. Each open asks the document provider for a descriptor of its own, since Android refuses to
  open one a second time through `/proc/self/fd` (EACCES, seen on the tablet).
- `app/src/chosen_folders.hpp` owns the question and the paths. The setup opens and lists such files through
  `app/setup/base/player_storage.hpp` alone, and the core through its own Android storage code, which goes by
  the path. `ChosenFolders::open()` comes before `PlayerFiles` is made.
- In a chosen mods folder only archives count. The app unpacks them into its own folder.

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
2. The setup on Android: the kit in the APK, the setup's libraries for arm64, a set made on the tablet that
   matches the desktop's.
3. Touch: the device, the controls, the menus.
4. Together on the tablet: from a fresh install to play in both games, by touch and with a pad; its
   pace measured; then the APK on a release.

## Progress

- 2026-12-22: the Azahar fork's core builds for arm64 (its branch `android-core`).
  It runs on native paths, and holds the window only while it presents, since Android lets a window have one
  producer and the picker draws on the same one.
- 2026-12-22: written: the app as `libmain.so`, its release of the window when Android puts
  it away, the player's folders, and `z3dmods package --android`.
- 2026-12-22: the APK carries the kit in place of the tools and `prebuilt/`; `android-port` builds liblzma beside
  OpenSSL and FreeType (its `lzma` capability). The setup library and Lucent's archives and downloads compile for
  arm64 with `-fexperimental-library`, which the NDK's libc++ needs for `std::jthread`.
- 2026-12-22: `z3dmods package --android` builds the APK (65 MB, arm64 alone, 16 KB pages, debug-signed). It
  runs on the tablet: the picker over OoT3D's live stage, the title with the set's textures, a file made with a
  touch on the name keyboard's OK, the opening and the item screen, by the test pad. No crash. The set and the
  dump were copied there from the PC.
- 2026-12-22: the tablet's GPU takes 16 vertex inputs and the lawn and the ivy need 18, so it draws neither.
- 2026-12-22: a debug build takes `am start --esa z3d.args <words>` in place of the picker's command line and
  `--esa z3d.env <NAME=value>` as its environment (`Z3D_SILENT=1`, `Z3D_TEST_PAD=1`).
- 2026-12-22: the fork's change holds on the desktop, in a hidden KWin on the Ally with OoT3D: three window sizes, full
  screen on and off, the options over the game and back three times (a resize and a full screen switch under them),
  and quitting. The core was `android-core` before its rebase onto `6f4890e81`.
- 2026-12-22: on the tablet, a chosen folder's files open through the document provider with the grant of an earlier
  run: a read, a seek to 5 GiB, and two descriptors on one file with positions of their own.

- To do, part 2: on the tablet, a folder chosen in the app, a set made from it there, and the game started from that set.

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
- 2026-12-25: built with android-port's toolchain file and its shared prefix (179b673): function names and lines only as debug
  information, and Gradle gets stripped libraries. `build/android` 3.2 GB -> 0.55 GB, the core's build 4.9 GB -> 1.5 GB; 935 s from
  nothing, core included. `zelda3d-revamped-arm64-libmain.so` beside the APK reads that APK's crashes (`ndk-stack`): keep it with
  each one given out. Not started on a device yet.
- 2026-12-31: the package is a release build signed with the product's own permanent key (android-port's `android_signing.py`), so an
  installed copy takes later updates. `z3dmods package --android --debuggable` makes one with the same key that takes z3d's arguments
  over adb, for tests on a device. A copy signed with the SDK's debug key has to be uninstalled once, which deletes its data: saves are
  moved by hand on the test devices; no such copy was ever published. Left before it is on a release: the phone run of 0139's last change,
  and a first install from the signed package.
- 2026-12-31: `release.yml` has an Android job: unsigned packages, attested, kept as the run's artifact `android-unsigned` and never put on the
  release by the workflow. `android_signing.py zelda3d-revamped UNSIGNED.apk zelda3d-revamped-arm64.apk --repository ... --commit ...` signs the
  one GitHub vouches for, here, and it is uploaded to the draft by hand. `only_android` builds it alone, with the testing package.
