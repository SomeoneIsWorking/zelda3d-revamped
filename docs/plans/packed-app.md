---
id: 0026
title: Packed app (harness as the product)
status: in-progress
created: 2026-11-12
updated: 2026-12-05
---

# Packed app (harness as the product)

The user prefers a packed app: it allows hotswap and a per-game options menu. The harness itself
becomes an app with its own menu, shipped as an app plus mods rather than a libretro core. For
licensing, licensed mods are not shipped; the app supports them through compatibility layers, and
the user's own installation has them.

## What it is
A windowed app grown from `harness/`: it loads the Azahar core from our fork, runs one game, and
owns a per-game options menu (cutscene skip, quick text, layout, texture set) with hotswap of our
own patches and of texture packs.
- Single screen (MM3D first) is the app's: it owns the presented frames and the input, so it draws
  the bottom-screen UI on the top screen and maps input to it, written from facts (mm3d-decomp,
  Project Restoration and DekUI as evidence). No Qt.

## What ships and what does not
- Ships: the app, our MIT patches (`patch/`), and loaders that apply third-party mod formats
  (`code.bps`/`code.ips` with exheader, LayeredFS romfs, Azahar texture packs, legacy and new hash).
- Does not ship: third-party mods (The One Screen, Project Restoration, Omni Xbox UI, Henriko
  textures) and no game data. The player points the app at their own copies; the loaders check each
  one against the hashes in its set.
- The user's own install keeps all current mods: the app reads the same sets `z3dmods install` uses.

## Licensing facts
- The user wants no restrictions, and an app running the Azahar core underneath. The app loads the Azahar core (GPL-2.0-or-later) in process, so a
  distributed build is a combined work under the GPL: it ships with the full source. Our own files
  stay MIT. GPL mods (DekUI, Project Restoration) are evidence only; their code is never copied.
- Third-party mods without a permissive license are never redistributed; the compatibility loaders
  avoid that by applying mods the player already has, not by bundling them.

## Status (2026-11-14)
- Built: the app (docs/app.md), the per-game options menu, and hotswap of our patch and of the
  texture pack in a running game (`app/src/mod_swap`, docs/app.md "Hotswap"; F5, F6 and F7 in the
  window).
- The loaders that exist are the core's: `exheader.bin`, `code.bin`, one `code.ips` or
  `code.bps`, `romfs/` and its layers, texture packs of either hash. The app adds none of its
  own; hotswap reuses the core's loader and IPS reader.
- Each set names the SHA-256 of every third-party input it reads (`"sha256"` under `base` and
  `textures`; a folder's is the digest of its file listing, `app/setup/formats/source_check`), and
  the setup refuses a copy that differs before it touches the install. Shown: a file added
  to the MM3D pack's folder stops the install and leaves the installed set as it was.
- The base mod is baked by the setup (`app/setup/install/code_layer`: the base patch into `code.bin`,
  ours on top as `code.ips`). What a setup makes from the player's files is more than that bake: the
  stepped rooms, the menu textures, the grown exheader and the check of every hook's original word.
  All of it is made of game data, so none of it can ship prebuilt.

## The installer
The user asked for an installer that sets everything up from their own files: the app plus
mods, no licensed mods shipped. Up to v0.9.0 a package carried the Python tools and a Python to run
them. Since 2026-12-22 the app makes the sets itself, in C++, and no package holds Python
([setup-in-app.md](setup-in-app.md)).

### Slices
1. Built: the picker sets up a game whose set is missing.
2. Built: the installer reads the player's own mod downloads, found by the set's hashes; a
   missing or different one is named on the setup screen with where to get it.
3. Built: our patch ships prebuilt, so the player's machine needs no ARM compiler.
4. Built: the package folder (`z3dmods package`), installed on the Ally by
   `z3dmods shortcut --host ally`.
5. Built: the first run asks for the player's folder in the window (one for dumps and mods, 0131).
6. Built: the menu textures' glyphs ship drawn, so a setup needs no ImageMagick.
7. Built: a set made by another package is made again.
8. Built: the AppImage of the package folder.
9. Built: a setup with nothing in the mods folder: the base mods downloaded, no texture pack
   (asked for in GitHub issue 1 on 2026-12-17).

### The picker's setup
- `app/src/set_install`: a game wants a setup when its options manifest
  (`Azahar/load/mods/<title id>/z3d-options.json`) is missing from the user folder, or names
  other inputs than the kit does ("A set made by another package" below). It runs `setup::setUp`
  on a thread of its own.
- The picker's bottom line for such a game reads "A  Set up from the game", or "A  Set up
  again for this version". A opens a screen of its own, "Setting up <title>" over the setup's
  stage; when it ends with the set in place the game boots with its options read again,
  otherwise the screen says "Setup failed" over the refusal until A.

### How long a setup takes
User, 2026-12-14, after a first start on the Ally: the setup ran far too long, and one should take
about 30 seconds at the most. The rooms (stairs, ivy, lawn, ground fades and textures) were built
one after another on one core: 5 minutes 40 on the Ally's OoT3D. Asked whether it could be done
ahead of time, the answer was that the rooms come from the player's dump and never ship (a set's
diffs could, if the user allows it). What was done instead, 2026-12-15:
- The work was spread over every core and its hot loops made cheaper: 26.2 s for OoT3D on the Ally.
- In C++ (2026-12-22, the maintainer's machine): 23.4 s for OoT3D and 30.7 s for MM3D, most of it the
  menus' images; the rooms take 4.4 s and 2.5 s.

### The first run
- The app lists the dumps in the folder `<user>/folders.json` names. With none
  (no file yet, an empty or unplugged folder) the picker
  shows a box with question marks for each game, which asks for the folder (0152): one folder for dumps and
  mods (0131), in the system's folder
  window, or where there is none a list on the screen, which a pad, the keyboard or the mouse walks
  (0129). No terminal.
- `setup::PlayerFiles` takes the answer: a folder without the dump is refused, any other
  kept in `folders.json`; one with mods alone is kept beside it (0131).
- `zelda3d-revamped --roms <folder> --mods <folder>` still sets them from a terminal, for a maintainer.
- The picker's options have "Games folder", which asks again and shows
  the folder set now; dismissed, it keeps it.

### The player's mod downloads
- A set names each third-party source by what it is, where to get it and its SHA-256 (`"from"`
  and `"sha256"` under `base` and `textures`), never by a path. The setup looks through
  the player's folders for them: the base mod is the folder holding the set's code patch whose every
  entry has the set's digest, the texture pack the folder named after the title ID with the
  set's digest. Of the archives there the ones that hold a source are unpacked into
  `<user>/unpacked` first (0131).
- The folder is `env-assets/downloads` in a checkout, and in a package the one the player
  chose (`"roms"` in `folders.json`, and `"mods"` for a second one).
- Nothing in it is needed. A base mod the folder has no right copy of is downloaded from where
  its authors publish it (`app/setup/formats/mod_download`, `base.download` in the set: The One Screen's files
  from its repository at the set's commit, Project Restoration's release `.7z`) into `<user>/downloads/<title id>` and checked by the
  same hashes. A set made without a texture pack draws the menu edits on the game's own
  textures, four times their size, with Azahar's names for a pack without a config.
- A `.7z` packed with LZMA or LZMA2 alone is unpacked too; a `.rar`, or a `.7z` with filters,
  is named for the player to unpack.
- Refusals are written for the player: a file that is not a decrypted dump, a dump of another
  revision ("It needs Majora's Mask 3D (USA) (Rev 1)"), a mod that is missing, a mod with a
  file that differs.

### The prebuilt patch
- A set says where its patch's payload starts (`"payload"`: the page after the base mod's
  `.bss`); the install refuses a base exheader that leaves another address.
- The kit carries each patch built for that address (`prebuilt/<game>/code.ips` and `hooks.json`,
  the payload's range and the base code each hook replaces); the setup checks every hook's word
  against the player's baked code.
- The setup needs guest names from the decomp, which a package does not carry: the kit has
  `prebuilt/<game>/symbols.json`, the decomp's functions, globals, field offsets, sizes and defines.
  Both decomps are public.

### The drawn glyphs
- The menu textures' button prompts are port-assets' SVG drawings, which ImageMagick draws at 1024
  pixels into the kit (`prebuilt/glyphs/`, `glyphs.py`) and the setup scales down. The player's
  machine reads no SVG.

### A set made by another package
- `set_inputs.py` digests what of ours a set is made from: the kit, with the app's key bindings
  (`z3d --keys`), which the text's key caps are drawn from, and the setup's own source. The kit's
  options manifest holds it as `"inputs"`, and so does each set made from it.
- The picker compares the two (`SetInstall::state`): a set with another digest, or none, reads "A  Set
  up again for this version" and A makes it again over the old one. The saves are not touched.

### The package
`z3dmods package` makes `build/package/zelda3d-revamped` (`tools/z3dmods/package.py`, 86 MB) and
`build/package/zelda3d-revamped-x86_64.AppImage` (33 MB):
- `zelda3d-revamped`, the app, which finds the rest beside itself (`app/src/package_files`); `lib/`: the
  core and every library the app links (SDL3, SDL3_ttf, SDL3_image, freetype, harfbuzz, png, OpenSSL,
  xz and what they need) but the C and C++ runtimes. Vulkan is the desktop's loader, which the core
  opens itself;
- `kit/` (`tools/z3dmods/kit.py`), `assets/` (port-assets' sets and key typeface), `fonts/` (the
  menus'), `LICENSE`;
- `SOURCE.txt`, the GPL's source: the commit of this repository and of every checkout the build
  was made from (`tools/z3dmods/sources.py`: the core, Lucent, setup-ui, RmlUi, port-assets),
  marked "with uncommitted changes" where a checkout's tracked files differ from it;
- `licenses/`: the core's GPL and the licences its externals carry, Lucent's, setup-ui's and
  RmlUi's, the SDL libraries' as the image installed them, each other library's Ubuntu
  `copyright` file (by the package that owns the file), and a `README.txt` that says which is which;
- `AppRun` (a link to the app), the desktop entry and the icon, which make the folder an AppDir.

The two forms are the same files:
- The folder keeps the player's data in `user/` inside it when that exists, so one folder
  holds everything (the Ally's install, which `z3dmods shortcut --host ally` updates with
  rsync, sending only what changed).
- The AppImage is the folder as a squashfs image behind the AppImage runtime
  (`AppImage/type2-runtime` release 20251108, pinned by SHA-256, kept under
  `<dependencies>/appimage-runtime/`): one file to download and start. It is read-only, so the
  player's data is `~/.local/share/z3d`. It needs FUSE on the desktop (fusermount3), or
  `--appimage-extract-and-run`.

The app and the core in it are built in a container (`packaging/Containerfile`,
`tools/z3dmods/build_container.py`; podman), so the package runs on desktops older than the
maintainer's:
- The image is the shared Ubuntu 22.04 one (`ubuntu-build-image`: Clang 20, libc++ 20, CMake 3.31) with SDL3,
  SDL3_ttf and SDL3_image on it, built from tarballs pinned by SHA-256. It is tagged by the hash of both
  recipes and built once.
- The checkout, the core's source and the shared checkouts (Lucent, setup-ui, RmlUi) are
  mounted at their own paths; the core's prefix is `<dependencies>/azahar-core/<revision>-
  clang-ubuntu22.04`, the app's tree `build/package-app`. The checkout's own build
  (`build/app`) is not what a package holds.
- The libraries in `lib/` are the ones the app links there, copied out of the container.
- The build names no folder of the maintainer's machine: source files are compiled under
  their checkout's name (`-ffile-prefix-map`), and the app's run path is `$ORIGIN/lib` alone. The build
  refuses a package in which any file holds the home folder's path, the dump folder's or the
  downloads' (`package.check_private`).
- What a desktop must have: glibc 2.35 (Ubuntu 22.04, Debian 12 or newer), a Vulkan driver, and the X11 or
  Wayland libraries SDL3 opens. The build refuses a package in which any program or library needs a newer glibc.
- The C++ library is libc++, in `lib/`: 22.04's libstdc++ lacks `<format>`, and a newer libstdc++ in the
  package would stand in for the one the desktop's graphics driver needs.

### The release
- Before publishing, the package of a platform the change touches is started as a player starts it. A change that is the same everywhere (a game
  patch) is tried on one platform.
- Before the tag, the full static check, whose slow checks run nowhere else: `tidy_cache.py release <repo> -p <build tree>`
  (re-harness `tools/`); it covers what changed since the last tag and must exit 0.
- A release is a tag `v<version>` (`pyproject.toml`'s) with `zelda3d-revamped-x86_64.AppImage` (before v0.8.6 `z3d-x86_64.AppImage`) and its
  `.sha256` on its GitHub Release, and notes in `docs/releases/<tag>.md`. The README links the
  latest one.
- `v0.1.0` was published from the maintainer's build: a clean worktree of the tagged commit,
  `z3dmods package`, then `gh release create`.
- `.github/workflows/release.yml` runs the same `z3dmods package` on a hosted runner, started
  by hand (the AppImage is the run's artifact) or by a `v*` tag (it attaches the AppImage, the
  Windows zip and the macOS zip to the tag's draft release and builds none the draft already holds; without a draft it
  fails). It never makes or publishes a release, which would send everyone who watches the repository a
  notice. The order: commit and tag locally, push the commit, `gh release create v<version> --draft
  --title "Zelda3D: Revamped v<version>" --notes-file docs/releases/v<version>.md`, push the tag, sign (below), and once all eight files are there `gh release edit v<version>
  --draft=false`. `z3dmods sources` gives the runner the
  checkouts at the revisions `sources.py` pins, so bump those to what a release's `SOURCE.txt`
  names. It needs no game data and no mod: a package is made of none. The runner's Ubuntu has
  ImageMagick 6, so it draws the glyphs with Fedora's in a container
  (`packaging/Containerfile.glyphs`).
- The notes begin with what is new, each item one line without breaks: the app shows the first lines under
  Options, System, Updates and leaves headings, tables and pictures out. What the app is and which file is whose come after.
- The app updates itself to a signed release alone (0107). Once the workflow has attached the
  three packages (the Windows one from v0.15.0 on; before, it was built here), they are downloaded and tried, then
  `release_signing.py sign <folder> windows-x86_64=<zip> linux-x86_64=<AppImage> macos-arm64=<zip>` with `--repository`,
  `--product zelda3d-revamped`, `--version`, `--commit` and `--workflow .github/workflows/release.yml` makes `self-update.json` and its `.minisig`; both go on the draft,
  and it is published only when `compare` exits 0. Afterwards the release before it updates itself from the public
  page: `z3dmods updatetest linux|windows --live <version> --old <package>`.
- Not run on a runner: anything that needs a dump (the setup, the input tests, the harness).
  Those stay on the maintainer's machines.

### Seen (2027-01-02)
- `v0.21.0` (commit 77351d7), signed, `compare` 0. Before it was published, with the draft's own AppImage on the PC: `first-run-appimage`, both games set
  up from a folder chosen in the app, Ocarina from nothing up to the name, Majora over the last version's options up to its opening, and a saved game
  walked in in both. Not started: the Windows, macOS and Android packages; a testing package of the same commit is on the phone.

### Seen (2026-12-30 and 31)
- `v0.20.2` (commit 1d5a135), signed, `compare` 0: Ocarina's magic arrows (0177), a game patch alone. Before it was published, its AppImage on the
  Ally from nothing: the folder chosen in the app's list, both games set up and started; Majora seen in play, Ocarina up to its opening.
- `v0.20.1` (commit 508e35d), signed, `compare` 0, the first with an Android package. Its packages were started after it was published. Linux:
  both games, set up from nothing and over v0.20.0's settings. Windows under Wine: the same, the folder chosen in the system's window. A new
  Ocarina was seen up to its opening on both. Android in an emulator (Android 15, the ARM code translated): installs, starts and sets Ocarina up
  (about 6 minutes there); starting a game not tried in that package. A theme change ended the app (0178). macOS not started.
- `v0.20.0` (commit c3ccca4), signed, `compare` 0. Published without starting its packages: both Linux machines were on hold and the
  maintainer wanted no release to wait. The notes say so. Afterwards on the Mac:
  both games set up again and played from the published zip, Ocarina's item menu opened six times without a hang. To do when they are free: `first-run-appimage` with the published package, and
  the hang runs of 0174 (`touch`, `touch-phone`, `menus-keys`).
- `v0.19.0` (commit 736a784), signed, `compare` 0. Two drafts, at 85aeb95 and 4f636e2, were thrown away unpublished: the Map page of the
  Nintendo 64 style showed a blue or bare opening (0155). Before it was published, with the draft's own packages: `first-run-appimage` on
  the Ally; under Wine both games into play from the Windows zip over games already set up, and each started by `--play` alone; on the Mac
  both games with the Nintendo 64 menus. The public v0.18.0 then updated itself to it on Linux (`updatetest --live`). The player's copy on the
  Ally is the AppImage's content. Not tried: the update on Windows and macOS, a real Steam Deck, the new menus on a touch screen.
- `v0.18.0` (commit 860d311), signed, `compare` 0. A first draft at aaeba60 was thrown away unpublished: the Ally's try of it found the
  B that closes the options quitting the app (0165). Before it was published, with the draft's own packages: `first-run-appimage` on the
  Ally, both games into play from the Windows zip under Wine over games already set up, and on the Mac Quit in both games, Esc on the
  title screen and B closing the options there. The public v0.17.0 then updated itself to it on Linux (`updatetest --live`). The player's
  copy on the Ally is the AppImage's content. Not tried: the update on Windows and macOS, a real Steam Deck, a real touch screen.
- `v0.17.0` (commit 3ce90ba), signed, `compare` 0. Before it was published, with the draft's own packages:
  `first-run-appimage` on the Ally, and both games into play from the Windows zip under Wine over games already set up. The public
  v0.16.1 then updated itself to it on Linux (`updatetest --live`). The player's copy on the Ally is the AppImage's content. Not
  tried: the macOS app, the update on Windows and macOS, a real Steam Deck.
- `v0.16.1` (commit 745c69b), signed, `compare` 0. Before it was published, with the draft's own packages:
  `first-run-appimage` on the Ally, both games into play from the Windows zip under Wine over games already set up, and on the
  Mac both games set up from the dumps, played, and started again without a new setup. The public v0.16.0 then updated itself to it
  on Linux (`updatetest --live`). The player's copy on the Ally is the AppImage's content. Not tried with the packages: a pack
  copied by hand (seen with a build of this commit, 0162), the update on Windows and macOS.
- `v0.16.0` (commit d4e3237), signed, `compare` 0. A first draft at 4ac698a was thrown away unpublished: the Mac's try of it found 0159.
  Before it was published, with the draft's own packages: `first-run-appimage` on the Ally (the AppImage unpacking itself, the
  sandbox there has no FUSE), both games into play from the Windows zip under Wine, and on the Mac both games with the language
  changed in play and the menu opened after it. The public v0.15.1 then updated itself to it on Linux (`updatetest --live`). The
  player's copy on the Ally is the AppImage's content, saves unchanged. Not tried: a real PlayStation controller, the update
  under Wine and on the Mac, a phone.
- `v0.15.1` (commit a84eeb0, core 9f19b02df), signed, `compare` 0, for the stutter (0139). Before it was published, with the packages of a
  trial run (823e44b, only docs differ): both games set up and started from the Windows zip under Wine, and run on the Ally with
  the AppImage, 0 to 5 late pictures in 10 s, all without a press. The player's copy on the Ally is the AppImage's content,
  saves unchanged. The public v0.14.1 then updated itself to it on
  Linux (`updatetest --live`), the chosen folders, options and saves unchanged. The macOS app was not started, nor the update under Wine tried.

### Seen (2026-12-29)
- `v0.15.0` (commit 63c1dd6), signed, `compare` 0, all three packages built by the workflow, the Windows one for the first time.
  Before it was published, with the packages of a trial run (26066e0, only docs differ): both games set up and played from the
  Windows zip under Wine, the system's folder window and the crash notice there, and both games on the Ally with the AppImage.
  The player's copy on the Ally is the AppImage's content, saves unchanged. The macOS app was not started.

### Seen (2026-12-25)
- `v0.14.1` (commit 4b2fcad), signed, `compare` 0, for the macOS updater (0123) and the options kept after an update (0124).
  Before it was published: both games in play from the Windows zip under Wine, `first-run-appimage` on the Ally with the
  draft's AppImage, and on the Mac two test versions of 78f570c, whose app code it has. The player's copy on the Ally is that
  AppImage's content, saves unchanged. The public v0.14.0 then updated itself to it on Linux and under Wine
  (`updatetest --live`). The published macOS app starts on the Mac, to the picker and into play, and its Updates page finds
  itself the newest. The first Windows build was thrown away: it had taken moved shared checkouts (0125).
- `v0.14.0` (commit 6bab2e6), signed, `compare` 0. Before it was published: both games from the Windows zip under Wine and,
  with the draft's AppImage, `first-run-appimage` on the Ally and the AppImage catalog's own scripts on Ubuntu 22.04.
  Afterwards the public v0.13.0 updated itself to it from the public page, on Linux and under Wine (`updatetest --live`),
  and the catalog's test passed on it (0117). The player's copy on the Ally is that AppImage's content, saves unchanged.
  On the Mac a build of 631e3c6 was started (0119), not yet the published zip.

### Seen (2026-12-24)
- `v0.13.0` (commit 0538180), signed, `compare` 0. Before it was published: both games from the Windows zip under Wine and
  `first-run-appimage` on the Ally with the draft's AppImage. Afterwards the public v0.12.1 updated itself to it from the
  public page, on Linux and under Wine (`updatetest --live`). The player's copy on the Ally is that AppImage's content,
  saves unchanged. Its macOS app was not started.
- `v0.12.1` (commit 9eeff92), the first with the updater, signed: `compare` found all three packages on GitHub as signed. Before it was
  published: both games from the Windows zip under Wine, `first-run-appimage` on the Ally with the draft's AppImage.
  Then the update from the public page (0107). The player's copy on the Ally is that AppImage's content, saves unchanged.
  The macOS app started on a Mac the same day, to the picker, and its Updates page found itself the newest (by its log).
- `v0.12.0` is a tag without a release: its AppImage crashed on the Ally at the first question to GitHub (0107).
- `v0.11.1` (commit a813e01), the first in the order above: the workflow's token saw the draft and attached the
  AppImage and the macOS zip to it (run 51442481491), the Windows zip is from here; all three match their
  `.sha256` and name the same two commits. Before it was published: both games played from the Windows zip under
  Wine, `first-run-appimage` on the Ally with the draft's AppImage. The macOS app, started on the Mac the day after from
  the published zip: finds the games folder's dumps, sets up both games (about 12 s and 5 s) and plays both, and Guide
  goes back to the picker; not tried there: sound, a real gamepad, the approval of the first open. The
  player's copy on the Ally is that AppImage's content, saves and options unchanged.

### Seen (2026-12-23)
- `v0.11.0` (commit f8b318a): the AppImage and the macOS zip from the tag's run (51379786112), the Windows zip
  built here from the same commit before the tag; all three match their `.sha256`. Both games played from the
  Windows zip under Wine, `first-run-appimage` on the Ally with the published AppImage; the macOS app has its
  version and its microphone text, and was not started. The player's copy on the Ally updated, saves and
  options unchanged.
- `v0.10.0` (commit 97e786b): the AppImage and the macOS zip from the tag's run (51333858157), the
  Windows zip built here from the same commit; all three match their `.sha256`, and none names a home
  folder. The Windows zip under Wine, the AppImage's `first-run-appimage` on the Ally. The macOS
  zip, started on an M2 with macOS 26.7.3 (pictures and logs in `~/Documents/mac-play-2026-12-23/`):
  the folder question, both games set up from the picker, OoT3D to Link's house, its menus and a
  save, back to the picker, MM3D to its name entry; MM3D in play from a warp, hidden. 97 to 99.5% of
  full speed in a window, 59.8 vblanks a second hidden. `Info.plist` lacks
  `CFBundleShortVersionString`, so Finder shows no version. Not tried: sound, a real gamepad, the
  approval macOS asks for on the first open.
- The player's copy on the Ally installed from the same code, its saves and settings the same
  before and after.

### Seen (2026-12-22)
- `v0.9.0` (commit 4b08b59): the AppImage and the macOS zip from the tag's run (51086477142), all
  jobs green, their checksums right and their `SOURCE.txt` naming the commit and the pins; the Windows
  zip built here from a clean worktree of the tag, its app and tools started under Wine, attached by
  hand. No package holds a home path (the macOS one has the build path Pillow's own wheels carry).
  The first Windows build failed: target-platform printed a library's build log among the
  definitions it answers with (fixed there, 0fc1323).

### Seen (2026-12-18)
- `v0.8.6` (commit 8e52b34): the AppImage from the tag's run (50247213304), its checksum and its
  first run (`inputtest first-run-appimage` on the downloaded file) shown; the Windows zip built
  here from the tag, the app and the tools run under Wine. The tag's macOS job failed (Xcode 16's
  libc++ has no std::jthread; then Pillow's macOS wheels hold the runner's home folder, which the
  private check refused); the zip from the dispatched run 50255310811 on 5ba800a, which differs
  from the tag only by those two fixes, is attached by hand.

### Seen (2026-12-10)
- The release, `v0.6.0` (commit 86d2949): built by the tag's workflow run (48622590668), which
  made the release from `docs/releases/v0.6.0.md`. The downloaded AppImage matches its
  `.sha256`. Unpacked, its `SOURCE.txt` names 86d2949 and the `sources.py` pins, and no file
  holds a home path. `z3dmods inputtest appimage-older-desktop` with the downloaded AppImage in
  place of the local one: it opens the picker with both tiles. Linux only: the Mac had no session
  to build on. The run before it failed on stale pins (Lucent, bug-report, port-assets, the Azahar
  revision) and on the SDL fork's archive checksum after that fork's history was rewritten twice.

### Seen (2026-11-14)
- The release, `v0.4.0` (commit 44752ff): built by the tag's workflow run (43637645148). The
  downloaded AppImage matches its `.sha256`; unpacked, its `SOURCE.txt` names 44752ff, no file
  holds a home path, and `sets/` is the tagged commit's. `z3dmods shortcut --host ally` from
  5626242 (docs and the mm3d decomp's names past the tag) put the package in Games/z3d after
  backing up its user folder; the saves in `user/Azahar` stayed.
- The release, `v0.2.0` (commit 587af4b): built by the tag's workflow run (43611544851), which
  made the release from `docs/releases/v0.2.0.md`. The downloaded AppImage matches its
  `.sha256`. Unpacked, it holds 1436 files. None of them holds a home path, a dump or a mod's
  file. The two `code.ips` files are our patches, and `sets/` is byte for byte the tagged
  commit's. On the Ally, on an empty data folder told the dump folder, it opens the picker with
  both tiles. `z3dmods shortcut --host ally`, run from a clean worktree of the tag, put the same
  package in Games/z3d after backing up its user folder. Its launcher opens the same picker.
- The release, `v0.1.0` (commit 0d77076): the AppImage downloaded from the release has the
  build's SHA-256; on the Ally, with an empty data folder and the dump folder, it opens the
  picker, and unpacked it sets Majora's Mask 3D up with its own tools and boots it to the
  title's Clock Town scene with the 4K pack. In the older-desktop container it opens the picker
  with both tiles. No file in it holds a home path, a dump or a mod.
- The workflow, started by hand on 7930b78 (run 43592663222, 20 minutes): its AppImage holds
  the same 1417 files as the maintainer's build of that source; `bin/z3d` and both patches
  are the same bytes, the glyphs the same pixels; the core's library and the picker's font
  (Ubuntu's Noto Sans) differ, and it opens the picker on the Ally. The tag's run found the release's AppImage and built nothing.
- The older desktop, `z3dmods inputtest appimage-older-desktop`: the AppImage started in a
  container of Ubuntu 22.04 that holds only a desktop's libraries
  (`packaging/Containerfile.desktop`, `tools/z3dmods/desktop_container.py`; no network, the
  test's Gamescope as its display), told the dump folder: it unpacks itself and opens the
  picker with both games' tiles.
- The first run (`z3dmods inputtest first-run`, the package's launcher on an empty data folder,
  and `first-run-appimage`, the AppImage): docs/app.md, "Checking it".
- The Ally, `pk-ally4`, the container-built package: the AppImage on an empty data folder,
  told the dump folder, opens the picker with both tiles; the installed folder sets both games
  up again (their inputs changed) and boots Ocarina of Time 3D to file select and Majora's Mask
  3D to its title.
- The Ally, `pk-ally2`: the package installed by `z3dmods shortcut --host ally` over sets an
  older package made, The One Screen left in its mods folder as the `.tar.gz` its site gives,
  the launcher started in a headless Gamescope with only `dirname` and `readlink` on its PATH
  (no ImageMagick, no clang, no uv), real keys. Both tiles read "A  Set up again for this
  version". A on Ocarina of Time 3D shows "Unpacking the-one-screen-...tar.gz", the setup ends
  after 25 s and Start reaches file select with the player's "Link" file; A on Majora's Mask
  3D, 28 s, and its title with the 4K pack. Back on the picker the Ocarina tile reads "A  Play",
  and each game's manifest holds its library entry's `"inputs"`.
- The glyph textures of that run against the ones the older package made with ImageMagick on
  the Ally (16 files under `z3dmods-hud/` differ in bytes): MM3D's and OoT3D's HUD sheets side
  by side show the same pad glyphs in the same places.
- The failure screen (`z3dmods inputtest setup-wrong-dump`): "Setup failed" over "... is not the
  dump this setup was made for / It needs Majora's Mask 3D (USA) (Rev 1)". A goes back to the
  tiles.
- Nothing in the mods folder (`z3dmods inputtest setup-missing-mod`, and `setup-different-mod`
  with a changed copy, each on app data of its own): the setup screen reads "Downloading Project
  Restoration v1.5.9 v110/citra" and Majora's Mask 3D boots. `packed setup` on an empty mods
  folder and fresh app data: Ocarina of Time 3D in 25 s, Majora's Mask 3D in 16 s, both
  downloads included; harness runs `nopack`/`nopack3` on that OoT3D set show the HUD's and the
  pause map's pad prompts drawn on the game's own art.

- 2026-12-29: no set has a base mod any more, so nothing is downloaded, and the mod tests above are gone; `setup-archive`
  has a texture pack's archive and `setup-plain` an empty mods folder.

## Not built
Hotswap of `romfs/` files and of a pack changed on disk needs the core to drop what it listed at
load.

## Open
- Hidden-window mode for tools (the current harness is already that).
- Input: real host events for the player; the tool path keeps the `input` command.
- The openSU agent is told when the app exists.
