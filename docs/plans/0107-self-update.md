---
id: 0107
title: "The app finds and installs its own new versions"
status: done
created: 2026-12-24
---

# The app finds and installs its own new versions

Asked 2026-12-23, for every port: look for a newer release and install it when the player says so. It goes into the
release after v0.11.1, with the shared module `self-update` (its README and plan 0001); Benefactor is the model.

What the player gets, in the app's options menu and in its look: a quiet line that a new version is out, what is new
in it, an action that updates, and a switch for the automatic check. Nothing during play.

Steps:

1. The module pinned beside the other shared ones (`tools/z3dmods/sources.py`, `app/CMakeLists.txt`): `startup()`
   first in `main`, `confirm_started()` once the picker or a game shows, `relaunch()` last.
   target-platform's import audit takes `winhttp.dll` from its commit `1d77f23` on: move its pin, and a kept
   `build/deps/target-platform` checkout, with it.
2. The rows in the options menu.
3. What an update may replace on Windows: only the package's own files. The player's data must never carry the name of
   one. The package is several program files, so a power cut while they are moved can leave a mix; plan 0001 says
   what then happens. Fewer program files would shorten that moment.
4. The release workflow attests its packages; the Windows zip is built on the maintainer's machine through the signing
   tool, which takes it as `--built-here`. Building it in the workflow too would be nicer, and is not needed.
5. A local check that updates a copy from one test version to the next (`tools/local_release.py`), on Linux and under
   Wine, with saves, settings, mods and sets compared before and after. A kept build folder remembers a test's
   key and version: the release's build is made fresh, and the package is checked for the real public keys.
6. The first release with it, then one after it that a real copy updates to from the public page.

Progress:

- 2026-12-24: steps 1 to 5 are in. `z3dmods updatetest linux` and `updatetest windows` (Wine) build versions 1.0.0 and
  1.1.0 with a test key and take the older one to the newer from the options menu: the new version runs in the old one's
  place, its files are the new package's, and the folders, window mode, options, mods and save are unchanged. The
  picker says a version is out in a line at its top; the look, the switch and the news are under Options, System,
  Updates. `package.check_updates` refuses a package without the real public keys.
- On Windows an empty hidden lock folder stays beside the program until the next start, which removes it.
- The first package of v0.12.0 crashed on the Ally as it asked GitHub (`free(): invalid pointer`), and was not published:
  the core's library exports the LibreSSL built into it, which the app uses, and the system's libcurl, loaded for the
  request, found those functions instead of its own OpenSSL's. The core's symbols now carry a version (fork `531531f09`,
  `src/core_package/azahar_core.map`), which libcurl's do not match. The local update test asks over plain HTTP and
  cannot show this; `inputtest first-run-appimage` asks GitHub itself.
- 2026-12-24, v0.12.1 is public and signed. A copy that says it is 0.11.9 and holds the real keys (`z3dmods package
  --test-version 0.11.9`) updated itself to it from the public page, on Linux and under Wine (`updatetest --live`), with
  the player's files unchanged. v0.11.1 and earlier have no updater, so their players download it once by hand.
- GitHub answers 60 questions an hour for a whole network without an account; past that the page says to try later.
- 2026-12-25: the macOS apps up to v0.14.0 cannot update themselves, being built as a developer's (0123, fixed for the next
  release); `updatetest macos`, the try on a Mac, passes since.
- Not shown: a real Windows PC; a Mac from the public page.
