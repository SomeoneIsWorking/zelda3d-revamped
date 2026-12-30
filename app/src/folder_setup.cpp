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
#include <lucent/log.h>
#include <lucent/text.h>
#include <setup_ui/setup_ui.h>
#include <setup_ui/system_dialog.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <future>
#include <stdexcept>

namespace z3d::app {
namespace {

constexpr const char *kTitle = "Zelda3D: Revamped";
constexpr const char *kLooking = "Looking through the folder";
constexpr const char *kGamesHeading = "Games folder";
constexpr const char *kDataHeading = "Saves and settings go to";

} // namespace

#ifdef __ANDROID__
// Android opens the player's files to its own picker's choice alone.
std::optional<std::filesystem::path> FolderSetup::choose(const MenuCanvas & /*canvas*/,
                                                         const std::string & /*heading*/,
                                                         const std::filesystem::path & /*start*/,
                                                         const Behind & /*behind*/) {
  constexpr Uint32 kAnswerStepMs = 20;
  // Under a name of its own: the folders in use, two and each dump's, stay known.
  constexpr std::array kNames{"dumps", "mods", "games", "more", "others"};
  const auto used = [this](const std::string &name) {
    const std::string folder = ChosenFolders::folder(name).string();
    const auto in = [&folder](const std::filesystem::path &path) {
      return path == folder || path.string().starts_with(folder + "/");
    };
    return std::ranges::any_of(player_.folders(), in) ||
           std::ranges::any_of(player_.dumps(), [&in](const auto &dump) {
             return in(dump.second);
           });
  };
  const std::string name = *std::ranges::find_if_not(kNames, used);
  ChosenFolders::ask(name);
  std::optional<bool> chosen;
  while (!chosen && !window_.closeRequested()) {
    // What is pressed meanwhile is dropped.
    (void)window_.pollMenu();
    SDL_Delay(kAnswerStepMs);
    chosen = ChosenFolders::takeAnswer();
  }
  return chosen.value_or(false) ? std::optional(ChosenFolders::folder(name)) : std::nullopt;
}
#else
std::optional<std::filesystem::path> FolderSetup::choose(const MenuCanvas &canvas,
                                                         const std::string &heading,
                                                         const std::filesystem::path &start,
                                                         const Behind &behind) {
  const setup_ui::SystemDialog dialog({.kind = setup_ui::DialogRequest::Kind::Folder,
                                       .window = window_.sdlWindow(),
                                       .start = start,
                                       .title = heading});
  while (!window_.closeRequested()) {
    (void)window_.pollMenu();
    const setup_ui::SystemDialog::Answer answer = dialog.answer();
    switch (answer.state) {
    case setup_ui::SystemDialog::State::Open:
      break;
    case setup_ui::SystemDialog::State::Chosen:
      return answer.paths.empty() ? std::nullopt : std::optional(answer.paths.front());
    case setup_ui::SystemDialog::State::Dismissed:
      return std::nullopt;
    case setup_ui::SystemDialog::State::Failed:
      lucent::info("menu", "folders: no window of the system's: {}", answer.error);
      return list(canvas, heading, start);
    }
    behind({});
  }
  return std::nullopt;
}
#endif

std::optional<std::filesystem::path> FolderSetup::list(const MenuCanvas &canvas,
                                                       const std::string &heading,
                                                       const std::filesystem::path &start) {
  setup_ui::Config words;
  words.title = kTitle;
  words.files = {setup_ui::FileSpec{"games", "", heading}};
  words.placement = setup_ui::Placement::Adopt;
  // Its list alone is on the screen: nothing is ever handed to the session.
  setup_ui::Session session(words, setup_ui::SessionOptions{},
                            [](const std::vector<setup_ui::StagedFile> & /*adopted*/) {
                              return std::string();
                            });
  setup_ui::ViewOptions options;
  options.font_path = lucent::text::utf8(config_.font);
  options.host_renderer = canvas.renderer();
  options.log = [](const std::string &line) {
    lucent::info("menu", "folders: {}", line);
  };
  setup_ui::View view(session, options);
  if (!view.open()) {
    throw std::runtime_error("the list of folders: " + view.last_error());
  }
  view.choose({.kind = setup_ui::DialogRequest::Kind::Folder, .start = start}, heading,
              setup_ui::View::Way::OwnList);
  while (!window_.closeRequested()) {
    (void)window_.pollMenu([&view](const SDL_Event &event) {
      view.handle_event(event);
    });
    view.frame();
    if (const auto chosen = view.take_choice()) {
      return chosen->empty() ? std::nullopt : std::optional(chosen->front());
    }
  }
  return std::nullopt;
}

std::optional<setup::Dumps> FolderSetup::look(const std::filesystem::path &folder,
                                              const Behind &behind) {
  lucent::info("menu", "folders: looking through {}", setup::shownFolder(folder));
  auto found = setup::later([&] {
    return setup::dumpsIn(player_.kit(), folder, config_.userDir);
  });
  while (found.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
    (void)window_.pollMenu();
    if (window_.closeRequested()) {
      setup::abandonWork();
      found.wait();
      return std::nullopt;
    }
    behind(kLooking);
  }
  return found.get();
}

FolderSetup::Answer FolderSetup::askGames(const MenuCanvas &canvas, const setup::GameName *wanted,
                                          const Behind &behind) {
  why_.clear();
  lucent::info("menu", "folders: asking");
  const auto folder = choose(canvas, kGamesHeading, last_, behind);
  if (!folder) {
    lucent::info("menu", "folders: kept");
    return Answer::Kept;
  }
  last_ = *folder;
  try {
    std::optional<setup::Dumps> found = look(*folder, behind);
    if (!found) {
      return Answer::Kept;
    }
    player_.takeFolder(*folder, *std::move(found), wanted);
  } catch (const setup::Refused &refused) {
    why_ = refused.what();
    lucent::info("menu", "folders: refused");
    return Answer::Refused;
  }
  if (wanted == nullptr) {
    // What it holds may be new: the sets take it in.
    forgetSets(player_.kit(), config_.userDir);
  }
  lucent::info("menu", "folders: took");
  return Answer::Taken;
}

FolderSetup::Answer FolderSetup::askData(const MenuCanvas &canvas, const Behind &behind) {
  why_.clear();
  if (!config_.dataPlace) {
    return Answer::Kept;
  }
  const setup_ui::DataPlace &place = *config_.dataPlace;
  lucent::info("menu", "folders: asking for the data");
  const auto folder = choose(canvas, kDataHeading, config_.userDir.parent_path(), behind);
  if (!folder) {
    lucent::info("menu", "folders: kept");
    return Answer::Kept;
  }
  why_ = place.choose(*folder);
  if (!why_.empty()) {
    lucent::info("menu", "folders: refused");
    return Answer::Refused;
  }
  if (!place.chosen()) {
    return Answer::Kept;
  }
  // Its files are open here: it moves between this run and the next.
  restart::whenClosed();
  return Answer::Moving;
}

std::string FolderSetup::shown() const {
  std::string lines;
  for (const std::filesystem::path &folder : player_.folders()) {
    lines += (lines.empty() ? "" : "\n") + setup::shownFolder(folder);
  }
  return lines;
}

std::optional<std::string> FolderSetup::data() const {
  return config_.dataPlace ? std::optional(setup::shownFolder(config_.userDir)) : std::nullopt;
}

std::vector<std::pair<std::string, std::string>> FolderSetup::knownDumps() const {
  std::vector<std::pair<std::string, std::string>> known;
  for (const setup::GameName &game : setup::kGames) {
    const setup::GameSet set = setup::GameSet::load(player_.kit(), game);
    for (const setup::KnownDump &dump : set.knownDumps) {
      known.emplace_back(set.dump, dump.crc32);
    }
  }
  return known;
}

} // namespace z3d::app
