// The name a game asks for (keyboard_applet.hpp), typed on the keyboard, or picked from a grid of
// keys with the pad or the mouse. On the pad A types, B deletes and cancels when nothing is left,
// X is Shift, Y a space and Start confirms; on the keyboard Enter confirms and Esc cancels.
// It opens with the name it is given filled in (offered_name.hpp), which OK takes and the first
// letter typed replaces.
#pragma once

#include <SDL3/SDL_rect.h>

#include <cstddef>
#include <string>
#include <vector>

union SDL_Event;

namespace z3d::app {

class GameWindow;
class KeyboardApplet;
class MenuCanvas;
class PadInput;

class KeyboardScreen {
public:
  KeyboardScreen(const MenuCanvas &canvas, GameWindow &window, const PadInput &pad,
                 KeyboardApplet &applet, const std::string &offered);
  ~KeyboardScreen();
  KeyboardScreen(const KeyboardScreen &) = delete;
  KeyboardScreen &operator=(const KeyboardScreen &) = delete;
  KeyboardScreen(KeyboardScreen &&) = delete;
  KeyboardScreen &operator=(KeyboardScreen &&) = delete;

  // Until the player confirms a text the game takes or cancels, or the window closes.
  void run();

private:
  // A key by its row, the last of which holds the wide ones, and the column it covers.
  struct Place {
    size_t row = 0;
    size_t column = 0;
  };

  void typed(const SDL_Event &event);
  void insert(const std::string &character);
  void erase();
  void confirm();
  void cancel();
  void press(Place place);
  // Keys right and down, each -1, 0 or 1.
  struct Step {
    int columns = 0;
    int rows = 0;
  };
  void move(const Step &step);
  [[nodiscard]] std::string word(Place place) const;
  [[nodiscard]] SDL_FRect area(Place place) const;
  [[nodiscard]] std::string text() const;
  void draw();

  const MenuCanvas &canvas_;
  GameWindow &window_;
  const PadInput &pad_;
  KeyboardApplet &applet_;
  // The text's characters, each in UTF-8.
  std::vector<std::string> characters_;
  // They are the name it opened with, untouched.
  bool offered_ = true;
  std::string status_;
  Place at_{1, 0};
  // For the next letter of the grid; a name starts with a capital.
  bool shift_ = true;
};

} // namespace z3d::app
