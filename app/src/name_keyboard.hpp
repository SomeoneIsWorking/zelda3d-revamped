// The keyboard drawn over a game that asks for a name (asked_name.hpp) and has none of its own:
// Ocarina of Time 3D's in port-assets' stone (stone-keyboard set), with its pages, keys and moves,
// over the game's own screen, which goes on behind it. The pad has a cursor: A is the key it is on,
// B a letter back and Cancel with none left, X Shift, Y Caps, L and R the page, Start goes to OK.
// The mouse and the fingers press the keys, and a real keyboard types: Enter is OK, Escape Cancel.
// It opens with the name it is given (offered_name.hpp), which the first letter replaces.
#pragma once

#include <SDL3/SDL_rect.h>

#include <cstdint>
#include <string>
#include <vector>

union SDL_Event;

namespace z3d::app {

class AskedName;
class Emulator;
class GameWindow;
class Hud;
struct HudOver;
class PadInput;
struct MenuPad;

class NameKeyboard {
public:
  struct Host {
    Emulator &emulator;
    GameWindow &window;
    PadInput &pad;
    Hud &hud;
  };
  NameKeyboard(const Host &host, AskedName &asked, const std::string &offered);

  // The game runs on under it until the player confirms a name the game takes or cancels, or the
  // window closes.
  void run();

private:
  enum class Does : uint8_t { Type, Space, Shift, Caps, Delete, Page, Cancel, Confirm };
  // A key at its place on a 320x240 screen, its art (stone-keyboard set) and its lettering.
  struct Key {
    Does does = Does::Type;
    SDL_FRect at;
    const char *art = "key";
    std::string label;
    float capital = 0.0F;
    // Type: the letter, and the one Shift and Caps make of it; Page: which it turns to.
    uint16_t letter = 0;
    uint16_t raised = 0;
    size_t page = 0;
  };
  // The keys of a page, with those every page has.
  [[nodiscard]] static std::vector<Key> keysOf(size_t page);

  void read(const MenuPad &now, const MenuPad &before);
  void typed(const SDL_Event &event);
  void click(const SDL_FPoint &at);
  void press(const Key &key);
  // One that has no letter or page of its own.
  void press(Does does);
  void insert(uint16_t letter);
  void erase();
  void turn(size_t page);
  // Keys right and down, each -1, 0 or 1.
  struct Step {
    int right = 0;
    int down = 0;
  };
  void move(const Step &step);
  [[nodiscard]] uint16_t letterOf(const Key &key) const;
  [[nodiscard]] std::string text() const;
  void draw(const HudOver &over);

  Host host_;
  AskedName &asked_;
  std::vector<Key> keys_;
  size_t page_ = 0;
  // The key the pad's cursor is on.
  size_t cursor_ = 0;
  std::vector<uint16_t> letters_;
  // They are the name it opened with, untouched.
  bool offered_ = true;
  bool shift_ = false;
  bool caps_ = false;
  uint64_t opened_ = 0;
  // Where a unit of the 320x240 screen lay in the window as it was last drawn.
  SDL_FPoint origin_{};
  float scale_ = 1.0F;
};

} // namespace z3d::app
