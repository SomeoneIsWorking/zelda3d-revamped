// z3d: plays 3DS games on Azahar's core in a window, from its title picker or a direct launch,
// or, with --hidden, runs one frame by frame from stdin lines for the tools (repl.hpp).
// Flags: app_config.hpp.
#include "app_config.hpp"
#include "bug_report_screen.hpp"
#include "core_log.hpp"
#include "core_settings.hpp"
#include "debug_tools.hpp"
#include "emulator.hpp"
#include "folder_setup.hpp"
#include "frame_interpolation.hpp"
#include "game_library.hpp"
#include "game_options.hpp"
#include "game_window.hpp"
#include "hud.hpp"
#include "keyboard_applet.hpp"
#include "keyboard_screen.hpp"
#include "lawn_host.hpp"
#include "vine_host.hpp"
#include "menu_canvas.hpp"
#include "mod_swap.hpp"
#include "mouse_aim.hpp"
#include "options_menu.hpp"
#include "pad_input.hpp"
#include "player.hpp"
#include "repl.hpp"
#include "game_screens.hpp"
#include "set_install.hpp"
#include "slot_link.hpp"
#include "term_signal.hpp"
#include "test_pad.hpp"
#include "title_picker.hpp"

#include <SDL3/SDL_main.h>
#include <lucent/log.h>

#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

namespace z3d::app {
namespace {

// The player's choices for a game, kept in the user folder under the dump's name.
std::filesystem::path storedOptions(const AppConfig &config, const GameSetup &game) {
  return config.userDir / "options" / game.rom.stem().concat(".json");
}

GameOptions loadOptions(const AppConfig &config, const GameSetup &game, bool setReady = true) {
  GameSetup launched = game;
  launched.resolution = config.resolution;
  // The tools run every game on its defaults.
  return {launched, setReady ? config.userDir / game.options : std::filesystem::path(),
          config.hidden ? std::filesystem::path() : storedOptions(config, game)};
}

// A set the picker makes again is read once it has been made: an older one may be another format.
std::vector<GameOptions> loadAll(const AppConfig &config, const GameLibrary &library,
                                 const SetInstall &install) {
  std::vector<GameOptions> options;
  for (const Game &game : library.games()) {
    options.push_back(loadOptions(config, game.setup, !install.wanted(game.setup)));
  }
  return options;
}

// Whether the screens around the game must be made again for `after`.
bool screensChanged(const GameSetup &before, const GameSetup &after) {
  return before.resolution != after.resolution ||
         before.customTextures != after.customTextures;
}

// The Debug menu's saved state for a game, kept in the user folder under the dump's name.
std::filesystem::path debugState(const AppConfig &config, const GameSetup &game) {
  return config.userDir / "states" / game.rom.stem().concat(".state");
}

// Plays a running game until the window closes or the menu is asked for. The game's options and
// a bug report, and a text the game asks for, hold it for their screen on the menu canvas, then the same game plays on; options
// that change its screens make them again around it.
void play(const AppConfig &config, GameWindow &window, PadInput &pad, Emulator &emulator,
          GameOptions &options, const std::string &title, const GameSetup &game) {
  const std::filesystem::path manifest = config.userDir / game.options;
  ModSwap mods(emulator, manifest.parent_path(), options.blockAddress());
  const LawnHost lawn(emulator, manifest);
  const VineHost vines(emulator, manifest);
  DebugTools debug(emulator, manifest, debugState(config, game));
  const auto keyboard = std::make_shared<KeyboardApplet>();
  if (!config.font.empty()) {
    emulator.setKeyboard(keyboard);
  }
  while (!window.closeRequested()) {
    const GameScreens screens(window, emulator, manifest);
    SlotLink link(emulator, pad, manifest);
    const Hud hud(window, emulator, pad, link, screens, options, config.assets, manifest);
    const MouseAim aim(window, emulator, pad, link, manifest);
    FrameInterpolation interpolation(emulator, manifest);
    Player player(emulator, window, mods, options, pad, link, interpolation, *keyboard,
                  config.record);
    bool remake = false;
    while (!remake) {
      const Player::Left left = player.run();
      if (left == Player::Left::Closed || left == Player::Left::Menu) {
        return;
      }
      if (config.font.empty()) {
        lucent::warn("z3d", "no menu font (--font): no screen over the game");
        continue;
      }
      // On Wayland a second presenter on the window's surface is a protocol error.
      const WindowLoan loan(emulator);
      const MenuCanvas canvas(window, config.font, config.assets);
      if (left == Player::Left::Report) {
        const ReportedRun run{title, game, options, mods.patchOn(), mods.texturesOn()};
        (void)BugReportScreen(canvas, window, pad, emulator, config, run).run();
      } else if (left == Player::Left::Keyboard) {
        KeyboardScreen(canvas, window, pad, *keyboard).run();
      } else {
        const GameSetup before = options.setup();
        (void)OptionsMenu(canvas, window, pad, options, title, game.menuFont, false, &debug).run();
        // After a loaded state too: a state carries the options block of the run that made it.
        options.apply(emulator, pad);
        remake = screensChanged(before, options.setup());
        if (remake) {
          applyGameSettings(options.setup());
          window.relayout();
        }
      }
      if (window.closeRequested()) {
        return;
      }
    }
  }
}

// The input tests' pad, when they ask for its channel; after the window, which starts SDL.
std::unique_ptr<TestPad> testPad(const AppConfig &config) {
  return config.testPad ? std::make_unique<TestPad>() : nullptr;
}

int direct(const AppConfig &config, const GameSetup &game, PadInput &pad) {
  GameOptions options = loadOptions(config, game);
  for (const auto &[id, value] : config.options) {
    if (!options.set(id, value)) {
      throw std::invalid_argument("--option " + id + ": no such option or value");
    }
  }
  applyGameSettings(options.setup());
  GameWindow window(config, pad);
  const std::unique_ptr<TestPad> test = testPad(config);
  Emulator emulator(game.rom, window);
  options.apply(emulator, pad);
  if (!config.hidden) {
    play(config, window, pad, emulator, options, config.title, game);
    return 0;
  }
  const GameScreens screens(window, emulator, config.userDir / game.options);
  SlotLink link(emulator, pad, config.userDir / game.options);
  const Hud hud(window, emulator, pad, link, screens, options, config.assets,
                config.userDir / game.options);
  ModSwap mods(emulator, (config.userDir / game.options).parent_path(), options.blockAddress());
  MouseAim aim(window, emulator, pad, link, config.userDir / game.options);
  FrameInterpolation interpolation(emulator, config.userDir / game.options);
  const LawnHost lawn(emulator, config.userDir / game.options);
  const VineHost vines(emulator, config.userDir / game.options);
  DebugTools debug(emulator, config.userDir / game.options, debugState(config, game));
  Repl repl(emulator, window, pad, options, mods, aim, interpolation, debug);
  std::cout << "ready\n" << std::flush;
  repl.serve(std::cin, std::cout);
  return 0;
}

int picker(const AppConfig &config, PadInput &pad) {
  GameWindow window(config, pad);
  const std::unique_ptr<TestPad> test = testPad(config);
  GameLibrary library = GameLibrary::load(config.library);
  if (library.games().empty()) {
    // The tools know no dump yet: the player says where theirs are, and the tools list them.
    if (!config.tools.empty() &&
        !FolderSetup(window, pad, config).run(FolderSetup::Asking::First)) {
      return 0;
    }
    library = GameLibrary::load(config.library);
  }
  if (library.games().empty()) {
    throw std::runtime_error("library " + config.library.string() + " names no games");
  }
  SetInstall install(config.tools, config.userDir);
  std::vector<GameOptions> options = loadAll(config, library, install);
  while (true) {
    std::optional<TitlePicker::Picked> picked;
    {
      const MenuCanvas canvas(window, config.font, config.assets);
      TitlePicker picker(canvas, window, pad, library, options, install, !config.tools.empty());
      picked = picker.run();
    }
    if (!picked) {
      return 0;
    }
    const std::optional<size_t> chosen = picked->game;
    if (!chosen) {
      if (!FolderSetup(window, pad, config).run(FolderSetup::Asking::Again)) {
        return 0;
      }
      library = GameLibrary::load(config.library);
      options = loadAll(config, library, install);
      continue;
    }
    const Game &game = library.games()[*chosen];
    if (install.takeFresh()) {
      // The picker has just set the game up: its options exist now.
      options[*chosen] = loadOptions(config, game.setup);
    }
    lucent::info("z3d", "booting {}", game.title);
    applyGameSettings(options[*chosen].setup());
    window.boot(game.title);
    {
      // The picker's game plays on; one set up just now starts here.
      const std::unique_ptr<Emulator> running =
          picked->emulator ? std::move(picked->emulator)
                           : std::make_unique<Emulator>(game.setup.rom, window);
      options[*chosen].apply(*running, pad);
      play(config, window, pad, *running, options[*chosen], game.title, game.setup);
    }
    if (window.closeRequested()) {
      return 0;
    }
    // The picker's window has the shape of no game: both screens.
    applyGameSettings(GameSetup{});
    window.boot(config.title);
  }
}

} // namespace
} // namespace z3d::app

int main(int argc, char **argv) {
  try {
    const z3d::app::AppConfig config = z3d::app::AppConfig::parse(argc, argv);
    if (!config.help.empty()) {
      std::cout << config.help << '\n';
      return 0;
    }
    if (config.listKeys) {
      z3d::app::PadInput::listKeys(std::cout);
      z3d::app::GameWindow::listKeys(std::cout);
      return 0;
    }
    const z3d::app::TermSignal signals;
    z3d::app::applyCoreSettings(config);
    const z3d::app::CoreLog log;
    z3d::app::PadInput pad;
    if (config.game) {
      return z3d::app::direct(config, *config.game, pad);
    }
    return z3d::app::picker(config, pad);
  } catch (const std::exception &error) {
    lucent::error("z3d", "{}", error.what());
    return 1;
  }
}
