---
id: 0018
title: Every platform, every milestone
status: in-progress
created: 2026-11-19
updated: 2026-12-18
---

# Every platform, every milestone

The user asked for a GitHub release on every milestone, on every platform possible: macOS (.app),
Linux (.AppImage), Windows (.exe) and Android (.apk), with touch controls on Android when no
controller is in use (hotswapped). The rules are the `release` and `android` skills.

## Where each platform stands
- Linux: released on every tag (`zelda3d-revamped-x86_64.AppImage`, before v0.8.6
  `z3d-x86_64.AppImage`; `z3dmods package`, `.github/workflows/release.yml`).
- macOS: the self-contained `.app` (slice 1). A tag's workflow builds `zelda3d-revamped-macos-arm64.zip`
  on a hosted Apple-silicon runner (`macos-26`, Homebrew's libraries), since the Mac is not
  reachable from the Linux session that tags; the user asked for it on every release, 2026-12-18.
- Windows: cross-built on Linux (slice 2), attached to the tag's release from the maintainer's
  machine after a Wine smoke run (`zelda3d-revamped-windows-x86_64.zip`).
- Android: in work ([0092](0092-android-and-touch.md)). The setup is the app's own
  ([0030](setup-in-app.md)), the same on every platform.

## Slices
1. macOS `.app`: built (`tools/z3dmods/package_mac.py`, `z3dmods package` on a Mac): the package
   folder in `Contents/Resources`, Homebrew's libraries, the core and the Vulkan loader with
   MoltenVK's ICD in its `lib/` named `@rpath/<file>`, ad-hoc signed, `zelda3d-revamped-macos-arm64.zip`.
   Shown on the Mac with no Homebrew on PATH: no Homebrew mapping in the running app, OoT3D's set
   made from the dump, OoT3D at 59.8 presents and 29.9 ticks a second. The Mac session builds it.
2. Windows `.exe`: cross-built on Linux (`z3dmods package --windows`, `tools/z3dmods/package_windows.py`)
   with llvm-mingw and the libraries from `shared/target-platform`; never on hosted CI (release
   skill). `zelda3d-revamped/` holds the app, `zelda3d-revamped.exe`,
   which links the core, SDL3, SDL3_ttf, SDL3_image, FreeType, OpenSSL, xz, zlib and the C++ runtime
   statically and imports only DLLs Windows ships (target-platform's `audit-windows`); zipped as `zelda3d-revamped-windows-x86_64.zip`. On Windows the core is
   one static archive (`AZAHAR_CORE_STATIC`, the fork's `core_package_static.cmake`): a DLL holds
   at most 65535 exports and the core has 92208. The app ends on the console's events
   (`term_signal_windows.cpp`) and hands paths to SDL and the core as UTF-8 (`lucent::text::utf8`).
3. Android `.apk`: an SDL3 Android activity around the same app, the core's Android build, Vulkan;
   and the touch layer: the 3DS buttons and sticks drawn over the game, multi-touch, hidden while a
   controller is in use and shown again on the next touch.
4. The release: one tag builds all four and attaches them; the release notes name each file.
   Now: the tag's workflow builds and attaches Linux and macOS, each skipped when the release
   already holds its file; Windows is built here and attached with `gh release upload`.
