---
id: 0030
title: Setup in the app
status: in-progress
created: 2026-11-25
updated: 2026-12-22
---

# Setup in the app

The player's set (the mods built from their own dump and downloads) is made by the app itself, in
C++, on every platform. Packages carry no Python: the app is the whole product. Active since
2026-12-22, when the user ruled out a Python setup on Android and in every package.

## What moves

What `z3dmods.packed` runs today (`folders`, `setup`), about 8,000 lines of Python:

- Containers and formats: CCI/NCCH/RomFS and `.code` LZ (`ctr`), LzS (`lzs`), GAR, CTXB, ZSI rooms
  and scene collision (`zsi`), CMB models (`cmb`), BPS and IPS patches, QBF and GZFX fonts, QM and
  MM3D messages, CityHash64, PICA textures with ETC1/ETC1A4.
- The set's steps: source checks of the player's downloads (archives unpacked), the patch build
  and the code patches, the stairs (`stairs`, `stairs_stone`), the HUD art and edits (`hud`,
  `hud_icons`), the PC text and fonts (`text`, `text_font`, `outlined_font`), the texture-pack
  lookups, the slot links and the Azahar settings the set carries.
- Image work Pillow does: PNG read and write, resampling (Lanczos, box, bilinear, nearest),
  compositing, a max filter and outline-font drawing. In C++: SDL3_image for PNG, FreeType (already
  linked) for outlines, and our own resampling owner.

What stays Python: the maintainer tools (builds, packages, the harness, the input test, the scans).

## Rules for the move

- One implementation. Each module moves whole and its Python copy is deleted in the same change; the
  maintainer tools that need a moved step call the app's `--setup` mode, never a second copy.
- Proof per module: the C++ output matches the Python output byte for byte on both dumps, for every
  non-image file. Resampled images are checked by eye on the screen that shows them, since filters
  differ in rounding.
- The picker runs setup in-process on a worker thread and shows the same stage lines it shows now.

## Order

1. Formats with byte-exact differentials (ctr, lzs, gar, ctxb, bps, ips, cityhash, etc1, pica).
2. Models and rooms (cmb, zsi), then the stairs.
3. Fonts and messages (qbf, gzf, qm, text, text_font, outlined_font).
4. HUD art and edits, texture packs, source checks with archive unpacking.
5. The install step order and settings; the picker calls it in-process; `packed`, the bundled
   CPython and its licences leave every package.

Android's setup is this one ([0092](0092-android-and-touch.md)).

## Where it goes

`app/setup/`, a library that needs neither the core nor a window and builds on its own
(`cmake -S app/setup -B build/setup -G Ninja`). One folder a part, each standing on those before it:
`base` (bytes, work spread over the cores, Python's `random.Random` value for value), `formats`,
`imaging` (images, the HUD, icons and text), `models` (CMB, ZSI, stairs, ground, lawns),
`vegetation` (vines, ivy, chains, chests), `install` (the step order and settings). The patch build
stays at package time: a package carries it prebuilt.

What the setup takes from us comes as a *kit*, one folder in the package made by `z3dmods kit`: the
sets and tables at their repository paths with TOML as JSON, each game's patch as built, the decomp's
names and values, the glyphs drawn. The app needs no compiler, decomp, TOML or SVG reader.

The Python modules stay the reference while the parts land, and are all deleted in the change that
switches the picker over.

## Progress

### Base and kit

- 2026-12-22: `base`; the random numbers match Python's for string seeds.
- 2026-12-22: the kit and its reader (`base/kit.hpp`); names and sizes read back equal to the tools'. It carries the
  menus' sheet drawn, which is made of nothing of the player's; it is the installed sets' byte for byte.

### Formats

- 2026-12-22: `formats`, whole: containers, patches, textures, packs, fonts, messages, archives, source checks and the download. Equal to Python's on both dumps (the videos aside), both packs' archives and both base mods. A `.tar.bz2` is named for the player to unpack, as a `.rar` is.

### Imaging

- 2026-12-22: `imaging`: whole, and equal to Python's: the image operations over 37,000 random cases, 1,480 drawn texts
  (Pillow lays text out with HarfBuzz: advances unhinted, kerning from GPOS), and on both dumps, with and without
  their packs, the text (7 game files, 6 images), the pack's moved images (5), the HUD's icons (223 a game), the
  icon sheets and the menus' images (58 with their keyboard and atlas images, the counts' digits and MM3D's tabs
  among them). The menu atlas comes drawn in the kit. The menus are made two at a time and written as they are made,
  in under 400 MB; the whole stage takes 7 s (OoT3D) and 9 s (MM3D) on 8 cores. The whole
  setup, both games in one run, holds 800 MB at most (`HeapGivenBack`).

### Models

- 2026-12-22: `cmb`, `zsi`, `bgcheck`, `ground_uv`, `ground_blend`, `grass`, `lawn`, `stairs` and
  `stairs_stone`, byte for byte: every model and room of both games parsed and rebuilt (3,591
  models, 703 rooms, 213 scenes), each scene's collision use, every room's floors and grass, every
  scene's fades and lawns, and every room and collision with stairs in both styles at three sizes,
  the stone's pack images by pixels.

### Vegetation

- 2026-12-22: `vegetation`, whole: the ivy, the hanging stems, the cut moss, the cards hidden under
  them, the chain and the chests. Everything a set takes from it is equal on the dumps: 20 files byte
  for byte (231,550 steps of ivy on 33 cards among them) and 13 images pixel for pixel; MM3D's set takes nothing. The
  vines' "climb" and "hang" kinds are left out: no set and nothing in `games.py` names them. The
  plants take sin, cos and pow from the platform's maths library: compared on Linux only.

### Install

- 2026-12-22: the set's folders built aside, recorded and swapped in; the options manifest finished in the
  kit; the Debug warps checked against the player's code. The player's dumps and mods found, and the
  code, our patch and the exheader written. Every changed room, and the six choices of stairs (OoT3D's 393 files in
  4.4 s, MM3D's 277 in 2.5 s): too quick to keep between setups, so the room cache
  goes. All equal to the Python's sets byte for byte. The whole setup is one
  call (`setUp`). Left: that call compared whole, the app on it, the packages without Python.
