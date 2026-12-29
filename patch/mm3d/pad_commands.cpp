// The main touch screen's buttons from the pad, in play: ZL is View, Select is Items, and with ZR
// held Start is Gear, Select the Map, A the Ocarina, and X and Y the items on I and II (the app's
// pad_input.cpp sends these). ZL is the next arrows with the bow out and the other swim for Zora
// Link in water, and Start and Select turn the Ocarina screen's page. The
// game knows Select as a second Start (Pad_SelectAsStart) and ZL and ZR as a second L and R
// (Input_Update), so in play Select stays itself and they are taken out of the pad
// as it is read, with what is pressed under ZR; a command then lets go of the game's own touch
// button, which keeps the game's conditions for it. The menus keep ZL and ZR as L and R.
#include "pad_commands.hpp"

#include "../common/guest.hpp"
#include "arrows.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "ui_screens.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's PadReader_Read, Pad_SelectAsStart and MainScreen_Update, from hooks.s.
int32_t readPadGame(void *reader, void *pad);
void selectAsStartGame(void *pad);
void updateMainScreenGame(void *screen, void *context);

namespace {

using OnButtonFn = int32_t (*)(void *screen, void *button, int32_t event, int32_t cancelled,
                               void *context);

inline constexpr uint32_t kChord = kButtonZL | kButtonZR;
inline constexpr uint32_t kUnderChord =
    kButtonStart | kButtonSelect | kButtonA | kButtonX | kButtonY;

enum class Command : uint8_t { None, View, Items, Gear, Map, Ocarina };

class PadCommands {
public:
  void read(void *pad) {
    command_ = Command::None;
    const uint32_t held = guest::read<uint32_t>(pad, kPadHeld);
    const uint32_t pressed = guest::read<uint32_t>(pad, kPadPressed);
    const uint32_t before = taken_;
    taken_ &= held;
    zr_ = false;
    if (screens::gameState() != nullptr && screens::active() == screens::at(kUiScreenOcarina)) {
      constexpr uint32_t kTurns = kButtonStart | kButtonSelect;
      turnsOcarina_ = turnsOcarina_ || (pressed & kTurns) != 0;
      taken_ |= pressed & kTurns;
    } else {
      turnsOcarina_ = false;
    }
    if (screens::active() == screens::at(kScreenMain) && screens::gameState() != nullptr) {
      const bool chord = (held & kButtonZR) != 0;
      zr_ = chord;
      touchPressed_ |= chord ? touchOf(pressed) : 0;
      taken_ |= pressed & (chord ? kChord | kUnderChord : kChord);
      command_ = commandOf(pressed, chord);
    }
    // A button taken under ZR stays an item's until it is let go.
    touchHeld_ = touchOf(taken_ & held);
    const uint32_t kept = ~(taken_ | before);
    guest::write<uint32_t>(pad, kPadHeld, held & ~taken_);
    guest::write<uint32_t>(pad, kPadPressed, pressed & ~taken_);
    guest::write<uint32_t>(pad, kPadReleased, guest::read<uint32_t>(pad, kPadReleased) & kept);
  }

  void run(void *screen, void *context) {
    const Command command = command_;
    command_ = Command::None;
    uint8_t *play = screens::gameState();
    if (command == Command::None || play == nullptr || screens::changing()) {
      return;
    }
    if (command == Command::View) {
      if (!nextArrows(play) && !changeSwim(play) && !answerTatl(play)) {
        letGo(screen, kMainScreenViewButton, context);
      }
      return;
    }
    if (inPlainPlay(play)) {
      letGo(screen, buttonOf(command), context);
    }
  }

  uint8_t touch(bool pressed) {
    if (!pressed) {
      return touchHeld_;
    }
    const uint8_t buttons = touchPressed_;
    touchPressed_ = 0;
    return buttons;
  }

  [[nodiscard]] bool zr() const {
    return zr_;
  }

  bool turnsOcarina() {
    const bool turns = turnsOcarina_;
    turnsOcarina_ = false;
    return turns;
  }

private:
  static uint8_t touchOf(uint32_t buttons) {
    return static_cast<uint8_t>(((buttons & kButtonX) != 0 ? kTouchButtonI : 0) |
                                ((buttons & kButtonY) != 0 ? kTouchButtonII : 0));
  }

  static Command commandOf(uint32_t pressed, bool chord) {
    if (!chord) {
      return (pressed & kButtonZL) != 0       ? Command::View
             : (pressed & kButtonSelect) != 0 ? Command::Items
                                              : Command::None;
    }
    return (pressed & kButtonStart) != 0    ? Command::Gear
           : (pressed & kButtonSelect) != 0 ? Command::Map
           : (pressed & kButtonA) != 0      ? Command::Ocarina
                                            : Command::None;
  }

  static uintptr_t buttonOf(Command command) {
    switch (command) {
    case Command::Gear:
      return kMainScreenGearButton;
    case Command::Map:
      return kMainScreenMapButton;
    case Command::Ocarina:
      return kMainScreenOcarinaButton;
    default:
      return kMainScreenItemsButton;
    }
  }

  // The stylus lifted off the button: the game asks that it is the one pressed.
  static void letGo(void *screen, uintptr_t field, void *context) {
    auto *button = guest::read<void *>(screen, field);
    if (button == nullptr || guest::read<void *>(kUiPressedWidget) != nullptr) {
      return;
    }
    guest::write(kUiPressedWidget, button);
    guest::function<OnButtonFn>(kMainScreenOnButton)(screen, button, kUiButtonReleased, 0, context);
  }

  uint32_t taken_ = 0; // held buttons the game does not see until they are let go
  Command command_ = Command::None;
  uint8_t touchHeld_ = 0;
  uint8_t touchPressed_ = 0;
  bool zr_ = false;
  bool turnsOcarina_ = false;
};

constinit PadCommands padCommands;

} // namespace

uint8_t padTouchButtons(bool pressed) {
  return padCommands.touch(pressed);
}

bool padHoldsZr() {
  return padCommands.zr();
}

bool padTurnsOcarina() {
  return padCommands.turnsOcarina();
}

// PadReader_Read, overridden (hooks.s).
int32_t readPad(void *reader, void *pad) {
  const int32_t read = readPadGame(reader, pad);
  if (read != 0) {
    padCommands.read(pad);
  }
  return read;
}

// Pad_SelectAsStart, overridden (hooks.s): the title and file select take Select for Start.
void selectAsStart(void *pad) {
  const auto screen = reinterpret_cast<uintptr_t>(screens::active());
  if (screens::gameState() == nullptr || screen == kTitleUiScreen ||
      screen == kFileSelectUiScreen) {
    selectAsStartGame(pad);
  }
}

// MainScreen_Update, overridden (hooks.s).
void updateMainScreen(void *screen, void *context) {
  padCommands.run(screen, context);
  updateMainScreenGame(screen, context);
}

} // namespace z3dmods::mm3d
