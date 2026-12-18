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
  on a hosted Apple-silicon runner (`macos-15`, Homebrew's libraries), since the Mac is not
  reachable from the Linux session that tags; the user asked for it on every release, 2026-12-18.
- Windows: cross-built on Linux (slice 2), attached to the tag's release from the maintainer's
  machine after a Wine smoke run (`zelda3d-revamped-windows-x86_64.zip`).
- Android: never built. Azahar's core runs on Android upstream; our frontend is SDL3, which has an
  Android backend. The setup runs as Python beside the app (plans/packed-app.md), which Android
  cannot carry, so the install needs a native path there.

## Slices
1. macOS `.app`: built (`tools/z3dmods/package_mac.py`, `z3dmods package` on a Mac): the package
   folder in `Contents/Resources`, Homebrew's libraries, the core and the Vulkan loader with
   MoltenVK's ICD in its `lib/` named `@rpath/<file>`, ad-hoc signed, `zelda3d-revamped-macos-arm64.zip`.
   Shown on the Mac with no Homebrew on PATH: no Homebrew mapping in the running app, OoT3D's set
   made from the dump, OoT3D at 59.8 presents and 29.9 ticks a second. The Mac session builds it.
2. Windows `.exe`: cross-built on Linux (`z3dmods package --windows`, `tools/z3dmods/package_windows.py`)
   with llvm-mingw and the libraries from `shared/target-platform`; never on hosted CI (release
   skill). `zelda3d-revamped/` holds the launcher `zelda3d-revamped.exe` (`app/launcher/windows_launcher.cpp`) and
   `bin/z3d.exe`, which links the core, SDL3, SDL3_ttf, SDL3_image, FreeType and the C++ runtime
   statically and imports only DLLs Windows ships (target-platform's `audit-windows`), beside uv's
   Windows CPython with Windows wheels; zipped as `zelda3d-revamped-windows-x86_64.zip`. On Windows the core is
   one static archive (`AZAHAR_CORE_STATIC`, the fork's `core_package_static.cmake`): a DLL holds
   at most 65535 exports and the core has 92208. The app ends on the console's events
   (`term_signal_windows.cpp`) and hands paths to SDL and the core as UTF-8 (`lucent::text::utf8`).
3. Android `.apk`: an SDL3 Android activity around the same app, the core's Android build, Vulkan;
   the setup run natively (the install's rules in C++ only where Python cannot go, one owner each),
   and the touch layer: the 3DS buttons and sticks drawn over the game, multi-touch, hidden while a
   controller is in use and shown again on the next touch.
4. The release: one tag builds all four and attaches them; the release notes name each file.
   Now: the tag's workflow builds and attaches Linux and macOS, each skipped when the release
   already holds its file; Windows is built here and attached with `gh release upload`.
