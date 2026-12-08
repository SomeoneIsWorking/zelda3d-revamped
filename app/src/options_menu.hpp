// The options screen of one game, drawn on the title picker's canvas: the options' categories down
// the left, the chosen one's rows on the right. Up and down pick a category, A or right opens it;
// in a category up and down pick an option, left, right or A change it and B goes back to the
// categories. B on the categories, Esc, View, F10 or Guide go back. Changes are saved as they are
// made. Display also holds a Fullscreen row (game_window.hpp); with `folders`, System holds a row
// that leaves to change the games and mods folders (folder_setup.hpp). With `debug` (over a
// running game) a Debug category follows: Warp opens a page of areas and each a page of its
// places, B going back a page; a place, Refill, Time (left and right pick it, A sets it) and the
// state rows act with A and close the menu, or say why the game refuses (debug_tools.hpp).
#pragma once

#include "menu_canvas.hpp"

#include <SDL3/SDL_pixels.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace z3d::app {

class DebugTools;
class GameOptions;
class GameWindow;

class OptionsMenu {
public:
  OptionsMenu(const MenuCanvas &canvas, GameWindow &window, const PadInput &pad,
              GameOptions &options, std::string title, bool folders, DebugTools *debug = nullptr);

  enum class Left { Back, ForFolders };
  // Until the player goes back, asks for the folders, or the window closes.
  [[nodiscard]] Left run();

private:
  struct Row {
    enum class Kind : uint8_t {
      Option,
      Fullscreen,
      Folders,
      Warp,
      Area,
      Place,
      Refill,
      Time,
      SaveState,
      LoadState
    };
    Kind kind = Kind::Option;
    // The option's index in GameOptions::items(); an area's in DebugTools::areas().
    size_t option = 0;
    // A place's index in its area.
    size_t place = 0;
  };
  struct Category {
    std::string name;
    std::vector<Row> rows;
  };
  // A page opened from a row (Debug's Warp and its areas): its rows, and the row it was opened
  // from, selected again when it closes.
  struct Page {
    std::string name;
    std::vector<Row> rows;
    size_t from = 0;
  };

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
  [[nodiscard]] const char *changeWord() const;
  void openPage(std::string name, std::vector<Row> rows);
  void closePage();
  // A on a Debug row: true when the menu closes for it.
  bool act();
  void draw();
  void text(const std::string &line, float x, float y, SDL_Color color, bool rightAligned);

  const MenuCanvas &canvas_;
  SDL_Renderer *renderer_;
  TTF_TextEngine *engine_;
  TTF_Font *font_;
  GameWindow &window_;
  const PadInput &pad_;
  GameOptions &options_;
  std::string title_;
  std::vector<Category> categories_;
  DebugTools *debug_;
  std::vector<Page> pages_;
  // The Time row's choice in DebugTools::times().
  size_t time_ = 0;
  // Why the last Debug row did nothing, shown under the rows.
  std::string status_;
  size_t category_ = 0;
  // In the rows of the category, or on the categories.
  bool inRows_ = false;
  size_t selected_ = 0;
  // The first row drawn.
  size_t first_ = 0;
};

} // namespace z3d::app
