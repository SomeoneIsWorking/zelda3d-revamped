// The in-window title picker: each game's item, from the player's dump (title_item.hpp), side by
// side. The selected game's turns, in colour and larger, over the game's title; the other's is
// still, grey and unnamed. Left and right (or a click on its side) select; A, Start or a
// click on the hint line's Play picks. No game runs until it is picked. X opens the selected game's
// options, whose last row asks for the games and mods folders again. A game whose set is missing
// is set up from the player's dump when picked (set_install.hpp). It draws on the canvas it is
// given (menu_canvas.hpp).
#pragma once

#include "achievement_book.hpp"
#include "app_config.hpp"
#include "game_library.hpp"
#include "game_options.hpp"
#include "menu_canvas.hpp"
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
    // What the games' options list.
    Language *language = nullptr;
    const AchievementBook *achievements = nullptr;
    // The report of a last run that did not end in order (run_mark.hpp), or empty.
    std::filesystem::path lastRun;
  };
  // `options` holds one entry per game of the library, in its order; the library has one or two.
  TitlePicker(const MenuCanvas &canvas, GameWindow &window, PadInput &pad,
              const GameLibrary &library, std::vector<GameOptions> &options, SetInstall &install,
              const Extra &extra);
  ~TitlePicker();
  TitlePicker(const TitlePicker &) = delete;
  TitlePicker &operator=(const TitlePicker &) = delete;
  TitlePicker(TitlePicker &&) = delete;
  TitlePicker &operator=(TitlePicker &&) = delete;

  struct Picked {
    // The game to play, or nothing when the player asks to change the folders.
    std::optional<size_t> game;
  };
  // What the player picked, or nothing when the window closes.
  [[nodiscard]] std::optional<Picked> run();
  // Sets the game up on a screen of its own; false when the set is still missing afterwards. A
  // failure is shown until the player leaves it, unless nobody is there to.
  enum class Failure : uint8_t { Shown, Left };
  [[nodiscard]] bool setUp(size_t index, Failure failure = Failure::Shown);

private:
  struct Side {
    // None for a dump it cannot be read from.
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
  void draw();
  // The game's title under its item.
  void drawName(size_t index, SDL_FPoint window) const;
  [[nodiscard]] SDL_FPoint middleOf(size_t index, SDL_FPoint window) const;
  [[nodiscard]] size_t sideAt(SDL_FPoint window, SDL_FPoint at) const;
  // What the bottom line says about the game the picker is on.
  [[nodiscard]] std::vector<Hint> hints() const;
  // The line at the top: how the last run ended, or a new version of the app.
  void drawNotice(SDL_FPoint window) const;
  // A line of hints at the bottom, for the device the player used last.
  void hintLine(SDL_FPoint window, std::span<const Hint> line) const;
  void drawSetUp(const std::string &heading, const std::string &line, std::span<const Hint> below);

  const MenuCanvas &canvas_;
  SDL_Renderer *renderer_;
  TTF_Font *font_;
  GameWindow &window_;
  PadInput &pad_;
  const GameLibrary &library_;
  std::vector<GameOptions> &options_;
  SetInstall &install_;
  AppUpdate *update_;
  Language *language_;
  const AchievementBook *achievements_;
  std::filesystem::path lastRun_;
  std::vector<Side> sides_;
  size_t selected_ = 0;
  uint64_t ticks_ = 0;
  // Where the selected item's light is in its swell, 0 to 1.
  float glow_ = 0.0F;
  bool picking_ = false;
};

} // namespace z3d::app
