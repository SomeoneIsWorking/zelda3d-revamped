// z3d: plays 3DS games on Azahar's core in a window, from its title picker or a direct launch,
// or, with --hidden, runs one frame by frame from stdin lines for the tools (repl.hpp).
// Flags: app_config.hpp.
#include "achievement_book.hpp"
#include "asked_name.hpp"
#include "achievements.hpp"
#include "app_config.hpp"
#include "app_update.hpp"
#include "area_load.hpp"
#include "bug_report_screen.hpp"
#ifdef __ANDROID__
#include "chosen_folders.hpp"
#include "handed_dumps_android.hpp"
#endif
#include "core_log.hpp"
#include "core_settings.hpp"
#include "debug_tools.hpp"
#include "emulator.hpp"
#include "fast_forward.hpp"
#include "folder_setup.hpp"
#include "frame_interpolation.hpp"
#include "game_library.hpp"
#include "game_options.hpp"
#include "game_window.hpp"
#include "hud.hpp"
#include "keyboard_applet.hpp"
#include "name_keyboard.hpp"
#include "kept_play.hpp"
#include "language.hpp"
#include "lawn_host.hpp"
#include "vine_host.hpp"
#include "menu_canvas.hpp"
#include "mod_swap.hpp"
#include "mouse_aim.hpp"
#include "ocarina_listener.hpp"
#include "offered_name.hpp"
#include "options_menu.hpp"
#include "package_files.hpp"
#include "pad_input.hpp"
#include "player.hpp"
#include "players_data.hpp"
#include "recomp_launcher.hpp"
#include "repl.hpp"
#include "restart.hpp"
#include "run_mark.hpp"
#include "saves_copy.hpp"
#include "game_screens.hpp"
#include "screen_view.hpp"
#include "set_install.hpp"
#include "slot_link.hpp"
#include "suspended_game.hpp"
#include "term_signal.hpp"
#include "test_pad.hpp"
#include "debug_channel.hpp"
#include "typed_name.hpp"
#include "title_picker.hpp"

#include "base/refused.hpp"

#include <SDL3/SDL_main.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <lucent/log.h>
#include <self_update/self_update.h>

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

namespace z3d::app {
namespace {

// Exit statuses recomplauncher.json has words for.
constexpr int kDumpRefused = 3;
constexpr int kSavesNotCopied = 4;

// The player's choices for a game, kept in the user folder under the dump's name.
std::filesystem::path storedOptions(const AppConfig &config, const GameSetup &game) {
  // A launcher writes its settings there too, by a name that no dump's changes
  // (recomplauncher.json).
  const std::filesystem::path name =
      config.launched && !game.name.empty() ? std::filesystem::path(game.name) : game.rom.stem();
  return config.userDir / "options" / std::filesystem::path(name).concat(".json");
}

GameOptions loadOptions(const AppConfig &config, const GameSetup &game, bool setReady = true) {
  GameSetup launched = game;
  launched.resolution = config.resolution;
  // The tools run every game on its defaults.
  return {launched,
          {setReady ? config.userDir / game.options : std::filesystem::path(),
           config.hidden ? std::filesystem::path() : storedOptions(config, game)}};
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

// The player's language for every game.
Language gamesLanguage(const AppConfig &config) {
  return Language(config.userDir / "language.json");
}

// Whether the screens around the game must be made again for `after`.
bool screensChanged(const GameSetup &before, const GameSetup &after) {
  return before.resolution != after.resolution || before.texturePack != after.texturePack;
}

// The Debug menu's saved state for a game, kept in the user folder under the dump's name.
std::filesystem::path debugState(const AppConfig &config, const GameSetup &game) {
  return config.userDir / "states" / game.rom.stem().concat(".state");
}

// The achievements of `games`. The kit's lists are the app's own; a direct launch without a kit has
// its game's set alone.
AchievementBook achievementBook(const AppConfig &config, const std::vector<GameSetup> &games) {
  std::vector<AchievementBook::Source> sources;
  for (const GameSetup &game : games) {
    const std::filesystem::path installed = config.userDir / game.options;
    sources.push_back({.manifest = config.kit.empty()
                                       ? installed
                                       : setup::Kit(config.kit).path("prebuilt/" + game.name) /
                                             installed.filename(),
                       .set = installed.parent_path()});
  }
  return {sources, {.kept = config.userDir / "achievements", .openSu = config.openSuAchievements}};
}

std::vector<GameSetup> setupsOf(const GameLibrary &library) {
  std::vector<GameSetup> games;
  for (const Game &game : library.games()) {
    games.push_back(game.setup);
  }
  return games;
}

// What a game reads only as it boots.
SuspendedGame::Boot bootOptions(const Language &language, const GameOptions &options) {
  return {language.system(), options.setup().romfsLayers};
}

// How a game is being gone into: with what it booted, and what to go on with, if anything.
struct Entered {
  SuspendedGame::Boot boot;
  // The play from before a boot for an option it reads as it boots.
  std::optional<PlayKeeper::Kept> kept;
  // The state an earlier run of the app was left in, loaded already.
  std::optional<SuspendedGame::Left> left;
};

// The next boot of a game that is to be played on, with the play to go back to if one was under
// way.
struct BootAgain {
  std::optional<PlayKeeper::Kept> kept;
};

// Plays a running game until the window closes or the menu is asked for, or it is to boot again for
// an option it reads as it boots. The game's options and a bug report, and a text the game asks
// for, hold it for their screen on the menu canvas, then the same game plays on; options that
// change its screens make them again around it.
std::optional<BootAgain> play(const AppConfig &config, GameWindow &window, PadInput &pad,
                              Emulator &emulator, GameOptions &options, Language &language,
                              AchievementBook &book, const std::string &title,
                              const GameSetup &game, SuspendedGame &suspended, UnseenBoot *unseen,
                              const Entered &entered) {
  const std::filesystem::path manifest = config.userDir / game.options;
  ModSwap mods(emulator, manifest.parent_path(), options.blockAddress());
  const LawnHost lawn(emulator, manifest);
  const VineHost vines(emulator, manifest);
  const AreaLoad load(emulator, manifest);
  DebugTools debug(emulator, {.manifest = manifest,
                              .state = debugState(config, game),
                              .used = entered.left && entered.left->debugged});
  const Achievements achievements(emulator, debug, book, manifest);
  const auto keyboard = std::make_shared<KeyboardApplet>();
  // Without the art there is no keyboard to ask on, and the core's stand-in answers.
  const bool asks = !config.assets.empty();
  if (asks) {
    emulator.setKeyboard(keyboard);
  }
  LinkName named(emulator, manifest);
  AskedName &name = named.asks() && asks ? static_cast<AskedName &>(named) : *keyboard;
  PlayKeeper keeper(emulator, debug, manifest);
  FastForward fast(emulator, options);
  BootAgain again;
  std::optional<SuspendedGame::Playing> playing;
  // Left in the options, it is come back to there.
  bool held = entered.left && entered.left->held;
  const auto boots = [&] {
    const PlayKeeper::Answer answer = keeper.ask();
    if (answer == PlayKeeper::Answer::Kept) {
      again.kept = keeper.take();
    }
    return answer != PlayKeeper::Answer::Later;
  };
  std::optional<DebugChannel> channel;
  if (config.debugChannel != 0) {
    channel.emplace(config.debugChannel);
  }
  while (!window.closeRequested()) {
    const GameScreens screens(window, emulator, manifest);
    const ScreenView view(window, emulator, options, mods, manifest);
    SlotLink link(emulator, pad, manifest);
    Hud hud(window, emulator, pad, {link, screens, achievements, fast}, options,
            {config.assets, manifest});
    const TypedName typed(emulator, window, pad, manifest);
    MouseAim aim(window, emulator, pad, link, manifest);
    const OcarinaListener listener(emulator, link, options, config, manifest);
    FrameInterpolation interpolation(emulator, manifest);
    Player player(emulator, window, mods, options, pad, link, interpolation, fast, name,
                  config.record);
    Repl repl(emulator, window, pad, options, mods, aim, interpolation, debug);
    if (channel) {
      player.setCommands([&channel, &repl] {
        channel->answer([&repl](const std::string &line) {
          return repl.execute(line);
        });
      });
    }
    if (unseen != nullptr) {
      if (entered.kept) {
        (void)keeper.goBack(*entered.kept, window);
      }
      unseen->shown(emulator);
      unseen = nullptr;
    }
    if (!playing) {
      playing.emplace(
          suspended, emulator, game, entered.boot,
          SuspendedGame::Playing::Asked{.debugged =
                                            [&debug] {
                                              return debug.uses() != 0;
                                            },
                                        // The core's states leave the console's own keyboard out.
                                        .refusal =
                                            [&keyboard] {
                                              return std::string(
                                                  keyboard->waiting() ? "The keyboard is up." : "");
                                            }});
    }
    bool remake = false;
    while (!remake) {
      player.setBoots(bootOptions(language, options) != entered.boot ? std::function<bool()>(boots)
                                                                     : nullptr);
      const Player::Left left = std::exchange(held, false) ? Player::Left::Settings : player.run();
      if (left == Player::Left::Closed || left == Player::Left::Menu) {
        return std::nullopt;
      }
      if (left == Player::Left::Keyboard) {
        NameKeyboard({emulator, window, pad, hud}, name,
                     offeredName(config.userDir, manifest.parent_path().filename().string()))
            .run();
        continue;
      }
      // A save on its way to the card gets there first.
      if (left == Player::Left::Boot) {
        lucent::info("z3d", "booting again, {}", again.kept ? "to the same place" : "to the title");
        (void)emulator.settle();
        if (again.kept) {
          playing->keepOverBoot();
        }
        return again;
      }
      if (config.font.empty()) {
        lucent::warn("z3d", "no menu font (--font): no screen over the game");
        continue;
      }
      // On Wayland a second presenter on the window's surface is a protocol error.
      const WindowLoan loan(emulator);
      const MenuCanvas canvas(window, config);
      playing->hold(true);
      if (left == Player::Left::Report) {
        const ReportedRun run{title, game, options, mods.patchOn(), mods.texturesOn()};
        (void)BugReportScreen(canvas, window, pad, emulator, config, run).run();
      } else {
        const GameSetup before = options.setup();
        const OptionsMenu::Left closed =
            OptionsMenu(canvas, window, pad, &options, title, game.menuFont,
                        {.titles = !config.game,
                         .language = &language,
                         .debug = &debug,
                         .achievements = book.game(manifest.parent_path())})
                .run();
        if (closed == OptionsMenu::Left::ForTitles) {
          return std::nullopt;
        }
        // After a loaded state too: a state carries the options block of the run that made it.
        options.apply(emulator, pad);
        remake = screensChanged(before, options.setup());
        if (remake) {
          applyGameSettings(options.setup());
          window.relayout();
        }
      }
      playing->hold(false);
      if (window.closeRequested()) {
        return std::nullopt;
      }
    }
  }
  return std::nullopt;
}

// Boots a game and plays it, again for each option it reads as it boots, until the player leaves
// it. `left`: the state to go on with; false when it did not load, and nothing was played.
bool bootAndPlay(const AppConfig &config, GameWindow &window, PadInput &pad, GameOptions &options,
                 Language &language, AchievementBook &book, SuspendedGame &suspended,
                 const std::string &title, const GameSetup &game,
                 const std::optional<SuspendedGame::Left> &left = std::nullopt) {
  Entered entered{.boot = left ? left->boot : bootOptions(language, options),
                  .kept = std::nullopt,
                  .left = left};
  while (true) {
    // The window keeps the last picture until the play goes on.
    std::optional<UnseenBoot> unseen;
    if (entered.kept || entered.left) {
      unseen.emplace();
    }
    const auto running = std::make_unique<Emulator>(game.rom, window, entered.boot.language);
    if (entered.left && !suspended.load(*running, *entered.left)) {
      return false;
    }
    options.apply(*running, pad);
    std::optional<BootAgain> again =
        play(config, window, pad, *running, options, language, book, title, game, suspended,
             unseen ? &*unseen : nullptr, entered);
    if (!again) {
      suspended.quit(game.name);
      return true;
    }
    entered = {.boot = bootOptions(language, options),
               .kept = std::move(again->kept),
               .left = std::nullopt};
    applyGameSettings(options.setup());
    window.relayout();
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
  // The tools' runs keep their user folder's own.
  std::optional<Language> language;
  if (!config.hidden) {
    language = gamesLanguage(config);
  }
  AchievementBook book = achievementBook(config, {game});
  if (language) {
    SuspendedGame suspended(window, config.userDir);
    bootAndPlay(config, window, pad, options, *language, book, suspended, config.title, game);
    return 0;
  }
  Emulator emulator(game.rom, window);
  options.apply(emulator, pad);
  const GameScreens screens(window, emulator, config.userDir / game.options);
  ModSwap mods(emulator, (config.userDir / game.options).parent_path(), options.blockAddress());
  const ScreenView view(window, emulator, options, mods, config.userDir / game.options);
  SlotLink link(emulator, pad, config.userDir / game.options);
  DebugTools debug(emulator,
                   {.manifest = config.userDir / game.options, .state = debugState(config, game)});
  const Achievements achievements(emulator, debug, book, config.userDir / game.options);
  const FastForward fast(emulator, options);
  const Hud hud(window, emulator, pad, {link, screens, achievements, fast}, options,
                {config.assets, config.userDir / game.options});
  MouseAim aim(window, emulator, pad, link, config.userDir / game.options);
  FrameInterpolation interpolation(emulator, config.userDir / game.options);
  const LawnHost lawn(emulator, config.userDir / game.options);
  const VineHost vines(emulator, config.userDir / game.options);
  const AreaLoad load(emulator, config.userDir / game.options);
  Repl repl(emulator, window, pad, options, mods, aim, interpolation, debug);
  std::cout << "ready\n" << std::flush;
  repl.serve(std::cin, std::cout);
  return 0;
}

// Plays a game of the library until the player leaves it; bootAndPlay's answer.
bool playGame(const AppConfig &config, GameWindow &window, PadInput &pad, const Game &game,
              GameOptions &options, Language &language, AchievementBook &book,
              SuspendedGame &suspended,
              const std::optional<SuspendedGame::Left> &left = std::nullopt) {
  lucent::info("z3d", "booting {}", game.title);
  GameSetup setup = options.setup();
  if (left) {
    setup.romfsLayers = left->boot.layers;
  }
  applyGameSettings(setup);
  window.boot(game.title);
  return bootAndPlay(config, window, pad, options, language, book, suspended, game.title,
                     game.setup, left);
}

// What stands in the window until a game that is gone on with has its first picture.
void showLoading(GameWindow &window, const AppConfig &config) {
  constexpr float kTall = 0.06F;
  const MenuCanvas canvas(window, config);
  const SDL_FPoint size = canvas.size();
  TTF_Text *const words = canvas.label(canvas.font(size.y * kTall), "Loading", kMenuDim);
  int width = 0;
  int height = 0;
  TTF_GetTextSize(words, &width, &height);
  canvas.clear();
  canvas.draw(words, (size.x - static_cast<float>(width)) / 2.0F,
              (size.y - static_cast<float>(height)) / 2.0F);
  canvas.present();
}

// --play: one game, without the picker; leaving it ends the app.
int straight(const AppConfig &config, PadInput &pad) {
  const setup::Kit kit(config.kit);
  setup::PlayerFiles player(kit, config.userDir);
  takeHanded(kit, player, config);
  GameWindow window(config, pad);
  const std::unique_ptr<TestPad> test = testPad(config);
  SetInstall install(kit, player, config.userDir);
  FolderSetup folders(window, config, player);
  while (player.dumps().empty()) {
    const MenuCanvas canvas(window, config);
    std::vector<GameOptions> none;
    if (!TitlePicker(canvas, window, pad, GameLibrary(), none, install, {.folders = &folders})
             .run()) {
      return 0;
    }
  }
  const GameLibrary library = GameLibrary::load(kit, player);
  const auto game = std::ranges::find(library.games(), config.play, [](const Game &known) {
    return known.setup.name;
  });
  if (game == library.games().end()) {
    throw setup::Refused("No dump of " + std::string(setup::gameNamed(config.play).title));
  }
  const auto index = static_cast<size_t>(game - library.games().begin());
  std::vector<GameOptions> options = loadAll(config, library, install);
  if (install.wanted(game->setup)) {
    const MenuCanvas canvas(window, config);
    if (!TitlePicker(canvas, window, pad, library, options, install, {}).setUp(index)) {
      return 0;
    }
    options[index] = loadOptions(config, game->setup);
  }
  AchievementBook book = achievementBook(config, {game->setup});
  Language language = gamesLanguage(config);
  SuspendedGame suspended(window, config.userDir);
  playGame(config, window, pad, *game, options[index], language, book, suspended);
  return 0;
}

#ifdef __ANDROID__
// Sets up the games whose dumps a computer handed over, with nobody at the screen, and tells it.
void setUpHanded(const AppConfig &config, GameWindow &window, PadInput &pad,
                 const GameLibrary &library, std::vector<GameOptions> &options, SetInstall &install,
                 HandedDumps &handed) {
  std::string failure;
  {
    const MenuCanvas canvas(window, config);
    TitlePicker picker(canvas, window, pad, library, options, install, {});
    for (size_t i = 0; i < library.games().size() && failure.empty(); ++i) {
      if (install.wanted(library.games()[i].setup) &&
          !picker.setUp(i, TitlePicker::Failure::Left)) {
        if (window.closeRequested()) {
          // Gone on with at the next start.
          return;
        }
        failure = library.games()[i].title + " could not be set up: " + install.failure();
      }
    }
  }
  if (install.takeFresh()) {
    options = loadAll(config, library, install);
  }
  handed.answer(failure);
}
#endif

// The games that can be booted as they are.
std::vector<GameSetup> readyGames(const GameLibrary &library, const SetInstall &install) {
  std::vector<GameSetup> ready = setupsOf(library);
  std::erase_if(ready, [&install](const GameSetup &game) {
    return install.wanted(game);
  });
  return ready;
}

// `ended`: the report of a last run that did not end in order, or empty.
int picker(const AppConfig &config, PadInput &pad, const std::filesystem::path &ended) {
  GameWindow window(config, pad);
  const std::unique_ptr<TestPad> test = testPad(config);
  const setup::Kit kit(config.kit);
  setup::PlayerFiles player(kit, config.userDir);
  takeFolders(player, config);
#ifdef __ANDROID__
  HandedDumps handed(player, config.userDir);
  std::string refused = handed.take();
#else
  std::string refused;
#endif
  GameLibrary library = GameLibrary::load(kit, player);
  SetInstall install(kit, player, config.userDir);
  std::vector<GameOptions> options = loadAll(config, library, install);
#ifdef __ANDROID__
  if (handed.waiting()) {
    setUpHanded(config, window, pad, library, options, install, handed);
  }
#endif
  AchievementBook book = achievementBook(config, setupsOf(library));
  Language language = gamesLanguage(config);
  // A launcher that started the app brings new versions itself; Android's package is not released.
  std::optional<AppUpdate> update;
#ifndef __ANDROID__
  if (!config.launched) {
    update.emplace(config);
  }
#endif
  // Said until a game is played.
  std::filesystem::path lastRun = ended;
  FolderSetup folders(window, config, player);
  SuspendedGame suspended(window, config.userDir);
  if (const std::optional<SuspendedGame::Left> left =
          suspended.next(readyGames(library, install))) {
    const auto index = static_cast<size_t>(std::ranges::find(library.games(), left->game,
                                                             [](const Game &known) {
                                                               return known.setup.name;
                                                             }) -
                                           library.games().begin());
    showLoading(window, config);
    (void)playGame(config, window, pad, library.games()[index], options[index], language, book,
                   suspended, left);
    if (window.closeRequested()) {
      return 0;
    }
    applyGameSettings(GameSetup{});
    window.boot(config.title);
  }
  std::string on;
  while (true) {
    std::optional<TitlePicker::Picked> picked;
    {
      const MenuCanvas canvas(window, config);
      TitlePicker picker(canvas, window, pad, library, options, install,
                         {.update = update ? &*update : nullptr,
                          .folders = &folders,
                          .language = &language,
                          .achievements = &book,
                          .lastRun = lastRun,
                          .on = on,
                          .refused = std::exchange(refused, {})});
      picked = picker.run();
      on = picker.on();
    }
    if (!picked) {
      return 0;
    }
    const std::optional<size_t> chosen = picked->game;
    if (!chosen) {
      library = GameLibrary::load(kit, player);
      options = loadAll(config, library, install);
      book = achievementBook(config, setupsOf(library));
      continue;
    }
    const Game &game = library.games()[*chosen];
    if (install.takeFresh()) {
      // The picker has just set the game up: its options exist now.
      options[*chosen] = loadOptions(config, game.setup);
    }
    lastRun.clear();
    playGame(config, window, pad, game, options[*chosen], language, book, suspended);
    if (window.closeRequested()) {
      return 0;
    }
    // The picker's window has the shape of no game: both screens.
    applyGameSettings(GameSetup{});
    window.boot(config.title);
  }
}

int run(int argc, char **argv) {
  std::optional<RunMark> mark;
  try {
    AppConfig config = AppConfig::parse(argc, argv);
    if (!config.help.empty()) {
      std::cout << config.help << '\n';
      return 0;
    }
    if (config.listKeys) {
      PadInput::listKeys(std::cout);
      GameWindow::listKeys(std::cout);
      return 0;
    }
    if (config.dataPlace) {
      const std::optional<std::filesystem::path> data = playersData(*config.dataPlace);
      if (!data) {
        return 0;
      }
      config.userDir = *data;
    }
    if (config.launched) {
      try {
        copySaves(config.ownUserDirs, config.userDir);
      } catch (const std::exception &error) {
        // Not played without them: a new save would keep the player's own out for good.
        lucent::error("z3d", "saves: {}", error.what());
        return kSavesNotCopied;
      }
    }
#ifdef __ANDROID__
    ChosenFolders::open();
#endif
    if (!config.setUp.empty()) {
      return setUpAlone(config);
    }
    if (config.prepare) {
      return prepareAlone(config);
    }
    const PackageFiles::OwnVulkan vulkan;
    const TermSignal signals;
    // The tools end their runs as they like.
    if (!config.hidden) {
      mark.emplace(config.userDir);
    }
    lucent::info("z3d", "version {}, {}", AppUpdate::version(), AppUpdate::build());
    applyCoreSettings(config);
    const CoreLog log;
    const RecompLauncher launcher(AppUpdate::version());
    // The tools' runs keep to the pad's own icons.
    PadInput pad(config.testPad,
                 config.hidden ? std::filesystem::path() : config.userDir / "button_icons.json");
    if (config.game) {
      return direct(config, *config.game, pad);
    }
    if (!config.play.empty()) {
      return straight(config, pad);
    }
    return picker(config, pad, mark ? mark->report() : std::filesystem::path());
  } catch (const setup::Refused &refused) {
    lucent::error("z3d", "{}", refused.what());
    return kDumpRefused;
  } catch (const std::exception &error) {
    lucent::error("z3d", "{}", error.what());
    RunMark::note(std::string("an error: ") + error.what());
    return 1;
  }
}

} // namespace
} // namespace z3d::app

int main(int argc, char **argv) {
  // First, before anything is opened: it finishes or undoes an update that was cut off.
  if (const auto ended = self_update::startup(argc, argv, z3d::app::AppUpdate::version())) {
    return *ended;
  }
  const int ended = z3d::app::run(argc, argv);
  if (z3d::app::restart::asked()) {
    return z3d::app::restart::now(argc, argv);
  }
  // Last, with everything closed: a new version the player asked for takes this one's place.
  return self_update::finish(ended);
}
