// The options screen of one game, drawn on the title picker's canvas as the single-screen pause
// menus are (tools/z3dmods/menu_atlas.py): the paper panel in its gold frame, the options'
// categories as the tabs of its header, the chosen one's rows under them and the prompts in its
// footer, in the game's own typeface. Previous and next (LB and RB, Q and E) change the tab; up and
// down pick a row, left, right or A change it. Options that belong together are a submenu, a row
// that opens their page (GameOptions' `group`; one alone is listed itself). B goes back a page, and
// from the tab leaves, as Esc, View or F10 do from anywhere. The mouse picks a tab or a row,
// and changes the row it is on already. Changes are saved as they are made. Display also holds a
// Fullscreen row (game_window.hpp); with `folders`, System holds rows that leave to change the
// games folder and the place of the saves (folder_setup.hpp) and a page of the dumps that work, and
// with `update` one that opens the app's own updates (app_update.hpp): what is new, and A to
// install it. With `achievements`, System opens their page: each one's art and title, faded until
// it is earned, and what the selected one asks for. With `debug` (over a running game) a Debug
// category follows: Warp opens a page of areas and each a page of its places, B going back a page;
// a place, Refill, Time (left and right pick it, A sets it) and the state rows act with A and close
// the menu, or say why the game refuses (debug_tools.hpp).
#pragma once

#include "achievement_book.hpp"
#include "menu_canvas.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace z3d::app {

class AppUpdate;
class DebugTools;
class FolderSetup;
class GameOptions;
class GameWindow;
class Language;

class OptionsMenu {
public:
  // What it holds beside the game's options, each where it is given.
  struct Extra {
    const FolderSetup *folders = nullptr;
    // With `folders`: the game has no texture pack, and Picture says how to add one.
    bool plain = false;
    // Over a game that was picked: it can be left for the title picker.
    bool titles = false;
    // The games' language, one choice for all of them.
    Language *language = nullptr;
    AppUpdate *update = nullptr;
    DebugTools *debug = nullptr;
    const AchievementBook::Game *achievements = nullptr;
  };
  // `options` is null for a game whose dump is not known: what is not a game's own is left.
  OptionsMenu(const MenuCanvas &canvas, GameWindow &window, PadInput &pad, GameOptions *options,
              std::string title, std::string face, const Extra &extra);

  enum class Left { Back, ForFolders, ForData, ForTitles, ForRestart };
  // Until the player goes back, asks for a folder or for the title picker, updates the app, or
  // the window closes.
  [[nodiscard]] Left run();

private:
  struct Row {
    enum class Kind : uint8_t {
      // Opens a submenu: groups_[option].
      Group,
      Option,
      Fullscreen,
      Language,
      // Whose buttons the prompts show (button_icons.hpp).
      ButtonIcons,
      Folders,
      // Where the saves are kept.
      Data,
      // Opens the page of the dumps that work, one of each to a row.
      Dumps,
      Dump,
      // Leaves the game for the title picker.
      Titles,
      // Closes the app.
      Quit,
      // Opens the updates' page: its state, with A's action, and whether it looks by itself.
      Updates,
      Update,
      UpdateCheck,
      // Opens the achievements' page, one of each to a row.
      Achievements,
      Achievement,
      Warp,
      Area,
      Place,
      Refill,
      Time,
      SaveState,
      LoadState
    };
    Kind kind = Kind::Option;
    // The option's index in GameOptions::items(); an area's in DebugTools::areas(); an
    // achievement's in its game's list; a dump's in dumps_.
    size_t option = 0;
    // A place's index in its area.
    size_t place = 0;
  };
  struct Category {
    std::string name;
    std::vector<Row> rows;
  };
  struct Group {
    std::string name;
    std::vector<Row> rows;
  };
  // A page opened from a row (a submenu, Debug's Warp and its areas): its rows, and the row it was
  // opened from, selected again when it closes.
  struct Page {
    std::string name;
    std::vector<Row> rows;
    size_t from = 0;
  };

  // Points of the pause menus' 400 by 240 screen on the window: `size` in points, `scale` pixels
  // each.
  struct Screen {
    SDL_FPoint size;
    float scale;
  };
  [[nodiscard]] Screen screen() const;

  // Each logs the menu's new state, which the input tests wait on.
  void pickCategory(size_t index);
  void select(size_t index);
  void step(int direction);
  [[nodiscard]] const std::vector<Row> &rows() const {
    return pages_.empty() ? categories_[category_].rows : pages_.back().rows;
  }
  [[nodiscard]] const Row &row() const {
    return rows()[selected_];
  }
  [[nodiscard]] std::string rowId(const Row &row) const;
  // A row's label and what it shows on the right.
  [[nodiscard]] std::pair<std::string, std::string> rowText(const Row &row) const;
  // A's word on the selected row.
  [[nodiscard]] std::string changeWord() const;
  void openPage(std::string name, std::vector<Row> rows);
  void closePage();
  // A on a row that opens a page, or a Debug row: true when the menu closes for it.
  bool act();
  // Whether the selected row's choices step with left and right.
  [[nodiscard]] bool steps(const Row &row) const;
  // Whether it opens a page.
  [[nodiscard]] static bool opens(const Row &row);
  // A on the selected row: what it changes or does.
  enum class Did { Stay, Close, Folders, Data, Titles };
  [[nodiscard]] Did press();
  // The tab or row under each click.
  [[nodiscard]] Did click(SDL_FPoint at);
  // The rows follow a finger dragged up or down them, `down` pixels.
  void scroll(float down);
  void draw();
  void drawTabs(const Screen &screen);
  void drawRows(const Screen &screen);
  // Words over the paper's width, from `top` down to `bottom`.
  void drawWords(const Screen &screen, const std::string &words, float top, float bottom);
  [[nodiscard]] bool onUpdates() const;
  // What the selected row says under the rows, or nothing.
  [[nodiscard]] std::string wordsBelow() const;
  // What the player has of the row's one; null while it is locked.
  [[nodiscard]] const Earned *earned(const Row &row) const;
  void drawRow(const Screen &screen, const Row &row, const SDL_FRect &box, bool selected);
  void drawFooter(const Screen &screen);
  enum class Align : uint8_t { Left, Middle, Right };
  // `line` in points: its middle down at `at.y`; gives its width.
  float text(const Screen &screen, const std::string &line, float size, SDL_FPoint at, Rgb ink,
             Align align);

  const MenuCanvas &canvas_;
  SDL_Renderer *renderer_;
  GameWindow &window_;
  PadInput &pad_;
  GameOptions *options_;
  std::string title_;
  // The font file the words are in (MenuCanvas::font).
  std::string face_;
  std::vector<Category> categories_;
  std::vector<Group> groups_;
  const FolderSetup *folders_;
  // Each edition that works, with its dump's CRC32.
  std::vector<std::pair<std::string, std::string>> dumps_;
  Language *language_;
  AppUpdate *update_;
  // The updates' row as it was logged last.
  std::string updateLine_;
  DebugTools *debug_;
  const AchievementBook::Game *achievements_;
  std::vector<Page> pages_;
  // The Time row's choice in DebugTools::times().
  size_t time_ = 0;
  // Why the last Debug row did nothing, shown under the rows.
  std::string status_;
  size_t category_ = 0;
  size_t selected_ = 0;
  // The first row drawn.
  size_t first_ = 0;
  // Where the last frame drew the tabs and the rows, from first_ on, in pixels.
  std::vector<SDL_FRect> tabBoxes_;
  std::vector<SDL_FRect> rowBoxes_;
  // The arrow before the selected row's choice, which steps it back; empty without one.
  SDL_FRect earlierBox_{};
  // What a finger's drag has not scrolled yet, in pixels.
  float dragged_ = 0.0F;
};

} // namespace z3d::app
