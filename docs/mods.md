# Mods: inventory and the installed sets

What exists for OoT3D (USA, `0004000000033500`) and MM3D (USA, `0004000000125500`) on Azahar,
what we install and why. Checked 2026-11-12 against each project's source or release and against the
player's own dumps.

## The player's dumps

| Game | Product | Exheader remaster | `code.bin` sha256 (decompressed) | Revision |
|---|---|---|---|---|
| OoT3D | `CTR-P-AQEE` | v0 | `ef210566e1d9d16879a746dfb063fcbad232f0171d860de906531ecc526cc020` | USA Rev 1 executable: `.text` ends at 0x4C99A8, where ReFramed's USA link places its loader |
| MM3D | `CTR-P-AJRE` | v2 | `6eec27b1827eab2c87744ac38066d569ffe6fe75790b1eb3300bd91f5099038d` | USA 1.1: main partition (NCSD partition 0, 654643200 bytes) sha256 `9c756279…23da`, exactly DekUI's `supported-rom.json` |

No update title is installed for either game, and none of the chosen mods needs one. The player's
earlier MM3D 1.0 dump (remaster v0, code `050a5883…`) was deleted at their request on 2026-11-12;
its NCCH had crypto flags set over plaintext, which is why `tools/z3dmods/ctr.py` checks the
plaintext ExeFS header instead of the flag.

`uv run --frozen z3dmods rominfo <rom.3ds>` prints these.

## How Azahar 2126.2 stacks mods

From `src/core/file_sys/ncch_container.cpp` and `src/core/loader/ncch.cpp` at tag 2126.2:

- `load/mods/<tid>/exheader.bin` replaces the exheader (one per title).
- `code.bin` (`exefs/code.bin`, then `code.bin`) replaces the decompressed `.code` section.
- Then exactly one code patch is applied to the loaded image, the first found of `exefs/code.ips`,
  `exefs/code.bps`, `code.ips`, `code.bps` and the Luma path. It is applied after `.bss` is
  allocated, so a patch may write past the end of `code.bin` into `.bss`.
- `romfs/` overrides merge file by file; `load/textures/<tid>/` is scanned for custom textures.
- Per-game settings (`config/custom/<tid>.ini`) leak: BootGame calls `config->Save()` after loading
  them, and a setting under a per-game override writes its per-game value into `qt-config.ini`. One
  launch of a game with a per-game Single Screen layout makes every game single screen. So the sets
  never write per-game files; a set names its Azahar settings in `azahar_global`.

So two code mods cannot both be patches, but a base mod can be baked into a locally built `code.bin`
(the vanilla code with its patch applied, never committed) and one more mod can ride on top as
`code.ips`. That is how our MM3D patch stacks on its base without linking its code. A set without a
base (`"base"` left out of `sets/<game>.json`: OoT3D) has the dump's own code as `code.bin`, our patch
as `code.ips` and the dump's exheader with a larger `.bss`.

## Installed sets

`uv run --frozen z3dmods install oot3d mm3d` installs from `sets/<game>.json`. A set names each
third-party source by its SHA-256 and where to get it, not by a path: the install finds the copies
with those hashes under `env-assets/downloads/` (`source_check.py`; a package's setup looks in
the player's mods folder the same way, and `Z3D_MOD_SOURCES` names another folder for a test). It checks the ROM's
`code.bin` hash, writes `z3dmods-install.json` beside the files it wrote, and on reinstall removes
only those (refusing a folder with files it did not write, or a file changed since).
The rooms it changes (floors, faded grounds, grass, lawns, the stairs layers and the stone's pack
images) are kept in the app's data folder (`cache/rooms/`, `room_cache.py`), one entry a game, by a
digest of the set, its stairs layers, the decomp's tables and the tools; an install whose digest
matches reuses them (a patch-only change: about 1 minute, against 6 with the rooms made again).

### OoT3D: no base mod
Everything of ours for OoT3D is our own patch on the game as it is in the dump: one screen, the pad's
shortcuts, the menus and the HUD ([plans/single-screen-overrides.md](plans/single-screen-overrides.md)).
Its payload is at 0x5C8000, the page after the game's `.bss` (`.data` ends at 0x55B000, `.bss` is
0x6C3E8 bytes); the setup refuses a patch built for another place. No file of the game's is replaced
but the ones listed under "Our own patches". A set made with an older package, which stood on The One
Screen, is made again at the next start, because the kit's digest is another.

| | |
|---|---|
| Textures | Henriko Magnifico OoT3D 4K 5.0a, 1080p (4x) variant: henrikomagnifico.com/zelda-ocarina-of-time-3d-4k, Google Drive file `1w1Ez_V2ky56Kc-Gz18cH3VnpraxiOD0Q`, zip sha256 `d68ad55f3067a0a89e21bab2fe5ae37e0847ff74b086965da6b0ed34b7693983` (1.9 GB) |
| Licence | None stated; free, "as is" |
| Layout | `user/load/textures/0004000000033500/` (2162 files, legacy hash: `pack.json` `use_new_hash: false`, `flip_png_files: true`) into `load/textures/0004000000033500/`. The zip also carries its own `load/mods` (code and romfs for RTG's single-screen mod); not installed |
| Needs | `[Utility] custom_textures=true` (the set's `azahar_global`); the pack's guide says to keep Preload Custom Textures off, which the player's config already has |
| Fixed | Images drawn off the game's layout, moved back onto it at install (`sets/pack-fixes/henriko-oot3d-5.0a.toml`, `pack_fixes.py`) under `z3dmods-pack-fixes/`: the treasure chest, small and big, its rims painted as pale wood |
| Shown | Harness, same state with textures on and off at 3x: the house sign and wood are the pack's |

### Azahar settings both sets change
Global keys in `qt-config.ini`, written by `z3dmods install` from each set's `azahar_global`:

| Key | Why |
|---|---|
| `[Utility] custom_textures=true` | the texture packs load only with it |

Applets stay at Azahar's default (`lle_applets=true`). The player's NAND has no system applets, so a
new file's name keyboard (`00040030/0000C802`) fails to load and Azahar falls back to its own keyboard
dialog (`apt/applet_manager.cpp`); shown 2026-11-13, a new MM3D file named that way reached "Save
completed.". In the tools' headless session that dialog waits for `type:<text>`.

### MM3D: Project Restoration v110

| | |
|---|---|
| Source | github.com/leoetlino/project-restoration v1.5.9, `mm3d_project_restoration_v1.5.9-0-ge099fcc.7z`, sha256 `c575c1beeae8f7c68fc1126061b0f70d29cd9d0f5dd5697f53b83835638eca32` |
| Licence | GPL-2.0 |
| Gives | Zora fast swim, Deku hops, D-pad transformations, instant Bomber's Notebook, Song of Time saving option, boss rebalances, Inverted Song of Time at 1/3 speed, fewer song replays, Bombers no longer interrupting, softlock fixes |
| Layout | `v110/citra/code.bps` and `v110/citra/exheader.bin` for the player's Rev 1 (1.1) dump; the BPS source and target CRCs check against it. The patched code it outputs is laid out like 1.0 (PR rebuilds 1.1 into its 1.0-based code), so our MM3D hooks use 1.0/mm3d-decomp addresses; the installer checks each hook's original word against this bake (0x174374 `bl 0x1846B4` there, not in vanilla 1.1). |

### MM3D: Henriko's 4K pack

| | |
|---|---|
| Textures | Henriko Magnifico MM3D 4K 3.0b-1, 1080p variant: henrikomagnifico.com/zelda-majoras-mask-3d-4k, Google Drive, `MM 3D 4K 3.0b-1 (1080p).zip`, sha256 `ceaee06385ab09231dd9fde7813d055492dda942e95ca3b4486aa05c5b7e59d4` (1.7 GB). The 4K variant (Drive file `1dvDvcKDXuW2pBQI7r1ZX5n3B8_QmqInZ`, 3.7 GB) is not used |
| Licence | Free; none stated |
| Layout | `MM3D 4K 3.0b (1080p)/user/load/textures/0004000000125500/` (1625 files; `pack.json`: `use_new_hash: true`, `flip_png_files: true`) into `load/textures/0004000000125500/`. Only that folder is extracted; the zip's ReShade installer and shaders are never run or installed |

Its `use_new_hash` names each file by the hash of the texture's bytes as the game holds them, not
of the decoded texture as the OoT3D pack does (`tools/z3dmods/pica_texture.py`); `pack.json` goes in
with the pack, so every texture in the folder, ours included, is named that way.

The button prompts are our own: `sets/hud/mm3d-usa-rev1.json` draws port-assets' Xbox glyphs over
the 3DS prompts on the pack's copies of eight menu textures (plans/xbox-glyphs.md), installed under
`load/textures/0004000000125500/z3dmods-hud/`. Project Restoration edits no texture, so each of ours
has the name of the pack's copy, which the install leaves out: Azahar keeps one texture per hash.

MM3D single screen is not installed yet. DekUI and Majora ReMasked are GPL-2 forks of Azahar, not
mods for the player's Azahar 2126.2; DekUI draws its single-screen menus in the emulator and builds
only with Qt, which the player declined. Our MIT patch is planned in
[plans/mm3d-single-screen.md](plans/mm3d-single-screen.md).

## Everything else considered

| Mod | Game | Source, version | Licence | Layout | Status |
|---|---|---|---|---|---|
| The One Screen | OoT3D | github.com/toadalle/The-One-Screen, alpha 1.1.12 (commit `891b60e`); GameBanana 724248 | MIT for its own code and tools; game-derived assets and inherited headers excluded | `code.ips` + `exheader.bin` + `romfs/` | Was the OoT3D set's base until 2026-12-25; the overrides in patch/oot3d replaced it |
| Ocarina ReFramed | OoT3D | github.com/OTPR26/OOT3DHud v2.5.1 (2026-10-29), Single and Dual | GPL-3.0-or-later; free-cam base from Roberto-Nessy with no licence | `code.ips` + `exheader.bin` + `romfs/`, or an xdelta ROM patch | Not used |
| OoT3D: Single Screen Experience | OoT3D | GameBanana 695893 v3.2.2 | CC BY-NC-ND 4.0, no source | `exheader.bin` + `romfs/` (+ code) | Not used |
| SSE Controller UI Packs | OoT3D | GameBanana 701929 v3.2 | CC BY-NC-ND | textures | Not used: our own glyphs replace the prompts (plans/xbox-glyphs.md) |
| Touchless Layout UI | OoT3D | GameBanana 567711 v3.1 | CC BY-NC-ND | textures | Fallback glyph pack (Vanilla build) |
| OoT3D Autosave | OoT3D | GameBanana 686090 | CC BY-NC-ND | `code.ips` only | Not used: our own autosave is in the patch (plans/oot3d-qol.md) |
| Door of Time Skip, Zora's River Waterfall Skip, Unfreeze Zora's Domain | OoT3D | GameBanana 713704, 711124, 710508 | CC BY-NC-ND | romfs only | Not used; Door of Time Skip can softlock adult Link |
| OoT3D Randomizer | OoT3D | github.com/gamestabled/OoT3D_Randomizer v5.0 | None for its own code: `LICENSE.md` only carries the MIT notice of the N64 OoT-Randomizer code it derives from | `code.ips` + `exheader.bin` | Evidence only: loader, Quick Text, the C-stick free camera (`code/src/camera.c`, by Nessy, HylianFreddy and Colin E, hooked at `Camera_Update`), story-flag skips at save creation |
| zeldaret/oot3d | OoT3D | WIP decompilation of the USA `code.bin` | CC0 | | Our fork is `decomp/oot3d` |
| DekUI / Majora ReMasked | MM3D | github.com/tgacquin/mm3d-dekui v1.1.0; github.com/OTPR26/DekUI-Fork v0.4.3 | GPL-2.0 | Azahar forks | Single screen is host code that needs the Qt frontend; the user declined Qt. Evidence for our own patch |
| Omni Xbox UI for PR | MM3D | GameBanana 569317 v1.3 (HardDanX) | CC BY-NC-ND 4.0 | textures | Not used: our own glyphs replace it (plans/xbox-glyphs.md) |
| MM3D Randomizer base patch | MM3D | Z3DR/mm3dr | MIT (with permission for its PR code) | | Reference |
| Zeldocto/MM3D-PC | MM3D | v0.1.9 | GPL-3.0 | native PC port | Not an Azahar mod |

No existing mod skips a cutscene on a button press. The randomizers set story flags at save creation;
Project Restoration skips only the Stone Tower statue cutscene.

## Our own patches

All MIT, written from scratch on each game's decomp (`decomp/oot3d`, our fork of zeldaret/oot3d;
`decomp/mm3d`, the player's mm3d-decomp), which holds the addresses they use and the RE behind them.
Each ships as the `code.ips` that rides on the set's `code.bin`.

- Press-Start cutscene skip, both games: [plans/cutscene-skip.md](plans/cutscene-skip.md).
- Press-Start scene skip (chests, doors, camera looks), both games: [plans/scene-skip.md](plans/scene-skip.md).
- Quick Text and optional autosave for OoT3D: [plans/oot3d-qol.md](plans/oot3d-qol.md).
- Faster block pushing and faster climbing (ladders, vine walls, ledges) for OoT3D, each an option:
  [plans/oot3d-faster-push-climb.md](plans/oot3d-faster-push-climb.md).
- Kaepora Gaebora's talks left out for OoT3D, an option:
  [plans/0079-an-option-to-skip-kaepora-gaebora.md](plans/0079-an-option-to-skip-kaepora-gaebora.md).
- Right-stick free camera: [plans/pad-features.md](plans/pad-features.md). Controls, item slots and the HUD: [plans/pc-controls-hud.md](plans/pc-controls-hud.md).
- Options: each patch lists its switches in `patch/<game>/options.toml` and keeps them, one byte
  each, in one block at the start of its payload (0x5C8000 on OoT3D, 0x8F7000 on
  MM3D: the page after the `.bss` of the code it lies on), holding the defaults. The app's per-game options
  menu writes that block (app.md, "Options"); nothing else in a patch decides whether a feature
  runs.
- Our own Xbox glyph textures for both games: [plans/xbox-glyphs.md](plans/xbox-glyphs.md).
- The games' own text from outline fonts, and its prompts' words for our inputs
  (`app/setup/imaging/text`, tables in `sets/text/`; [plans/pc-controls-hud.md](plans/pc-controls-hud.md),
  "Outline fonts"). The fonts are in `sets/fonts/` with their licences, both SIL OFL 1.1, which
  lets them be kept, bundled and redistributed with the tools as they are:

  | Game | Font | From | Why this one |
  |---|---|---|---|
  | OoT3D | Arimo (variable, weight 500) | github.com/google/fonts `ofl/arimo`, `Arimo-OFL.txt` | The game's font is a plain grotesque of Helvetica's shapes; Arimo has Helvetica's metrics and Latin-1 with Œ, œ, Ÿ and € |
  | MM3D | Jost (variable, weight 600) | github.com/google/fonts `ofl/jost`, `Jost-OFL.txt` | The game's font is a geometric sans in Futura's manner (round o, pointed W, two-storey a), semi-bold; Jost is that |
- Stepped stairs, both games, as replacement room and scene files (no code): "Stepped stairs" in
  the options picks Stone small, medium (the default) or large, our own square steps in our own
  stone (`sets/stairs/stone.svg`) with the painted curbs kept as walls where the game paints stone
  (wood, sand and earth flights fold their paint instead), or Painted small, medium or large, the
  game's painted steps folded into treads and risers: [plans/oot3d-stairs.md](plans/oot3d-stairs.md).
- The drawbridge's chains as 3D links in place of crossed cards, OoT3D, as a replacement actor
  archive (no code): [plans/0081](plans/0081-3d-chains-on-the-drawbridge.md).
- MM3D's chest in place of OoT3D's treasure chest where the player has both games (no code):
  [plans/0077](plans/0077-mm3d-s-chest-textures-for-oot3d-s-chests.md).
- MM3D single screen: [plans/mm3d-single-screen.md](plans/mm3d-single-screen.md).
- Optional romfs tweaks in the style of HugAMuffin's (Zora's Domain unfreeze, waterfall), opt-in,
  later; no Door of Time skip.
