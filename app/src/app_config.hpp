// The app's typed command line and environment; the one place flags and variables are read.
#pragma once

#include "frame.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <setup_ui/data_place.h>

namespace z3d::app {

// What one game boots with.
struct GameSetup {
  // Its set's name (setup::kGames); empty for a direct launch.
  std::string name;
  std::filesystem::path rom;
  // Whether the images in the game's textures folder stand in for its own: the menus' at least are
  // ours, with a texture pack or without.
  bool customTextures = false;
  // Whether the player's texture pack is among them.
  bool texturePack = true;
  // The installed patch's z3d-options.json (game_options.hpp), relative to the user folder.
  std::filesystem::path options;
  // What the set would be made from now (the kit's options manifest, tools/z3dmods/set_inputs.py).
  std::string inputs;
  // The game's text typeface for the screens that look like its menus: a file beside --font, which
  // is used when this is empty.
  std::string menuFont;
  // Folders beside the game's mods romfs/ that are layered over it (the core's romfs_layers).
  std::vector<std::string> romfsLayers;
  // Render scale of the 3DS's 400x240; 0 follows the window's size (the core's own choice).
  uint32_t resolution = 0;
};

struct AppConfig {
  // A direct launch; without it the window opens the title picker over the player's dumps.
  std::optional<GameSetup> game;
  // A direct launch's option choices, set before the game boots: --option <id>=<value>.
  std::vector<std::pair<std::string, uint8_t>> options;
  // What the setup takes from us (setup::Kit), and the picker's outline font.
  std::filesystem::path kit;
  std::filesystem::path font;
  // The player's folders when they are given here and not chosen in the window.
  std::filesystem::path roms;
  std::filesystem::path mods;
  // --play <game>: straight into that game, its set made first when it is missing.
  std::string play;
  // --oot3d <file>, --mm3d <file>: the player's dump of that game (setup::GameName::name).
  std::map<std::string, std::filesystem::path> dumps;
  // --prepare: make the set of each game in `dumps` that is not there yet, and leave.
  bool prepare = false;
  // Where the player's data is and can go, when that is theirs to choose: the package's own start,
  // with no folder given.
  std::optional<setup_ui::DataPlace> dataPlace;
  // A launcher started the app and gave it a folder for all it writes (docs/app.md): userDir,
  // with caches in its cache/.
  bool launched = false;
  // Then: the user folders of the app on its own, whose saves an empty one starts from.
  std::vector<std::filesystem::path> ownUserDirs;
  // The launcher is in its full-screen mode, so the window opens full screen.
  bool bigPicture = false;
  // --set-up <game>: make that game's set, a line a stage, and leave.
  std::string setUp;
  // A port-assets copy (sets/, fonts/), which the play HUD and the picker's hints draw from; a
  // direct launch without one draws no HUD.
  std::filesystem::path assets;
  // Holds Azahar/ in the core's user layout (nand, sdmc, sysdata, load).
  std::filesystem::path userDir;
  std::string title = "Zelda3D: Revamped";
  // The desktop entry the window takes its icon from.
  std::string appId = "zelda3d-revamped";
  // The tools' mode: unmapped window, no sound, unpaced, driven by stdin lines.
  bool hidden = false;
  // Render scale; 1 is the 3DS's own 400x240 top screen, 0 follows the window's size. A hidden
  // window has no display to follow and takes 1.
  uint32_t resolution = 0;
  // Every texture the game uploads, as PNG under <user>/Azahar/dump/textures/.
  bool dumpTextures = false;
  // --window <width>x<height>: a hidden window's pixels, for a shape other than the top screen's at
  // the render scale, which it has without.
  FrameSize window;
  // The window's play: each present's top screen as <record>/<index>.png, in-betweens included.
  std::filesystem::path record;
  // The tests' microphone: raw mono 32-bit float sound at 48000 Hz, heard from its start each time
  // the app begins to listen (ocarina_listener.hpp).
  std::filesystem::path microphone;
  // Z3D_UPDATE_API: where new versions of the app are looked for instead of GitHub, a test's own
  // server on this computer (app_update.hpp).
  std::string updateApi;
  // OPENSU_ACHIEVEMENTS_FILE: openSU started the app and shows the achievements in this file
  // (achievement_book.hpp).
  std::filesystem::path openSuAchievements;
  // --help: the usage to print before leaving.
  std::string help;
  // --keys alone: print every key binding (PadInput::listKeys) and leave.
  bool listKeys = false;
  // Z3D_TEST_PAD=1, the input tests alone: the loopback channel that makes and drives their
  // gamepad (test_pad.hpp).
  bool testPad = false;
  // Z3D_DEBUG_CHANNEL=<port>: the harness's commands for a game being played (debug_channel.hpp).
  uint16_t debugChannel = 0;
  // Hidden, or Z3D_SILENT=1 (the tools' windowed runs): no sound reaches the host.
  bool silent = false;
  // Hidden, or Z3D_UNPACED=1 (a tool's windowed run that measures no pacing): no frame limit and
  // no vsync.
  bool unpaced = false;

  // z3d --keys
  // Without --rom and --kit it is a package's app: what it needs is beside it (package_files.hpp),
  // and the player's data is there in user/ when that exists, else in their data folder.
  // z3d [--roms <dir>] [--mods <dir>]
  // z3d --user <dir> (--rom <3ds> [--textures] [--options <json>] [--option
  // <id>=<value>]... [--assets <dir>] | --kit <dir> --font <ttf> --assets <dir> [--roms <dir>]
  // [--mods <dir>])
  //     [--title t] [--app-id id] [--resolution n] [--hidden [--window <w>x<h>]] [--dump-textures]
  //     [--record <dir>]
  // z3d --play <oot3d|mm3d> [--oot3d <dump>] [--mm3d <dump>] [--mods <dir>]
  // z3d --prepare [--oot3d <dump>] [--mm3d <dump>] [--mods <dir>]
  // z3d --set-up <oot3d|mm3d> --user <dir> --kit <dir> [--roms <dir>] [--mods <dir>]
  // A flag and its value may be one argument: --play=oot3d.
  // Environment: Z3D_APP_DATA (a package's data folder), Z3D_TEST_PAD, Z3D_SILENT, Z3D_UNPACED,
  // Z3D_UPDATE_API, Z3D_DEBUG_CHANNEL;
  // a launcher's RECOMPLAUNCHER_DATA and RECOMPLAUNCHER_MODE; openSU's OPENSU_ACHIEVEMENTS_FILE.
  [[nodiscard]] static AppConfig parse(int argc, char **argv);
};

} // namespace z3d::app
