#include "pad_input.hpp"

#include "common/param_package.h"
#include "core/frontend/input.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_mouse.h>
#include <lucent/log.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <optional>
#include <span>
#include <ostream>
#include <string>

namespace z3d::app {
namespace {

constexpr const char *kEngine = "z3d";
// The machine itself is held in the hands: its own gyroscope aims too.
#ifdef SDL_PLATFORM_ANDROID
constexpr bool kDeviceInHands = true;
#else
constexpr bool kDeviceInHands = false;
#endif
using Button = Settings::NativeButton::Values;
using Stick = Settings::NativeAnalog::Values;

constexpr uint32_t bit(Button button) {
  return 1U << button;
}

constexpr int kNoSlot = -1;

// What a pad button does in play: a verb or a slot, and the slot or verb it is while the chord
// is held.
struct PlayButton {
  SDL_GamepadButton pad;
  std::optional<Verb> verb;
  int slot = kNoSlot;
  int chordSlot = kNoSlot;
  std::optional<Verb> chordVerb = std::nullopt;
};

// The play layout (docs/plans/pc-controls-hud.md). The triggers are axes: LT targets, RT shields.
constexpr std::array kPlayButtons{
    PlayButton{SDL_GAMEPAD_BUTTON_SOUTH, Verb::Action, kNoSlot, 7},
    PlayButton{SDL_GAMEPAD_BUTTON_EAST, std::nullopt, 1, 8},
    PlayButton{SDL_GAMEPAD_BUTTON_WEST, Verb::Sword, kNoSlot, 9},
    PlayButton{SDL_GAMEPAD_BUTTON_NORTH, std::nullopt, 0, 10},
    PlayButton{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, std::nullopt, 2, 2},
    PlayButton{SDL_GAMEPAD_BUTTON_DPAD_UP, std::nullopt, 3, 3},
    PlayButton{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, std::nullopt, 4, 4},
    PlayButton{SDL_GAMEPAD_BUTTON_DPAD_DOWN, std::nullopt, 5, 5},
    PlayButton{SDL_GAMEPAD_BUTTON_DPAD_LEFT, std::nullopt, 6, 6},
    PlayButton{SDL_GAMEPAD_BUTTON_RIGHT_STICK, Verb::FirstPerson},
    // The games keep their items off the pause screen, so Menu is the item screen.
    PlayButton{SDL_GAMEPAD_BUTTON_START, Verb::ItemScreen, kNoSlot, kNoSlot, Verb::Pause},
    // View alone opens the app's settings (game_window.hpp).
    PlayButton{SDL_GAMEPAD_BUTTON_BACK, std::nullopt, kNoSlot, kNoSlot, Verb::Map},
};

struct PlayKey {
  SDL_Scancode key;
  Verb verb;
};

// A verb's first key is the one its prompt shows.
constexpr std::array kPlayKeys{
    PlayKey{SDL_SCANCODE_E, Verb::Action},
    PlayKey{SDL_SCANCODE_SPACE, Verb::Action},
    PlayKey{SDL_SCANCODE_Q, Verb::Target},
    PlayKey{SDL_SCANCODE_F, Verb::FirstPerson},
    PlayKey{SDL_SCANCODE_R, Verb::Ocarina},
    PlayKey{SDL_SCANCODE_TAB, Verb::ItemScreen},
    PlayKey{SDL_SCANCODE_M, Verb::Map},
    PlayKey{SDL_SCANCODE_RETURN, Verb::Pause},
    // The shield (crouch) beside the right mouse button, which a touchpad makes awkward.
    PlayKey{SDL_SCANCODE_C, Verb::Shield},
};

struct PlayMouse {
  uint8_t button;
  Verb verb;
};

constexpr std::array kPlayMouse{PlayMouse{SDL_BUTTON_LEFT, Verb::Sword},
                                PlayMouse{SDL_BUTTON_RIGHT, Verb::Shield},
                                PlayMouse{SDL_BUTTON_MIDDLE, Verb::Target}};

// 1 to 8 are slots 0 to 7; the slots behind the pad's chord have no key, and the menus show them
// only while the pad is in use.
constexpr std::array kSlotKeys{SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4,
                               SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8};

struct KeyBinding {
  SDL_Scancode key;
  Button button;
};

// Outside play a key is a 3DS button: confirm, back, the menus' own buttons, and R, which brings
// the ocarina out in play, its song list (ZR).
constexpr std::array kNameKeys{
    KeyBinding{SDL_SCANCODE_R, Settings::NativeButton::ZR},
    KeyBinding{SDL_SCANCODE_E, Settings::NativeButton::A},
    KeyBinding{SDL_SCANCODE_SPACE, Settings::NativeButton::A},
    KeyBinding{SDL_SCANCODE_BACKSPACE, Settings::NativeButton::B},
    KeyBinding{SDL_SCANCODE_RETURN, Settings::NativeButton::Start},
    KeyBinding{SDL_SCANCODE_M, Settings::NativeButton::Select},
    KeyBinding{SDL_SCANCODE_Q, Settings::NativeButton::L},
    KeyBinding{SDL_SCANCODE_F, Settings::NativeButton::R},
    KeyBinding{SDL_SCANCODE_UP, Settings::NativeButton::Up},
    KeyBinding{SDL_SCANCODE_DOWN, Settings::NativeButton::Down},
    KeyBinding{SDL_SCANCODE_LEFT, Settings::NativeButton::Left},
    KeyBinding{SDL_SCANCODE_RIGHT, Settings::NativeButton::Right},
};

// And the ocarina's five notes, 1 to 5 from the lowest, by the 3DS button that plays each.
constexpr std::array kNoteKeys{
    KeyBinding{SDL_SCANCODE_1, Settings::NativeButton::L},
    KeyBinding{SDL_SCANCODE_2, Settings::NativeButton::R},
    KeyBinding{SDL_SCANCODE_3, Settings::NativeButton::Y},
    KeyBinding{SDL_SCANCODE_4, Settings::NativeButton::X},
    KeyBinding{SDL_SCANCODE_5, Settings::NativeButton::A},
};

// The pause menus' keys (PadMode::Menu), a 3DS button each: the tabs step on Q and E as a PC
// game's do, Space confirms, Backspace, Tab and M (which open the menus and the map) go back, Enter
// saves, X is the menus' second action, the arrows are the D-pad. A button's first key is the one
// its prompt shows (listKeys' "pause" table).
constexpr std::array kPauseKeys{
    KeyBinding{SDL_SCANCODE_SPACE, Settings::NativeButton::A},
    KeyBinding{SDL_SCANCODE_BACKSPACE, Settings::NativeButton::B},
    KeyBinding{SDL_SCANCODE_TAB, Settings::NativeButton::B},
    KeyBinding{SDL_SCANCODE_M, Settings::NativeButton::B},
    KeyBinding{SDL_SCANCODE_X, Settings::NativeButton::X},
    KeyBinding{SDL_SCANCODE_Q, Settings::NativeButton::L},
    KeyBinding{SDL_SCANCODE_E, Settings::NativeButton::R},
    KeyBinding{SDL_SCANCODE_RETURN, Settings::NativeButton::Start},
    KeyBinding{SDL_SCANCODE_UP, Settings::NativeButton::Up},
    KeyBinding{SDL_SCANCODE_DOWN, Settings::NativeButton::Down},
    KeyBinding{SDL_SCANCODE_LEFT, Settings::NativeButton::Left},
    KeyBinding{SDL_SCANCODE_RIGHT, Settings::NativeButton::Right},
};

struct MouseBinding {
  uint8_t mouse;
  Button button;
};

// Outside play the right and middle buttons are R and L, as the shield's and the target's are in
// play; the left one is the stylus.
constexpr std::array kNameMouse{MouseBinding{SDL_BUTTON_RIGHT, Settings::NativeButton::R},
                                MouseBinding{SDL_BUTTON_MIDDLE, Settings::NativeButton::L}};

struct PadBinding {
  SDL_GamepadButton pad;
  Button button;
};

// Outside play a pad button is the 3DS button of its name on an Xbox pad: A is A (south), B is
// B (east); the triggers are L and R, the bumpers ZL and ZR.
constexpr std::array kNameButtons{
    PadBinding{SDL_GAMEPAD_BUTTON_SOUTH, Settings::NativeButton::A},
    PadBinding{SDL_GAMEPAD_BUTTON_EAST, Settings::NativeButton::B},
    PadBinding{SDL_GAMEPAD_BUTTON_WEST, Settings::NativeButton::X},
    PadBinding{SDL_GAMEPAD_BUTTON_NORTH, Settings::NativeButton::Y},
    PadBinding{SDL_GAMEPAD_BUTTON_START, Settings::NativeButton::Start},
    PadBinding{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, Settings::NativeButton::ZL},
    PadBinding{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, Settings::NativeButton::ZR},
    PadBinding{SDL_GAMEPAD_BUTTON_DPAD_UP, Settings::NativeButton::Up},
    PadBinding{SDL_GAMEPAD_BUTTON_DPAD_DOWN, Settings::NativeButton::Down},
    PadBinding{SDL_GAMEPAD_BUTTON_DPAD_LEFT, Settings::NativeButton::Left},
    PadBinding{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, Settings::NativeButton::Right},
};

struct MenuKey {
  SDL_Scancode key;
  bool MenuPad::*held;
};

// The picker's keys: confirm and back as in a game's menus, X for a game's options. A button's
// first key is the one its hint shows.
constexpr std::array kMenuKeys{
    MenuKey{SDL_SCANCODE_RETURN, &MenuPad::a},   MenuKey{SDL_SCANCODE_E, &MenuPad::a},
    MenuKey{SDL_SCANCODE_SPACE, &MenuPad::a},    MenuKey{SDL_SCANCODE_BACKSPACE, &MenuPad::b},
    MenuKey{SDL_SCANCODE_X, &MenuPad::x},        MenuKey{SDL_SCANCODE_Y, &MenuPad::y},
    MenuKey{SDL_SCANCODE_W, &MenuPad::up},       MenuKey{SDL_SCANCODE_S, &MenuPad::down},
    MenuKey{SDL_SCANCODE_A, &MenuPad::left},     MenuKey{SDL_SCANCODE_D, &MenuPad::right},
    MenuKey{SDL_SCANCODE_UP, &MenuPad::up},      MenuKey{SDL_SCANCODE_DOWN, &MenuPad::down},
    MenuKey{SDL_SCANCODE_LEFT, &MenuPad::left},  MenuKey{SDL_SCANCODE_RIGHT, &MenuPad::right},
    MenuKey{SDL_SCANCODE_Q, &MenuPad::previous}, MenuKey{SDL_SCANCODE_E, &MenuPad::next},
};

struct MenuButton {
  SDL_GamepadButton pad;
  bool MenuPad::*held;
};

constexpr std::array kMenuButtons{
    MenuButton{SDL_GAMEPAD_BUTTON_SOUTH, &MenuPad::a},
    MenuButton{SDL_GAMEPAD_BUTTON_EAST, &MenuPad::b},
    MenuButton{SDL_GAMEPAD_BUTTON_WEST, &MenuPad::x},
    MenuButton{SDL_GAMEPAD_BUTTON_NORTH, &MenuPad::y},
    MenuButton{SDL_GAMEPAD_BUTTON_START, &MenuPad::start},
    MenuButton{SDL_GAMEPAD_BUTTON_DPAD_UP, &MenuPad::up},
    MenuButton{SDL_GAMEPAD_BUTTON_DPAD_DOWN, &MenuPad::down},
    MenuButton{SDL_GAMEPAD_BUTTON_DPAD_LEFT, &MenuPad::left},
    MenuButton{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, &MenuPad::right},
    MenuButton{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, &MenuPad::previous},
    MenuButton{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, &MenuPad::next},
};

// MenuPad's buttons by name, for listKeys.
constexpr std::array kMenuNames{
    std::pair{"a", &MenuPad::a},
    std::pair{"b", &MenuPad::b},
    std::pair{"x", &MenuPad::x},
    std::pair{"y", &MenuPad::y},
    std::pair{"up", &MenuPad::up},
    std::pair{"down", &MenuPad::down},
    std::pair{"left", &MenuPad::left},
    std::pair{"right", &MenuPad::right},
    std::pair{"previous", &MenuPad::previous},
    std::pair{"next", &MenuPad::next},
};

struct StickKey {
  SDL_Scancode key;
  const char *name;
  // The circle pad's axis (0 x, 1 y) and the way the key pushes it.
  size_t axis;
  float push;
};

constexpr std::array kStickKeys{
    StickKey{SDL_SCANCODE_W, "up", 1, 1.0F},
    StickKey{SDL_SCANCODE_S, "down", 1, -1.0F},
    StickKey{SDL_SCANCODE_A, "left", 0, -1.0F},
    StickKey{SDL_SCANCODE_D, "right", 0, 1.0F},
};

// What the core's names of the 3DS buttons (Settings::NativeButton::mapping) all start with.
constexpr std::string_view kButtonPrefix = "button_";

constexpr int16_t kTriggerPressed = 16384;
constexpr float kAxisFull = 32767.0F;
// A stick this far out counts as the pad being used.
constexpr float kStickMoved = 0.5F;

float axis(SDL_Gamepad *pad, SDL_GamepadAxis which) {
  return std::clamp(static_cast<float>(SDL_GetGamepadAxis(pad, which)) / kAxisFull, -1.0F, 1.0F);
}

bool isArrow(SDL_Scancode key) {
  return key == SDL_SCANCODE_UP || key == SDL_SCANCODE_DOWN || key == SDL_SCANCODE_LEFT ||
         key == SDL_SCANCODE_RIGHT;
}

// The larger of two deflections, so keyboard and pads add up without overflowing.
float stronger(float a, float b) {
  return std::abs(a) >= std::abs(b) ? a : b;
}

class ButtonDevice final : public Input::ButtonDevice {
public:
  ButtonDevice(std::shared_ptr<const PadState> state, size_t index)
      : state_(std::move(state)), index_(index) {
  }
  [[nodiscard]] bool GetStatus() const override {
    return state_->buttons[index_];
  }

private:
  std::shared_ptr<const PadState> state_;
  size_t index_;
};

class AnalogDevice final : public Input::AnalogDevice {
public:
  AnalogDevice(std::shared_ptr<const PadState> state, size_t index)
      : state_(std::move(state)), index_(index) {
  }
  [[nodiscard]] std::tuple<float, float> GetStatus() const override {
    auto [x, y] = state_->sticks[index_];
    if (index_ == Stick::CirclePad && state_->circlePad == CirclePadUse::Aimed) {
      return {0.0F, 0.0F};
    }
    if (index_ == Stick::CirclePad && state_->circlePad == CirclePadUse::Both) {
      const auto &[cx, cy] = state_->sticks[Stick::CStick];
      return {stronger(x, cx), stronger(y, cy)};
    }
    return {x, y};
  }

private:
  std::shared_ptr<const PadState> state_;
  size_t index_;
};

// The 3DS lying flat and turning as the pad's state says.
class MotionDevice final : public Input::MotionDevice {
public:
  explicit MotionDevice(std::shared_ptr<const PadState> state) : state_(std::move(state)) {
  }
  [[nodiscard]] std::tuple<Common::Vec3<float>, Common::Vec3<float>> GetStatus() const override {
    const auto &[x, y, z] = state_->gyro;
    return {Common::MakeVec(0.0F, -1.0F, 0.0F), Common::MakeVec(x, y, z)};
  }
  // Every sample is ours, so the core never stretches the rate by the host's frame time.
  std::optional<Common::Vec3<float>> TakeGyroscopeSample() override {
    Common::Vec3<float> rate = Common::MakeVec(state_->gyro[0], state_->gyro[1], state_->gyro[2]);
    if (state_->gyroSource != nullptr) {
      const auto [x, y, z] = state_->gyroSource->takeSample();
      rate += Common::MakeVec(x, y, z);
    }
    return rate;
  }

private:
  std::shared_ptr<const PadState> state_;
};

class MotionFactory final : public Input::Factory<Input::MotionDevice> {
public:
  explicit MotionFactory(std::shared_ptr<const PadState> state) : state_(std::move(state)) {
  }
  std::unique_ptr<Input::MotionDevice> Create(const Common::ParamPackage & /*params*/) override {
    return std::make_unique<MotionDevice>(state_);
  }

private:
  std::shared_ptr<const PadState> state_;
};

template <typename Device, typename Base> class Factory final : public Input::Factory<Base> {
public:
  Factory(std::shared_ptr<const PadState> state, const char *key, size_t count)
      : state_(std::move(state)), key_(key), count_(count) {
  }
  std::unique_ptr<Base> Create(const Common::ParamPackage &params) override {
    const int index = params.Get(key_, -1);
    if (index < 0 || static_cast<size_t>(index) >= count_) {
      return std::make_unique<Base>();
    }
    return std::make_unique<Device>(state_, static_cast<size_t>(index));
  }

private:
  std::shared_ptr<const PadState> state_;
  const char *key_;
  size_t count_;
};

// Whose buttons are on `pad`.
PadArt artOf(SDL_Gamepad *pad) {
  switch (SDL_GetGamepadType(pad)) {
  case SDL_GAMEPAD_TYPE_PS3:
  case SDL_GAMEPAD_TYPE_PS4:
  case SDL_GAMEPAD_TYPE_PS5:
    return PadArt::PlayStation;
  default:
    return PadArt::Xbox;
  }
}

} // namespace

PadInput::PadInput(bool testPads, std::filesystem::path icons)
    : state_(std::make_shared<PadState>()), testPads_(testPads), icons_(std::move(icons)),
      gyro_(kDeviceInHands && !testPads) {
  Input::RegisterFactory<Input::ButtonDevice>(
      kEngine, std::make_shared<Factory<ButtonDevice, Input::ButtonDevice>>(
                   state_, "button", Settings::NativeButton::NumButtons));
  Input::RegisterFactory<Input::AnalogDevice>(
      kEngine, std::make_shared<Factory<AnalogDevice, Input::AnalogDevice>>(
                   state_, "stick", Settings::NativeAnalog::NumAnalogs));
  Input::RegisterFactory<Input::MotionDevice>(kEngine, std::make_shared<MotionFactory>(state_));
}

PadInput::~PadInput() {
  Input::UnregisterFactory<Input::ButtonDevice>(kEngine);
  Input::UnregisterFactory<Input::AnalogDevice>(kEngine);
  Input::UnregisterFactory<Input::MotionDevice>(kEngine);
  for (const HostPad &host : pads_) {
    SDL_CloseGamepad(host.pad);
  }
}

Settings::InputProfile PadInput::profile() {
  Settings::InputProfile profile{};
  profile.name = kEngine;
  for (size_t i = 0; i < profile.buttons.size(); ++i) {
    profile.buttons[i] = std::string("engine:") + kEngine + ",button:" + std::to_string(i);
  }
  for (size_t i = 0; i < profile.analogs.size(); ++i) {
    profile.analogs[i] = std::string("engine:") + kEngine + ",stick:" + std::to_string(i);
  }
  profile.motion_device = std::string("engine:") + kEngine;
  profile.touch_device = "engine:emu_window";
  return profile;
}

void PadInput::handle(const SDL_Event &event) {
  if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
    if (testPads_ && !SDL_IsJoystickVirtual(event.gdevice.which)) {
      return;
    }
    if (SDL_Gamepad *pad = SDL_OpenGamepad(event.gdevice.which)) {
      HostPad host{pad, {}};
      // What it holds is known after its first read.
      SDL_UpdateGamepads();
      for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; ++button) {
        host.heldSince.set(button,
                           SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(button)));
      }
      // The only one is the one in use before it is pressed.
      if (pads_.empty()) {
        padArt_ = artOf(pad);
      }
      pads_.push_back(host);
      lucent::info("pad", "opened {}{}", SDL_GetGamepadName(pad),
                   host.heldSince.any() ? ", a button held already" : "");
      gyro_.opened(pad);
    }
  } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
    SDL_Gamepad *gone = SDL_GetGamepadFromID(event.gdevice.which);
    std::erase_if(pads_, [gone](const HostPad &host) {
      return host.pad == gone;
    });
    gyro_.closed(event.gdevice.which);
    SDL_CloseGamepad(gone);
  } else {
    gyro_.handle(event);
  }
}

bool PadInput::HostPad::holds(SDL_GamepadButton button) const {
  return !heldSince.test(button) && SDL_GetGamepadButton(pad, button);
}

void PadInput::wentDown(SDL_Scancode key) {
  if (key >= 0 && key < SDL_SCANCODE_COUNT) {
    keysDown_.set(key);
  }
}

void PadInput::wentDown(SDL_JoystickID pad, SDL_GamepadButton button) {
  if (button < 0 || button >= SDL_GAMEPAD_BUTTON_COUNT) {
    return;
  }
  const auto host = std::ranges::find(pads_, SDL_GetGamepadFromID(pad), &HostPad::pad);
  if (host != pads_.end() && !host->heldSince.test(button)) {
    buttonsDown_.set(button);
  }
  gyro_.pressed(pad);
}

void PadInput::tapped(SDL_GamepadButton button) {
  buttonsDown_.set(button);
}

MenuPad PadInput::shownMenu(const MenuReads &reads, MenuPad &pending) {
  static constexpr std::array kButtons{
      &MenuPad::up, &MenuPad::down, &MenuPad::left,  &MenuPad::right,    &MenuPad::a,   &MenuPad::b,
      &MenuPad::x,  &MenuPad::y,    &MenuPad::start, &MenuPad::previous, &MenuPad::next};
  MenuPad out;
  for (bool MenuPad::*button : kButtons) {
    const bool pressed = pending.*button || reads.down.*button;
    if (pressed && reads.shown.*button) {
      // Pressed again since the read that showed it held: the menus see it let go first.
      out.*button = false;
      pending.*button = true;
      lucent::info("pad", "a menu press waits a read: the last one was not let go yet");
    } else {
      // Held now, or pressed and let go since the last read.
      out.*button = reads.held.*button || pressed;
      pending.*button = false;
    }
  }
  return out;
}

bool PadInput::leaveLook() {
  if (!lookUp_ || leaveAsked_ || itemLent_ || mode_ != PadMode::Play) {
    return false;
  }
  leaveAsked_ = true;
  leaveUntil_ = SDL_GetTicks() + kOwnPress;
  return true;
}

PadInput::RightPress PadInput::readRightMouse(bool held, bool targeting) {
  const uint64_t now = SDL_GetTicks();
  if (!held) {
    // Held to aim, it stops aiming as it is let go; a click leaves the aim up.
    if (rightMouse_ == RightMouse::TakeAim && now - rightSince_ > kClick) {
      (void)leaveLook();
    }
    rightMouse_ = RightMouse::Up;
    return {};
  }
  if (rightMouse_ == RightMouse::Up) {
    rightSince_ = now;
    if (leaveLook()) {
      rightMouse_ = RightMouse::Leave;
    } else if (itemInHand_ && aimedBy_ && !targeting) {
      rightMouse_ = RightMouse::TakeAim;
      holdsSlot_ = itemHolds_;
    } else {
      rightMouse_ = RightMouse::Shield;
    }
  }
  return {.shield = rightMouse_ == RightMouse::Shield,
          .aim = rightMouse_ == RightMouse::TakeAim && now - rightSince_ < kOwnPress};
}

void PadInput::readHost() {
  PadState state;
  state.gyro = state_->gyro;
  state.gyroSource = state_->gyroSource;
  state.circlePad = state_->circlePad;
  const bool play = game_ != nullptr && (mode_ == PadMode::Play || mode_ == PadMode::Assign);
  // The pause menus read the pad by name and the keyboard through their own keys; the left mouse
  // button is the stylus, the others nothing.
  const bool pause = game_ != nullptr && mode_ == PadMode::Menu;
  uint32_t held = 0;
  uint16_t slots = 0;
  // The left mouse button, RT or the sword's place while an item is aimed.
  bool fire = false;
  // Such a press is the shot's until it is let go, though the shot has ended the aim (a boomerang's
  // throw does): it never goes on to draw the sword.
  const bool shoots = itemAimed_ || firing_;
  bool sword = false;
  const auto press = [&](Verb verb) {
    sword = sword || verb == Verb::Sword;
    // A screen that assigns slots closes on the input that opened it.
    const bool leaves = mode_ == PadMode::Assign && verb == Verb::ItemScreen;
    held |= leaves ? game_->leave : game_->buttons[static_cast<size_t>(verb)];
  };
  const bool *keys = SDL_GetKeyboardState(nullptr);
  if (mode_ != readMode_ && (mode_ == PadMode::Menu || readMode_ == PadMode::Menu)) {
    staleKeys_.set();
    for (HostPad &host : pads_) {
      host.heldSince.set();
    }
  }
  readMode_ = mode_;
  for (size_t key = 0; key < staleKeys_.size(); ++key) {
    staleKeys_[key] = staleKeys_[key] && keys[key];
  }
  const auto keyDown = [&](SDL_Scancode key) {
    return keys[key] && !staleKeys_[key] && (!typing_ || isArrow(key));
  };
  // Alt with a key is the window's (Alt+Enter), never the game's.
  const bool windowChord = (SDL_GetModState() & SDL_KMOD_ALT) != 0;
  bool keyHeld = false;
  if (play) {
    for (const PlayKey &binding : kPlayKeys) {
      if (keyDown(binding.key) && !windowChord) {
        keyHeld = true;
        press(binding.verb);
      }
    }
    // A screen that assigns slots goes back on Backspace, as the menus do.
    if (mode_ == PadMode::Assign && keyDown(SDL_SCANCODE_BACKSPACE) && !windowChord) {
      keyHeld = true;
      held |= bit(Settings::NativeButton::B);
    }
    // A screen that assigns slots keeps the left button as the stylus.
    const SDL_MouseButtonFlags stylus = mode_ == PadMode::Assign ? SDL_BUTTON_LMASK : 0;
    const SDL_MouseButtonFlags mouse = SDL_GetMouseState(nullptr, nullptr) & ~stylus;
    const bool targeting = keyDown(SDL_SCANCODE_Q) || (mouse & SDL_BUTTON_MMASK) != 0;
    const RightPress right = readRightMouse((mouse & SDL_BUTTON_RMASK) != 0, targeting);
    if (right.aim) {
      slots |= static_cast<uint16_t>(1U << *aimedBy_);
    }
    for (const PlayMouse &binding : kPlayMouse) {
      if ((mouse & SDL_BUTTON_MASK(binding.button)) != 0) {
        keyHeld = true;
        if (binding.button == SDL_BUTTON_RIGHT && !right.shield) {
          continue;
        }
        if (binding.verb == Verb::Sword && shoots) {
          fire = true;
        } else {
          press(binding.verb);
        }
      }
    }
  } else {
    // A game whose ocarina, but not its song list (PadMode::Assign), takes the pad's A and B the
    // other way round gets the keys' that way, so that they mean what they do elsewhere: B puts the
    // ocarina away, A is its highest note.
    const auto given = [&](Button button) {
      const bool swapped =
          ocarinaUp_ && mode_ != PadMode::Assign && game_ != nullptr && game_->ocarinaSwaps;
      if (swapped && button == Settings::NativeButton::A) {
        return bit(Settings::NativeButton::B);
      }
      if (swapped && button == Settings::NativeButton::B) {
        return bit(Settings::NativeButton::A);
      }
      return bit(button);
    };
    const auto pressKeys = [&](std::span<const KeyBinding> bindings) {
      for (const KeyBinding &binding : bindings) {
        if (keyDown(binding.key) && !windowChord) {
          keyHeld = true;
          held |= given(binding.button);
        }
      }
    };
    if (pause) {
      pressKeys(kPauseKeys);
    } else {
      pressKeys(kNameKeys);
      pressKeys(kNoteKeys);
    }
    const SDL_MouseButtonFlags mouse = pause ? 0 : SDL_GetMouseState(nullptr, nullptr);
    for (const MouseBinding &binding : kNameMouse) {
      if ((mouse & SDL_BUTTON_MASK(binding.mouse)) != 0) {
        keyHeld = true;
        held |= bit(binding.button);
      }
    }
  }
  // The slots' keys assign on the pause menus' tabs too, which give 1 to 8 no other meaning.
  if (play || pause) {
    for (size_t i = 0; i < kSlotKeys.size(); ++i) {
      if (keyDown(kSlotKeys[i])) {
        keyHeld = true;
        slots |= static_cast<uint16_t>(1U << i);
      }
    }
  }
  if (play) {
    for (size_t i = 0; i < kVerbCount; ++i) {
      if (((touch_.verbs >> i) & 1U) == 0) {
        continue;
      }
      if (const auto verb = static_cast<Verb>(i); verb == Verb::Sword && shoots) {
        fire = true;
      } else {
        press(verb);
      }
    }
    slots |= touch_.slots;
  }
  held |= touch_.buttons;
  if (play && SDL_GetTicks() < leaveUntil_) {
    held |= game_->buttons[static_cast<size_t>(Verb::Action)];
  }
  if (SDL_GetTicks() < backUntil_) {
    held |= bit(ocarinaUp_ ? awayButton() : Settings::NativeButton::B);
  }
  MenuPad menu;
  menu.b = SDL_GetTicks() < backUntil_;
  MenuPad menuDown;
  for (const MenuKey &binding : kMenuKeys) {
    menu.*binding.held = menu.*binding.held || keys[binding.key];
    menuDown.*binding.held = menuDown.*binding.held || keysDown_.test(binding.key);
    keyHeld = keyHeld || keys[binding.key];
  }
  keysDown_.reset();
  auto &circle = state.sticks[Settings::NativeAnalog::CirclePad];
  for (const StickKey &binding : kStickKeys) {
    if (keys[binding.key] && !typing_) {
      keyHeld = true;
      circle[binding.axis] += binding.push;
    }
  }
  circle = {stronger(circle[0], touch_.stick[0]), stronger(circle[1], touch_.stick[1])};
  MenuPad padMenu;
  MenuPad padMenuDown;
  bool padHeld = false;
  bool chord = false;
  auto &cStick = state.sticks[Settings::NativeAnalog::CStick];
  for (HostPad &host : pads_) {
    SDL_Gamepad *const pad = host.pad;
    for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; ++button) {
      if (!SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(button))) {
        host.heldSince.reset(button);
      }
    }
    const bool padChord = play && host.holds(kChord);
    chord = chord || padChord;
    const bool othersHeld = std::exchange(padHeld, padChord);
    if (play) {
      for (const PlayButton &binding : kPlayButtons) {
        if (!host.holds(binding.pad)) {
          continue;
        }
        padHeld = true;
        const int slot = padChord ? binding.chordSlot : binding.slot;
        if (slot != kNoSlot) {
          slots |= static_cast<uint16_t>(1U << static_cast<unsigned>(slot));
        } else if (padChord && binding.chordVerb) {
          press(*binding.chordVerb);
        } else if (binding.verb) {
          press(*binding.verb);
        }
      }
    } else {
      // View alone is the app's settings; with the chord it is Select, and the chord is not ZL.
      const bool select = host.holds(kChord) && host.holds(SDL_GAMEPAD_BUTTON_BACK);
      if (select) {
        padHeld = true;
        held |= bit(Settings::NativeButton::Select);
      }
      for (const PadBinding &binding : kNameButtons) {
        if (host.holds(binding.pad) && !(select && binding.pad == kChord)) {
          padHeld = true;
          held |= bit(binding.button);
        }
      }
    }
    if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTriggerPressed) {
      padHeld = true;
      if (play) {
        press(Verb::Target);
      } else {
        held |= bit(Settings::NativeButton::L);
      }
    }
    if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTriggerPressed) {
      padHeld = true;
      if (play && shoots) {
        fire = true;
      } else if (play) {
        press(Verb::Shield);
      } else {
        held |= bit(Settings::NativeButton::R);
      }
    }
    // SDL's y grows downward; the 3DS's grows upward.
    circle[0] = stronger(circle[0], axis(pad, SDL_GAMEPAD_AXIS_LEFTX));
    circle[1] = stronger(circle[1], -axis(pad, SDL_GAMEPAD_AXIS_LEFTY));
    cStick[0] = stronger(cStick[0], axis(pad, SDL_GAMEPAD_AXIS_RIGHTX));
    cStick[1] = stronger(cStick[1], -axis(pad, SDL_GAMEPAD_AXIS_RIGHTY));
    padHeld = padHeld || std::abs(axis(pad, SDL_GAMEPAD_AXIS_LEFTX)) > kStickMoved ||
              std::abs(axis(pad, SDL_GAMEPAD_AXIS_LEFTY)) > kStickMoved;
    if (padHeld) {
      padArt_ = artOf(pad);
    }
    padHeld = padHeld || othersHeld;
    for (const MenuButton &binding : kMenuButtons) {
      padMenu.*binding.held = padMenu.*binding.held || host.holds(binding.pad);
    }
    padMenu.left = padMenu.left || axis(pad, SDL_GAMEPAD_AXIS_LEFTX) < -kStickMoved;
    padMenu.right = padMenu.right || axis(pad, SDL_GAMEPAD_AXIS_LEFTX) > kStickMoved;
    padMenu.up = padMenu.up || axis(pad, SDL_GAMEPAD_AXIS_LEFTY) < -kStickMoved;
    padMenu.down = padMenu.down || axis(pad, SDL_GAMEPAD_AXIS_LEFTY) > kStickMoved;
  }
  for (const MenuButton &binding : kMenuButtons) {
    // Outside the pads' loop: a hint is tapped with no pad connected too.
    padMenuDown.*binding.held = padMenuDown.*binding.held || buttonsDown_.test(binding.pad);
    menu.*binding.held = menu.*binding.held || padMenu.*binding.held;
    menuDown.*binding.held = menuDown.*binding.held || padMenuDown.*binding.held;
  }
  for (bool MenuPad::*held : {&MenuPad::left, &MenuPad::right, &MenuPad::up, &MenuPad::down}) {
    menu.*held = menu.*held || padMenu.*held;
  }
  if (mode_ == PadMode::Play) {
    if (sword && !swordHeld_ && !itemAimed_) {
      aimedBy_.reset();
    }
    // What the sword button aims stays its own: a slot pressed meanwhile takes out nothing.
    if (const uint16_t pressed = slots & static_cast<uint16_t>(~slots_);
        pressed != 0 && (!itemAimed_ || aimedBy_)) {
      aimedBy_ = static_cast<size_t>(std::countr_zero(pressed));
    }
  }
  swordHeld_ = sword;
  firing_ = fire;
  const uint16_t itemSlot = aimedBy_ ? static_cast<uint16_t>(1U << *aimedBy_) : uint16_t{0};
  if (itemHolds_ && !itemLent_) {
    slotSpent_ = fire || (slotSpent_ && (slots & itemSlot) != 0);
    holdsSlot_ = holdsSlot_ && !fire;
    if (slotSpent_) {
      slots &= static_cast<uint16_t>(~itemSlot);
    } else if (holdsSlot_) {
      slots |= itemSlot;
    }
  } else if (fire && aimedBy_ && !itemLent_) {
    slots |= itemSlot;
  } else if (fire) {
    held |= game_->buttons[static_cast<size_t>(Verb::Sword)];
  }
  for (size_t i = 0; i < state.buttons.size(); ++i) {
    state.buttons[i] = ((held >> i) & 1U) != 0;
  }
  gameHeld_ = held != 0 || slots != 0;
  songsHeld_ = ((held >> Settings::NativeButton::ZR) & 1U) != 0;
  if (mode_ == PadMode::None || withheld_) {
    gameHeld_ = false;
    state.buttons = {};
    state.sticks = {};
    slots = assigns_ ? slots : uint16_t{0};
    chord = false;
  }
  buttonsDown_.reset();
  menu_ = shownMenu({menu, menuDown, menu_}, menuPending_);
  padMenu_ = shownMenu({padMenu, padMenuDown, padMenu_}, padMenuPending_);
  slots_ = slots;
  chord_ = chord;
  // The keyboard wins a frame both are held in: it is the one in the player's hands last. Fingers
  // say so as they come down (game_window.cpp).
  if (keyHeld) {
    lastDevice_ = HostDevice::Keyboard;
  } else if (padHeld) {
    lastDevice_ = HostDevice::Pad;
  }
  *state_ = state;
}

Prompt PadInput::slotPrompt(size_t slot) {
  Prompt prompt;
  for (const PlayButton &binding : kPlayButtons) {
    if (binding.slot == static_cast<int>(slot)) {
      prompt.pad = binding.pad;
      break;
    }
    if (binding.chordSlot == static_cast<int>(slot)) {
      prompt.pad = binding.pad;
      prompt.chord = true;
    }
  }
  if (slot < kSlotKeys.size()) {
    prompt.key = kSlotKeys[slot];
  }
  return prompt;
}

Button PadInput::noteButton(size_t note) const {
  const Button button = kNoteKeys.at(note).button;
  return button == Settings::NativeButton::A && game_ != nullptr && game_->ocarinaSwaps
             ? Settings::NativeButton::B
             : button;
}

Button PadInput::awayButton() const {
  return game_ != nullptr && game_->ocarinaSwaps ? Settings::NativeButton::A
                                                 : Settings::NativeButton::B;
}

Prompt PadInput::namePrompt(Button button) {
  Prompt prompt;
  if (button == Settings::NativeButton::L) {
    prompt.trigger = SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
  } else if (button == Settings::NativeButton::R) {
    prompt.trigger = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
  } else if (const auto *pad = std::ranges::find(kNameButtons, button, &PadBinding::button);
             pad != kNameButtons.end()) {
    prompt.pad = pad->pad;
  }
  if (const auto *key = std::ranges::find(kNameKeys, button, &KeyBinding::button);
      key != kNameKeys.end()) {
    prompt.key = key->key;
  }
  return prompt;
}

Prompt PadInput::notePrompt(size_t note) const {
  Prompt prompt = namePrompt(noteButton(note));
  prompt.key = kNoteKeys.at(note).key;
  return prompt;
}

Prompt PadInput::awayPrompt() const {
  Prompt prompt = namePrompt(awayButton());
  // The keys give B's meaning to what puts it away in every game.
  prompt.key = namePrompt(Settings::NativeButton::B).key;
  return prompt;
}

Prompt PadInput::songsPrompt() {
  return namePrompt(Settings::NativeButton::ZR);
}

Prompt PadInput::verbPrompt(Verb verb) {
  Prompt prompt;
  if (const auto *pad = std::ranges::find(kPlayButtons, std::optional(verb), &PlayButton::verb);
      pad != kPlayButtons.end()) {
    prompt.pad = pad->pad;
  } else if (const auto *chorded =
                 std::ranges::find(kPlayButtons, std::optional(verb), &PlayButton::chordVerb);
             chorded != kPlayButtons.end()) {
    prompt.pad = chorded->pad;
    prompt.chord = true;
  }
  if (const auto *key = std::ranges::find(kPlayKeys, verb, &PlayKey::verb);
      key != kPlayKeys.end()) {
    prompt.key = key->key;
  }
  if (const auto *mouse = std::ranges::find(kPlayMouse, verb, &PlayMouse::verb);
      mouse != kPlayMouse.end()) {
    prompt.mouse = mouse->button;
  }
  return prompt;
}

Prompt PadInput::menuPrompt(bool MenuPad::*held) {
  Prompt prompt;
  if (const auto *pad = std::ranges::find(kMenuButtons, held, &MenuButton::held);
      pad != kMenuButtons.end()) {
    prompt.pad = pad->pad;
  }
  if (const auto *key = std::ranges::find(kMenuKeys, held, &MenuKey::held);
      key != kMenuKeys.end()) {
    prompt.key = key->key;
  }
  return prompt;
}

void PadInput::listKeys(std::ostream &out) {
  const auto line = [&out](std::string_view table, std::string_view name, std::string_view key) {
    out << table << '\t' << name << '\t' << key << '\n';
  };
  for (const MenuKey &binding : kMenuKeys) {
    line("menu",
         std::ranges::find(kMenuNames, binding.held,
                           &std::pair<const char *, bool MenuPad::*>::second)
             ->first,
         SDL_GetScancodeName(binding.key));
  }
  for (const KeyBinding &binding : kNameKeys) {
    line("name",
         std::string_view(Settings::NativeButton::mapping[binding.button])
             .substr(kButtonPrefix.size()),
         SDL_GetScancodeName(binding.key));
  }
  for (const KeyBinding &binding : kNoteKeys) {
    line("note",
         std::string_view(Settings::NativeButton::mapping[binding.button])
             .substr(kButtonPrefix.size()),
         SDL_GetScancodeName(binding.key));
  }
  const auto *back = std::ranges::find(kNameKeys, Settings::NativeButton::B, &KeyBinding::button);
  line("note", "away", SDL_GetScancodeName(back->key));
  for (const KeyBinding &binding : kPauseKeys) {
    line("pause",
         std::string_view(Settings::NativeButton::mapping[binding.button])
             .substr(kButtonPrefix.size()),
         SDL_GetScancodeName(binding.key));
  }
  const auto verbName = [](Verb verb) {
    return std::ranges::find(kVerbNames, verb, &std::pair<std::string_view, Verb>::second)->first;
  };
  for (const PlayKey &binding : kPlayKeys) {
    line("play", verbName(binding.verb), SDL_GetScancodeName(binding.key));
  }
  for (const PlayMouse &binding : kPlayMouse) {
    line("mouse", verbName(binding.verb), std::to_string(binding.button));
  }
  for (const MouseBinding &binding : kNameMouse) {
    line("mouse",
         std::string_view(Settings::NativeButton::mapping[binding.button])
             .substr(kButtonPrefix.size()),
         std::to_string(binding.mouse));
  }
  for (size_t slot = 0; slot < kSlotKeys.size(); ++slot) {
    line("slot", std::to_string(slot), SDL_GetScancodeName(kSlotKeys[slot]));
  }
  for (const StickKey &binding : kStickKeys) {
    line("stick", binding.name, SDL_GetScancodeName(binding.key));
  }
}

// The 3DS buttons each game's mod set reads for a verb, in Verb's order: Action, Sword, Shield,
// Target, FirstPerson, Pause, Map, ItemScreen, Ocarina.
constexpr std::array<PadInput::GameVerbs, 2> PadInput::kGames{
    // Ocarina of Time 3D, its patch (patch/oot3d/hud_buttons.cpp): the D-pad's Left is View, Up
    // the item screen, Down the gear, Right the ocarina; Select the map.
    GameVerbs{"0004000000033500",
              {bit(Settings::NativeButton::A), bit(Settings::NativeButton::B),
               bit(Settings::NativeButton::R), bit(Settings::NativeButton::L),
               bit(Settings::NativeButton::Left), bit(Settings::NativeButton::Start),
               bit(Settings::NativeButton::Select), bit(Settings::NativeButton::Up),
               bit(Settings::NativeButton::Right)},
              bit(Settings::NativeButton::Start),
              true},
    // Majora's Mask 3D with our patch: ZL is View, Select the Items screen, and ZR with
    // Start the Gear screen, with Select the map, with A the ocarina.
    GameVerbs{"0004000000125500",
              {bit(Settings::NativeButton::A), bit(Settings::NativeButton::B),
               bit(Settings::NativeButton::R), bit(Settings::NativeButton::L),
               bit(Settings::NativeButton::ZL),
               bit(Settings::NativeButton::ZR) | bit(Settings::NativeButton::Start),
               bit(Settings::NativeButton::ZR) | bit(Settings::NativeButton::Select),
               bit(Settings::NativeButton::Select),
               bit(Settings::NativeButton::ZR) | bit(Settings::NativeButton::A)},
              bit(Settings::NativeButton::Select),
              false},
};

void PadInput::bindGame(std::string_view titleId) {
  const auto *found = std::ranges::find(kGames, titleId, &GameVerbs::titleId);
  game_ = found != kGames.end() ? found : nullptr;
  mode_ = PadMode::ByName;
}

void PadInput::setButtons(uint32_t mask) {
  for (size_t i = 0; i < state_->buttons.size(); ++i) {
    state_->buttons[i] = ((mask >> i) & 1U) != 0 && !withheld_;
  }
  // The app's own pages read them too, by the 3DS's names.
  const auto held = [mask](Settings::NativeButton::Values button) {
    return ((mask >> button) & 1U) != 0;
  };
  songsHeld_ = held(Settings::NativeButton::ZR);
  menu_ = {.up = held(Settings::NativeButton::Up),
           .down = held(Settings::NativeButton::Down),
           .left = held(Settings::NativeButton::Left),
           .right = held(Settings::NativeButton::Right),
           .a = held(Settings::NativeButton::A),
           .b = held(Settings::NativeButton::B),
           .x = held(Settings::NativeButton::X),
           .y = held(Settings::NativeButton::Y),
           .start = held(Settings::NativeButton::Start),
           .previous = held(Settings::NativeButton::L),
           .next = held(Settings::NativeButton::R)};
}

void PadInput::setStick(Stick stick, float x, float y) {
  state_->sticks[stick] = {std::clamp(x, -1.0F, 1.0F), std::clamp(y, -1.0F, 1.0F)};
}

void PadInput::setGyro(float x, float y, float z) {
  state_->gyro = {x, y, z};
}

} // namespace z3d::app
