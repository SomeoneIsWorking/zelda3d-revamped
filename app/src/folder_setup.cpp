#include "folder_setup.hpp"

#include "folder_browser.hpp"
#ifdef __ANDROID__
#include "chosen_folders.hpp"
#endif
#include "game_window.hpp"
#include "menu_canvas.hpp"

#include "base/player_storage.hpp"
#include "base/refused.hpp"

#include <SDL3/SDL.h>
#include <lucent/log.h>
#include <lucent/text.h>
#include <setup_ui/setup_ui.h>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace z3d::app {
namespace {

struct Ask {
  // The app's flag for the same folder.
  const char *flag;
  const std::filesystem::path &(setup::PlayerFiles::*kept)() const;
  void (setup::PlayerFiles::*take)(const std::filesystem::path &);
  const char *message;
  const char *label;
  const char *hint;
  const char *browserHeading;
  // Whether the dumps we know are listed under the hint.
  bool listsDumps;
};

constexpr const char *kTitle = "Zelda3D: Revamped";
constexpr const char *kNow = "Now: ";
constexpr const char *kBrowse = "Choose the folder";
constexpr const char *kAgain = "Choose another folder";
constexpr const char *kFooter = "A or Enter: choose the folder";
constexpr const char *kFooterAgain =
    "A or Enter: choose the folder. B or Esc: keep the one you have.";
// On touch the button says it.
constexpr const char *kFooterAgainTouch = "Back: keep the folder you have.";
constexpr std::array kAsks{
    Ask{"--roms", &setup::PlayerFiles::roms, &setup::PlayerFiles::takeRoms,
        "Where are your 3DS games?", "The folder with your game dumps (.3ds or .cci)",
        "Plays these, from your own dumps (CRC32 of the whole decrypted file):",
        "Your games folder", true},
    Ask{"--mods", &setup::PlayerFiles::mods, &setup::PlayerFiles::takeMods,
        "Where are your mod downloads?", "The folder with your mod downloads",
        "Optional: a texture pack, or a base mod you downloaded yourself. Setting a game up "
        "downloads the base mods it has no copy of. A .zip, .tar or .7z left there is unpacked "
        "for you.",
        "Your mods folder", false},
};

// Each game's edition with the CRC32 of its dump, a line each.
std::string knownDumps(const setup::Kit &kit) {
  std::string lines;
  for (const setup::GameName &game : setup::kGames) {
    const setup::GameSet set = setup::GameSet::load(kit, game);
    for (const setup::KnownDump &dump : set.knownDumps) {
      lines += "\n" + set.dump + ": " + dump.crc32;
    }
  }
  return lines;
}

#ifdef __ANDROID__
// Android opens the player's files to its own picker's choice alone.
std::optional<std::filesystem::path> chooseFolder(const Ask &what, const MenuCanvas & /*canvas*/,
                                                  GameWindow &window, const PadInput & /*pad*/,
                                                  setup_ui::View &view) {
  constexpr Uint32 kAnswerStepMs = 20;
  const auto which = what.take == &setup::PlayerFiles::takeRoms ? ChosenFolders::Which::Dumps
                                                                : ChosenFolders::Which::Mods;
  ChosenFolders::ask(which);
  std::optional<bool> chosen;
  while (!chosen && !window.closeRequested()) {
    // The screen is told that its pictures went with the app; what is pressed meanwhile is dropped.
    (void)window.pollMenu([&view](const SDL_Event &event) {
      view.handle_event(event);
    });
    SDL_Delay(kAnswerStepMs);
    chosen = ChosenFolders::takeAnswer();
  }
  return chosen.value_or(false) ? std::optional(ChosenFolders::folder(which)) : std::nullopt;
}
#else
// Where the browser opens.
std::filesystem::path home() {
  const char *folder = SDL_GetUserFolder(SDL_FOLDER_HOME);
  if (folder == nullptr) {
    return "/";
  }
  // SDL's folder ends in a separator.
  const std::filesystem::path path = std::filesystem::path(folder).lexically_normal();
  return path.has_filename() ? path : path.parent_path();
}

std::optional<std::filesystem::path> chooseFolder(const Ask &what, const MenuCanvas &canvas,
                                                  GameWindow &window, const PadInput &pad,
                                                  setup_ui::View & /*view*/) {
  return FolderBrowser(canvas, window, pad, what.browserHeading, home()).run();
}
#endif

// False when the window closes before the question is answered.
bool ask(const Ask &what, FolderSetup::Asking asking, GameWindow &window, const PadInput &pad,
         const AppConfig &config, setup::PlayerFiles &player) {
  const MenuCanvas canvas(window, config);
  setup_ui::Config screen;
  screen.title = kTitle;
  screen.message = what.message;
  const std::filesystem::path &kept = (player.*what.kept)();
  const std::string now = kept.empty() ? "" : setup::shownFolder(kept);
  screen.hint = now.empty() ? std::string(what.hint) : kNow + now + "\n" + what.hint;
  if (what.listsDumps) {
    screen.hint += knownDumps(player.kit());
  }
  lucent::info("menu", "folders: {} is {}", what.flag, now.empty() ? "not set" : now);
  const bool again = asking == FolderSetup::Asking::Again;
  if (pad.lastDevice() == HostDevice::Touch) {
    screen.footer = again ? kFooterAgainTouch : "";
  } else {
    screen.footer = again ? kFooterAgain : kFooter;
  }
  screen.files = {setup_ui::FileSpec{what.flag, "", what.label}};
  screen.placement = setup_ui::Placement::Adopt;
  screen.browse_label = kBrowse;
  screen.again_label = kAgain;
  std::filesystem::path folder;
  setup_ui::Session session(screen, setup_ui::SessionOptions{},
                            [&](const std::vector<setup_ui::StagedFile> & /*adopted*/) {
                              try {
                                (player.*what.take)(folder);
                                return std::string();
                              } catch (const setup::Refused &refused) {
                                return std::string(refused.what());
                              }
                            });
  setup_ui::ViewOptions options;
  options.font_path = lucent::text::utf8(config.font);
  options.host_renderer = canvas.renderer();
  setup_ui::View view(session, options);
  if (!view.open()) {
    throw std::runtime_error("the setup screen: " + view.last_error());
  }
  lucent::info("menu", "folders: asking {}", what.flag);
  while (!window.closeRequested()) {
    (void)window.pollMenu([&view](const SDL_Event &event) {
      view.handle_event(event);
    });
    for (const setup_ui::Request &request : view.poll()) {
      if (request.kind == setup_ui::RequestKind::Cancel && asking == FolderSetup::Asking::Again) {
        lucent::info("menu", "folders: kept {}", what.flag);
        return true;
      }
      if (request.kind != setup_ui::RequestKind::Browse) {
        continue;
      }
      if (const auto chosen = chooseFolder(what, canvas, window, pad, view)) {
        folder = *chosen;
        std::string refused;
        // The session adopts only what lies on the disk; ours stands in for one that does not.
        session.add_selected({setup::isChosen(folder) ? config.userDir : folder}, refused);
      }
      // What was pressed in the browser is not for the screen.
      (void)view.poll();
      break;
    }
    const setup_ui::Status before = session.status();
    session.validate_if_ready();
    if (session.status() == setup_ui::Status::Rejected && before != setup_ui::Status::Rejected) {
      lucent::info("menu", "folders: refused {}", what.flag);
    }
    view.frame();
    if (session.status() == setup_ui::Status::Accepted) {
      lucent::info("menu", "folders: took {}", what.flag);
      return true;
    }
  }
  return false;
}

} // namespace

bool FolderSetup::run(Asking asking) {
  // The first run asks for the dumps alone: the mods folder holds only what the player adds.
  const std::span asks = asking == Asking::First ? std::span(kAsks).first(1) : std::span(kAsks);
  return std::ranges::all_of(asks, [this, asking](const Ask &what) {
    return ask(what, asking, window_, pad_, config_, player_);
  });
}

} // namespace z3d::app
