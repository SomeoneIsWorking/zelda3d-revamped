#include "folder_setup.hpp"

#ifdef __ANDROID__
#include "chosen_folders.hpp"
#endif
#include "game_window.hpp"
#include "menu_canvas.hpp"
#include "restart.hpp"

#include "base/player_storage.hpp"
#include "base/refused.hpp"

#include <SDL3/SDL.h>
#include <lucent/log.h>
#include <lucent/text.h>
#include <setup_ui/setup_ui.h>

#include <algorithm>
#include <array>
#include <cstdint>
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
constexpr const char *kDataPlace = "Keep them elsewhere (Tab or Y)";
constexpr const char *kDataHeading = "Your saves and settings go to";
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

// Where the player's data is, for the screen that asks for the dumps; nothing when it is not
// theirs to choose.
std::string dataLine(const AppConfig &config) {
  return config.dataPlace ? "Saves and settings: " + setup::shownFolder(config.userDir)
                          : std::string();
}

#ifdef __ANDROID__
// Android opens the player's files to its own picker's choice alone.
std::optional<std::filesystem::path> chooseFolder(const Ask &what, GameWindow &window,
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
#endif

enum class Answer : uint8_t { Taken, Closed, Moving };

// What the open folder window is for.
enum class Choosing : uint8_t { Nothing, Folder, Data };

Answer ask(const Ask &what, FolderSetup::Asking asking, GameWindow &window, const PadInput &pad,
           const AppConfig &config, setup::PlayerFiles &player, const std::string &refused) {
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
  if (what.take == &setup::PlayerFiles::takeRoms) {
    screen.data_place = dataLine(config);
    screen.data_place_label = kDataPlace;
  }
  std::filesystem::path folder;
  setup_ui::Session session(screen, setup_ui::SessionOptions{},
                            [&](const std::vector<setup_ui::StagedFile> & /*adopted*/) {
                              try {
                                (player.*what.take)(folder);
                                return std::string();
                              } catch (const setup::Refused &why) {
                                return std::string(why.what());
                              }
                            });
  session.refuse(refused);
  setup_ui::ViewOptions options;
  options.font_path = lucent::text::utf8(config.font);
  options.host_renderer = canvas.renderer();
  options.log = [](const std::string &line) {
    lucent::info("menu", "folders: {}", line);
  };
  setup_ui::View view(session, options);
  if (!view.open()) {
    throw std::runtime_error("the setup screen: " + view.last_error());
  }
  lucent::info("menu", "folders: asking {}", what.flag);
  Choosing choosing = Choosing::Nothing;
  const auto take = [&](const std::filesystem::path &chosen) {
    folder = chosen;
    std::string unread;
    // The session adopts only what lies on the disk; ours stands in for one that does not.
    session.add_selected({setup::isChosen(folder) ? config.userDir : folder}, unread);
  };
  while (!window.closeRequested()) {
    (void)window.pollMenu([&view](const SDL_Event &event) {
      view.handle_event(event);
    });
    for (const setup_ui::Request &request : view.poll()) {
      if (request.kind == setup_ui::RequestKind::Cancel && asking == FolderSetup::Asking::Again) {
        lucent::info("menu", "folders: kept {}", what.flag);
        return Answer::Taken;
      }
      if (request.kind != setup_ui::RequestKind::Browse) {
        continue;
      }
#ifdef __ANDROID__
      if (const auto chosen = chooseFolder(what, window, view)) {
        take(*chosen);
      }
      // What was pressed meanwhile is not for the screen.
      (void)view.poll();
#else
      choosing = Choosing::Folder;
      view.choose({.kind = setup_ui::DialogRequest::Kind::Folder}, what.browserHeading);
#endif
      break;
    }
    if (const auto chosen = view.take_choice(); chosen && !chosen->empty()) {
      if (choosing == Choosing::Folder) {
        take(chosen->front());
      } else if (const auto &place = config.dataPlace) {
        const std::string why = place->choose(chosen->front());
        session.refuse(why);
        if (why.empty() && place->chosen()) {
          return Answer::Moving;
        }
      }
    }
    const setup_ui::Status before = session.status();
    session.validate_if_ready();
    if (session.status() == setup_ui::Status::Rejected && before != setup_ui::Status::Rejected) {
      lucent::info("menu", "folders: refused {}", what.flag);
    }
    view.frame();
    if (session.status() == setup_ui::Status::Accepted) {
      lucent::info("menu", "folders: took {}", what.flag);
      return Answer::Taken;
    }
    if (view.take_data_place_request()) {
      lucent::info("menu", "folders: asking for the data");
      choosing = Choosing::Data;
      view.choose(
          {.kind = setup_ui::DialogRequest::Kind::Folder, .start = config.userDir.parent_path()},
          kDataHeading);
    }
  }
  return Answer::Closed;
}

} // namespace

bool FolderSetup::run(Asking asking, const std::string &refused) {
  // The first run asks for the dumps alone: the mods folder holds only what the player adds.
  const std::span asks = asking == Asking::First ? std::span(kAsks).first(1) : std::span(kAsks);
  for (size_t i = 0; i < asks.size();) {
    switch (
        ask(asks[i], asking, window_, pad_, config_, player_, i == 0 ? refused : std::string())) {
    case Answer::Taken:
      ++i;
      break;
    case Answer::Closed:
      return false;
    case Answer::Moving:
      // Its files are open here: it moves between this run and the next.
      restart::whenClosed();
      return false;
    }
  }
  return true;
}

} // namespace z3d::app
