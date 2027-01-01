# zelda3d-revamped (Zelda 3D: Revamped)

Ocarina of Time 3D (USA, 0004000000033500) and Majora's Mask 3D (USA, 0004000000125500) on Azahar
2126.2, as openSU launches it. Azahar data: `~/.local/share/azahar-emu` (mods under
`load/mods/<titleID>/`). ROMs: the player's own dumps, named in `env-assets/local.json`. Third-party mod downloads live in gitignored
`env-assets/downloads/`, never in git; the tools find each by the hash its set names.

- What is installed and why: [docs/mods.md](docs/mods.md). Module map: [docs/codemap.md](docs/codemap.md).
- Plans: [docs/plans/](docs/plans/).
- A part of the games that is to be different is rewritten: our own code replaces the function or screen that owns it, with its state, layout and
  drawing. The game's is not left running while something corrects what it did; a fix that undoes the game every frame is the wrong fix.

## Layout
- `sets/<game>.json`: a game's mod set (textures, global Azahar settings): each third-party
  source by name, where to get it and its SHA-256, never a path.
- `tools/z3dmods/`: the maintainer CLI (`uv run --frozen z3dmods ...`).
- `env-assets/local.json` (gitignored): ROM paths per title ID. `env-assets/downloads/<mod>/`: each
  third-party download in its own folder; a setup unpacks a .zip, .tar or .7z beside it, and a .rar is unpacked by hand (any layout works: sources are found by hash). `env-assets/backup/`: the player's
  Azahar config and data, copied before any change. `decomp/<game>/`: each game's
  decomp as a submodule (`git submodule update --init decomp/oot3d decomp/mm3d`, not recursive):
  guest addresses and RE findings live there, and a finding a change needs is committed to the
  decomp first.

## Commands
- `uv run --frozen z3dmods rominfo <rom.3ds>`: title, remaster version and `code.bin` hash.
- `uv run --frozen z3dmods install oot3d mm3d`: writes the kit (`build/kit`, what the app's setup in
  `app/setup/` takes from this repository) and has the app make the sets in the player's Azahar.
- `uv run --frozen z3dmods run <game> <name> <steps...>`: the player's
  Azahar headless in a Gamescope headless session on the player's data; keys go in as XTest events
  on the player's keyboard bindings, frames and RAM come over Azahar's RPC server, and the player's
  Azahar config is restored afterwards. Steps: `wait:<s>`, `shot:<name>`, `<button>`,
  `hold:<button>,<s>`, `peek:<addr>,<size>`; the rest are listed in `tools/z3dmods/steps.py`
  (`respawn:<entrance>,<room>,<x>,<y>,<z>,<yaw>` puts Link in any room of a scene). `--settings '{"Layout":{"layout_option":1}}'` sets
  global settings for that run only. Output: `scratch/runs/<name>/`.
- `... z3dmods run <game> <name> --harness <steps...>`: the same steps on the harness (the z3d
  app hidden: frame-exact, savestates, watchpoints) on a copy of the player's data;
  `--no-textures` turns the set's textures off; `--host ally` runs the app on the Ally instead of
  here, and can build the sets there too. Runs may go on either machine. Each checkout's app, sets and run folders are mirrored to
  `~/agents/zelda3d-revamped/remote/<checkout folder>` there and the run folder comes back.
  `... z3dmods install <game> --host ally` has the app make the set there,
  taking its turn in that machine's queue (`~/agents/turn.py`) where it has one. The app builds against the pinned Azahar fork's
  core (`"azahar_source"` in `env-assets/local.json`), installed once per revision under
  `azahar-core/` in the shared dependency prefix (`Config.dependencies`); see [docs/app.md](docs/app.md). Rebuild the app: `ninja -C build/app`.
- `... z3dmods play [game]`: the z3d app in a window with the installed sets: its title picker, or
  one game directly; its saves live in `~/.local/share/zelda3d-revamped/` (moved from `z3d-mods/` on first use), apart from standalone Azahar's.
  `... z3dmods shortcut` adds the per-machine desktop shortcut (the picker); `--host ally-player` builds the
  package and installs it in `~/Games/z3d` on the Ally with its own shortcuts (`ally-player` is the
  player's account, for installing and reading files only; `ally` is the agents' account, for builds, tests
  and runs), and refuses while the app runs there; the player's data there stays.
- macOS (Apple silicon): the same checkout builds and plays. Needs Homebrew's `cmake ninja
  sdl3 sdl3_ttf sdl3_image molten-vk vulkan-loader vulkan-headers openssl@3 xz llvm lld librsvg` (the patch is built
  with Homebrew's LLVM, not Apple's clang; glyphs are drawn by rsvg-convert, since Homebrew's
  ImageMagick has no librsvg); the core draws through MoltenVK on the window's
  CAMetalLayer. `z3dmods shortcut` there builds the package and installs it as `/Applications/zelda3d-revamped.app`
  (and removes the old checkout launcher in `~/Applications`). `run --harness` works there
  (hidden window, shots, watches, states); `inputtest` and `run` without `--harness` stay
  Linux-only (Gamescope, XTest).
- `uv run --frozen z3dmods package`: the package for the machine it runs on
  ([docs/plans/packed-app.md](docs/plans/packed-app.md), [docs/plans/all-platforms.md](docs/plans/all-platforms.md);
  "The release" in packed-app is how one is published). Linux: `build/package/zelda3d-revamped` (a folder) and
  `build/package/zelda3d-revamped-x86_64.AppImage`. macOS: `build/package/zelda3d-revamped.app` and `zelda3d-revamped-macos-arm64.zip`,
  runs with no Homebrew. `--windows`, on Linux: the Windows package cross-built with
  llvm-mingw from `~/repo/shared/target-platform` (pinned in `sources.py`; its libraries under
  `~/dev/target-platform`), `build/package/windows/zelda3d-revamped` and `zelda3d-revamped-windows-x86_64.zip`; the app
  is started once under Wine. `--android`, on Linux: the arm64 APK, signed with the product's permanent key, with the NDK in
  `~/.local/share/android` and the libraries of `~/repo/shared/android-port`:
  `build/package/android/zelda3d-revamped-arm64.apk`.
  `--jobs N` sets its ninja jobs.
- `uv run --frozen z3dmods sources`: on a machine without them, clones the checkouts a package is
  built from (the core, Lucent, setup-ui, bug-report, RmlUi, port-assets) at their pinned revisions and
  downloads the AppImage runtime.
- `uv run --frozen z3dmods inputtest <oot3d|mm3d|touch|touch-mm3d|touch-phone|touch-phone-mm3d|touch-ocarina|touch-ocarina-mm3d|touch-name-mm3d|touch-skip|touch-skip-mm3d|touch-mask-mm3d|ocarina-slot|ocarina-slot-mm3d|touch-tabs|touch-tabs-mm3d|touch-picker|resume|resume-mm3d|resume-refused|display-gone|display-gone-mm3d|display-gone-wayland|held-pad|stage|hum|hum-mm3d|picker|options|options-oot3d|slots|slots-small|slots-mm3d|slots-mm3d-small|menus-keys|menus-mm3d|menus-old-mm3d|pause-wide|verbs-mm3d|map-first-mm3d|masks-mm3d|autosave-mm3d|aim|aim-mm3d|aim-fast|aim-smooth|aim-turns|aim-turns-mm3d|aim-stick|aim-stick-mm3d|aim-inverted|aim-inverted-mm3d|fast-forward|fast-forward-phone|notebook-close-mm3d|notebook-close-room-mm3d|aim-gyro|aim-gyro-mm3d|fire|fire-mm3d|camera|camera-mm3d|camera-fast|camera-mq|setup|setup-wrong-dump|setup-archive|menu-pad|first-run|first-run-appimage|interp|interp-off|interp-mm3d|interp-textures|interp-textures-mm3d|interp-turn|interp-turn-mm3d|interp-scenes|interp-scenes-mm3d>`: the
  windowed app's input path with real key, mouse and pad events, off the player's desktop; `picker`
  runs the installed shortcut's Exec line, `first-run` the package `z3dmods package` built. Shots in `scratch/input-test/<scenario>/`.
- `uv run --frozen z3dmods trial <program> --data <user folder> --seconds N -- <arguments>`: a packaged
  or installed app for a while, off the desktop, on a copy of its data. Output: `scratch/trial/`.

Every run a tool, script or agent makes of the app or of Azahar goes through `run`, `inputtest` or
`trial` (their owner is `tools/z3dmods/silent_run.py`): no sound, no microphone, no real gamepad opened,
so none can vibrate. Never write a launch line by hand, for a packaged or copied app either, on any
machine: it plays through the speakers of whoever is in the room.

The OoT3D save in slot 1 is the player's: load it, never save over it. Check
`sdmc/.../title/00040000/00033500/data/00000001/` against the backup after a run.
