// The in-window title picker: each game's item, from the player's dump (title_item.hpp), side by
// side. The selected game's turns, in colour and larger, over the game's title; the other's is
// still, grey and unnamed. Left and right (or a click on its side) select; A, Start or a
// click on the hint line's Play picks. No game runs until it is picked. X opens the selected game's
// options.
//
// It is the setup too. A game without a dump is a box with question marks: A, or a click on it,
// asks for the folder that has one (folder_setup.hpp), and what was wrong with a folder or a dump
// stands under the item. A game whose set is missing is set up from the dump when picked
// (set_install.hpp), its stages under its item. It draws on the canvas it is given
// (menu_canvas.hpp).
#pragma once

#include "achievement_book.hpp"
#include "app_config.hpp"
#include "folder_setup.hpp"
#include "game_library.hpp"
#include "game_options.hpp"
#include "menu_canvas.hpp"
#include "options_menu.hpp"
#include "title_item.hpp"

#include <SDL3/SDL_rect.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace z3d::app {

class AppUpdate;
class GameWindow;
class Language;
class PadInput;
class SetInstall;

class TitlePicker {
public:
  // What it shows beside the games, each where it is given.
  struct Extra {
    // None when the app does not look for its new versions.
    AppUpdate *update = nullptr;
    // Asks for the folders, and with it a game without a dump is shown too.
    FolderSetup *folders = nullptr;
    // What the games' options list.
    Language *language = nullptr;
    const AchievementBook *achievements = nullptr;
    // The report of a last run that did not end in order (run_mark.hpp), or empty.
    std::filesystem::path lastRun = {};
    // The game it opens on (GameName::name), or empty for the first with a dump.
    std::string on = {};
    // Why something already tried would not do, or empty.
    std::string refused = {};
  };
  // `options` holds one entry per game of the library, in its order.
  TitlePicker(const MenuCanvas &canvas, GameWindow &window, PadInput &pad,
              const GameLibrary &library, std::vector<GameOptions> &options, SetInstall &install,
              const Extra &extra);
  ~TitlePicker();
  TitlePicker(const TitlePicker &) = delete;
  TitlePicker &operator=(const TitlePicker &) = delete;
  TitlePicker(TitlePicker &&) = delete;
  TitlePicker &operator=(TitlePicker &&) = delete;

  struct Picked {
    // The game to play, or nothing when the player's folders have changed.
    std::optional<size_t> game;
  };
  // What the player picked, or nothing when the app ends.
  [[nodiscard]] std::optional<Picked> run();
  // Sets the library's game up; false when the set is still missing afterwards. A failure is shown
  // until the player leaves it, unless nobody is there to.
  enum class Failure : uint8_t { Shown, Left };
  [[nodiscard]] bool setUp(size_t index, Failure failure = Failure::Shown);
  // The game it is on (GameName::name).
  [[nodiscard]] std::string on() const {
    return std::string(sides_[selected_].game->name);
  }

private:
  struct Side {
    const setup::GameName *game = nullptr;
    // Its place in the library; none without a dump.
    std::optional<size_t> known;
    std::unique_ptr<TitleItem> item;
    float turn = 0.0F;
    // How far it has come to being the selected one, 0 to 1.
    float chosen = 0.0F;
    // How much of it still shows once a game is picked.
    float shown = 1.0F;
  };

  // Logs the game the picker is on, which the input tests wait on.
  void select(size_t index);
  // Moves the items on by the time since the last frame.
  void advance();
  // A frame, with `line` at the bottom.
  void draw(const std::vector<Hint> &line);
  // One more frame of the screen while `doing` is done for the selected game.
  void drawDoing(const std::string &doing);
  // An item's radius at that share, and the names' top.
  [[nodiscard]] float radiusOf(SDL_FPoint window, float share) const;
  [[nodiscard]] float nameTop(SDL_FPoint window) const;
  // `note_`'s lines, or what a game without a dump says.
  [[nodiscard]] std::vector<TTF_Text *> noteLines(SDL_FPoint window) const;
  // The game's title as it is written.
  [[nodiscard]] TTF_Text *nameOf(size_t index, SDL_FPoint window) const;
  [[nodiscard]] std::string titleOf(size_t index) const;
  // Whether the selected game waits for a folder with its dump.
  [[nodiscard]] bool wantsFolder() const {
    return !sides_[selected_].known || note_.dump;
  }
  // The selected game's, which must have a dump.
  [[nodiscard]] const Game &game() const {
    return library_.games()[*sides_[selected_].known];
  }
  // Asks for the folder with the selected game's dump, for another games folder, or for the data's.
  enum class For : uint8_t { Dump, Folder, Data };
  [[nodiscard]] FolderSetup::Answer askFolder(For what);
  [[nodiscard]] OptionsMenu::Left openOptions();
  [[nodiscard]] SDL_FPoint middleOf(size_t index, SDL_FPoint window) const;
  [[nodiscard]] size_t sideAt(SDL_FPoint window, SDL_FPoint at) const;
  // What the bottom line says about the game the picker is on.
  [[nodiscard]] std::vector<Hint> hints() const;
  // The line at the top: how the last run ended, or a new version of the app.
  void drawNotice(SDL_FPoint window) const;
  // A line of hints at the bottom, for the device the player used last.
  void hintLine(SDL_FPoint window, std::span<const Hint> line) const;

  const MenuCanvas &canvas_;
  SDL_Renderer *renderer_;
  GameWindow &window_;
  PadInput &pad_;
  const GameLibrary &library_;
  std::vector<GameOptions> &options_;
  SetInstall &install_;
  AppUpdate *update_;
  FolderSetup *folders_;
  Language *language_;
  const AchievementBook *achievements_;
  std::filesystem::path lastRun_;
  std::vector<Side> sides_;
  size_t selected_ = 0;
  uint64_t ticks_ = 0;
  // Where the selected item's light is in its swell, 0 to 1.
  float glow_ = 0.0F;
  bool picking_ = false;
  // What is said under the selected game's title: what is being done, or why something would not
  // do.
  struct Note {
    std::string words;
    bool refused = false;
    // That is about the game's dump, so another folder is asked for.
    bool dump = false;
  };
  Note note_;
  // The titles and items are drawn at this share of their place down the window: less over a long
  // note.
  float lift_ = 1.0F;
};

} // namespace z3d::app
