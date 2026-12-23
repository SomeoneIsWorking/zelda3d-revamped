---
id: 0107
title: "The app finds and installs its own new versions"
status: planned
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
4. The release workflow attests its packages. The signing tool refuses a file no workflow of this repository built, and
   the Windows zip is built on the maintainer's machine today: it has to be built by the workflow first.
5. A local check that updates a copy from one test version to the next (`tools/local_release.py`), on Linux and under
   Wine, with saves, settings, mods and sets compared before and after. A kept build folder remembers a test's
   key and version: the release's build is made fresh, and the package is checked for the real public keys.
6. The first release with it, then one after it that a real copy updates to from the public page.
