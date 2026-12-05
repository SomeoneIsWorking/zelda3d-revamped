// The single-screen menus' pointer: one press a touch, in top-screen pixels (readTouch has spread
// the stylus's columns over the 400), and the touch kept from the game's pages it does not reach.
#include "menu_pointer.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

namespace z3dmods::mm3d {
namespace {

class MenuPointer {
public:
  bool read(void *status, bool (*gameTakes)(const MenuPoint &)) {
    const bool touched = guest::read<uint8_t>(status, kTouchStatusTouched) != 0;
    const MenuPoint at{static_cast<float>(guest::read<uint16_t>(status, kTouchStatusX)),
                       static_cast<float>(guest::read<uint16_t>(status, kTouchStatusY))};
    pressed_ = false;
    if (touched && !held_) {
      ours_ = gameTakes == nullptr || !gameTakes(at);
      pressed_ = ours_;
      at_ = at;
    }
    held_ = touched;
    if (!touched || !ours_) {
      return false;
    }
    guest::write<uint8_t>(status, kTouchStatusTouched, 0);
    return true;
  }

  bool press(MenuPoint &at) const {
    at = at_;
    return pressed_;
  }

  void take() {
    pressed_ = false;
  }

private:
  bool held_ = false;
  bool ours_ = false;
  bool pressed_ = false;
  MenuPoint at_{};
};

constinit MenuPointer pointer;

} // namespace

bool readMenuPointer(void *status, bool (*gameTakes)(const MenuPoint &)) {
  return pointer.read(status, gameTakes);
}

bool menuPress(MenuPoint &at) {
  return pointer.press(at);
}

void takeMenuPress() {
  pointer.take();
}

} // namespace z3dmods::mm3d
