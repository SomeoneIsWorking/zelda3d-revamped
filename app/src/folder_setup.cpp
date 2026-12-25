#include "folder_setup.hpp"

#ifdef __ANDROID__
#include "chosen_folders.hpp"
#endif
#include "game_window.hpp"
#include "menu_canvas.hpp"
#include "restart.hpp"
#include "set_install.hpp"

#include "base/player_storage.hpp"
#include "base/refused.hpp"
#include "base/work.hpp"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <lucent/log.h>
#include <lucent/text.h>
#include <setup_ui/setup_ui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <future>
#include <stdexcept>
#include <string>
#include <vector>

namespace z3d::app {
namespace {

constexpr const char *kTitle = "Zelda3D: Revamped";
constexpr const char *kMessage = "Where are your games?";
constexpr const char *kLabel = "One folder with your game dumps (.3ds or .cci)";
constexpr const char *kHint =
    "Folders in it are looked through too. Texture packs and mods there are found as well, "
    "unpacked or as a .zip, .7z or .tar.";
constexpr const char *kPlays =
    "Plays these, from your own dumps (CRC32 of the whole decrypted file):";
constexpr const char *kNow = "Now: ";
constexpr const char *kNowMods = "Mods also from: ";
constexpr const char *kLooking = "Looking through the folder";
#ifndef __ANDROID__
constexpr const char *kFolderHeading = "Your games folder";
#endif
constexpr const char *kBrowse = "Choose the folder";
constexpr const char *kAgain = "Choose another folder";
constexpr const char *kFooter = "A or Enter: choose the folder";
constexpr const char *kFooterAgain =
    "A or Enter: choose the folder. B or Esc: keep the one you have.";
constexpr const char *kDataPlace = "Keep them elsewhere (Tab or Y)";
constexpr const char *kDataHeading = "Your saves and settings go to";
// On touch the button says it.
constexpr const char *kFooterAgainTouch = "Back: keep the folder you have.";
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
std::optional<std::filesystem::path> chooseFolder(const setup::PlayerFiles &player,
                                                  GameWindow &window, setup_ui::View &view) {
  constexpr Uint32 kAnswerStepMs = 20;
  // Under a name of its own: the folders in use stay known, should this one be refused.
  constexpr std::array kNames{"dumps", "mods", "games"};
  const std::vector<std::filesystem::path> used = player.folders();
  const std::string name = *std::ranges::find_if(kNames, [&used](const char *free) {
    return std::ranges::find(used, ChosenFolders::folder(free)) == used.end();
  });
  ChosenFolders::ask(name);
  std::optional<bool> chosen;
  while (!chosen && !window.closeRequested()) {
    // The screen is told that its pictures went with the app; what is pressed meanwhile is dropped.
    (void)window.pollMenu([&view](const SDL_Event &event) {
      view.handle_event(event);
    });
    SDL_Delay(kAnswerStepMs);
    chosen = ChosenFolders::takeAnswer();
  }
  return chosen.value_or(false) ? std::optional(ChosenFolders::folder(name)) : std::nullopt;
}
#endif

enum class Answer : uint8_t { Taken, Closed, Moving };

// What the open folder window is for.
enum class Choosing : uint8_t { Nothing, Folder, Data };

// The dumps in the folder, looked for on a thread of its own while the window says so; none when
// the window closes meanwhile.
std::optional<setup::Dumps> look(const std::filesystem::path &folder, const setup::Kit &kit,
                                 const AppConfig &config, GameWindow &window,
                                 const MenuCanvas &canvas) {
  constexpr float kTextShare = 1.0F / 18.0F;
  lucent::info("menu", "folders: looking through {}", setup::shownFolder(folder));
  auto found = setup::later([&] {
    return setup::dumpsIn(kit, folder, config.userDir);
  });
  while (found.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
    (void)window.pollMenu();
    if (window.closeRequested()) {
      setup::abandonWork();
      found.wait();
      return std::nullopt;
    }
    const SDL_FPoint size = canvas.size();
    canvas.clear();
    TTF_Text *const words = canvas.label(canvas.font(size.y * kTextShare), kLooking, kMenuText);
    const SDL_FPoint room = textSize(words);
    canvas.draw(words, (size.x - room.x) / 2.0F, (size.y - room.y) / 2.0F);
    canvas.present();
  }
  return found.get();
}

Answer ask(FolderSetup::Asking asking, GameWindow &window, const PadInput &pad,
           const AppConfig &config, setup::PlayerFiles &player, const std::string &refused) {
  const MenuCanvas canvas(window, config);
  setup_ui::Config screen;
  screen.title = kTitle;
  screen.message = kMessage;
  std::string now;
  for (const std::filesystem::path &kept : player.folders()) {
    now += (now.empty() ? kNow : kNowMods) + setup::shownFolder(kept) + "\n";
  }
  screen.hint = now + kHint + "\n" + kPlays + knownDumps(player.kit());
  lucent::info("menu", "folders: {}", now.empty() ? "none set" : now);
  const bool again = asking == FolderSetup::Asking::Again;
  if (pad.lastDevice() == HostDevice::Touch) {
    screen.footer = again ? kFooterAgainTouch : "";
  } else {
    screen.footer = again ? kFooterAgain : kFooter;
  }
  screen.files = {setup_ui::FileSpec{"games", "", kLabel}};
  screen.placement = setup_ui::Placement::Adopt;
  screen.browse_label = kBrowse;
  screen.again_label = kAgain;
  screen.data_place = dataLine(config);
  screen.data_place_label = kDataPlace;
  std::filesystem::path folder;
  setup::Dumps found;
  setup_ui::Session session(screen, setup_ui::SessionOptions{},
                            [&](const std::vector<setup_ui::StagedFile> & /*adopted*/) {
                              try {
                                player.takeFolder(folder, found);
                                if (again) {
                                  // What it holds may be new: the sets take it in.
                                  forgetSets(player.kit(), config.userDir);
                                }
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
  lucent::info("menu", "folders: asking");
  Choosing choosing = Choosing::Nothing;
  const auto take = [&](const std::filesystem::path &chosen) {
    auto dumps = look(chosen, player.kit(), config, window, canvas);
    if (!dumps) {
      return;
    }
    folder = chosen;
    found = *std::move(dumps);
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
        lucent::info("menu", "folders: kept");
        return Answer::Taken;
      }
      if (request.kind != setup_ui::RequestKind::Browse) {
        continue;
      }
#ifdef __ANDROID__
      if (const auto chosen = chooseFolder(player, window, view)) {
        take(*chosen);
      }
      // What was pressed meanwhile is not for the screen.
      (void)view.poll();
#else
      choosing = Choosing::Folder;
      view.choose({.kind = setup_ui::DialogRequest::Kind::Folder}, kFolderHeading);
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
      lucent::info("menu", "folders: refused");
    }
    view.frame();
    if (session.status() == setup_ui::Status::Accepted) {
      lucent::info("menu", "folders: took");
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
  switch (ask(asking, window_, pad_, config_, player_, refused)) {
  case Answer::Taken:
    return true;
  case Answer::Closed:
    return false;
  case Answer::Moving:
    break;
  }
  // Its files are open here: it moves between this run and the next.
  restart::whenClosed();
  return false;
}

} // namespace z3d::app
