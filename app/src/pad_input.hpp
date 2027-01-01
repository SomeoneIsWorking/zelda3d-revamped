// The 3DS pad the core reads: an input engine ("z3d") whose state the player's keyboard, mouse
// and gamepads or the tools' commands set. In play the host's inputs follow one layout for every
// game (docs/plans/pc-controls-hud.md): verbs on fixed buttons and eleven item slots, which the
// game's patch takes from the slot link (slot_link.hpp).
#pragma once

#include "button_icons.hpp"
#include "gyro_aim.hpp"

#include "common/settings.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_timer.h>

#include <array>
#include <bitset>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

union SDL_Event;

namespace z3d::app {

// Something that turns the 3DS by its own account (mouse_aim.hpp).
class GyroSource {
public:
  GyroSource() = default;
  virtual ~GyroSource() = default;
  GyroSource(const GyroSource &) = delete;
  GyroSource &operator=(const GyroSource &) = delete;
  GyroSource(GyroSource &&) = delete;
  GyroSource &operator=(GyroSource &&) = delete;
  // The rate for one gyroscope sample of the HID service, degrees a second on PadState::gyro's
  // axes; called once per sample.
  virtual std::array<float, 3> takeSample() = 0;
};

// What the game's circle pad is while its look is first person (mouse_aim.hpp).
enum class CirclePadUse : uint8_t {
  Game,
  // Centred: the app turns the aim by both sticks itself.
  Aimed,
  // The stronger of both sticks: the game turns the aim by its circle pad.
  Both
};

struct PadState {
  // Indexed by Settings::NativeButton.
  std::array<bool, Settings::NativeButton::NumButtons> buttons{};
  // Indexed by Settings::NativeAnalog: x right, y up, each -1..1.
  std::array<std::array<float, 2>, Settings::NativeAnalog::NumAnalogs> sticks{};
  CirclePadUse circlePad = CirclePadUse::Game;
  // The 3DS turning, in degrees a second of the game's time, on the core's axes: x points left
  // along the D-pad, y out of the touch screen, z up along the D-pad; right-handed.
  std::array<float, 3> gyro{};
  // Turns the 3DS on top of that, sample by sample; null without one.
  GyroSource *gyroSource = nullptr;
};

// The item slots: Y, B and RB, the D-pad's Up, Right, Down and Left, then A, B, X and Y with the
// chord held.
inline constexpr size_t kSlotCount = 11;

// Which table the host's inputs go through, as the game's patch asks (tools/z3dmods/slot_link.py):
// by name outside play (the 3DS button of the same name: menus, the ocarina), the play layout,
// the play layout with the mouse left as the stylus (a screen that assigns slots), the pause
// menus' table (by name, with the menus' own keys), or none: the host's inputs are the app's
// menus' alone while the games play themselves (the title picker).
enum class PadMode : uint8_t { ByName, Play, Assign, Menu, None };

// What a host input does in play, the same in every game.
enum class Verb : uint8_t {
  Action,
  Sword,
  Shield,
  Target,
  FirstPerson,
  Pause,
  Map,
  ItemScreen,
  Ocarina
};
inline constexpr size_t kVerbCount = 9;
// The verbs' names in a HUD's description and in listKeys.
inline constexpr std::array kVerbNames{
    std::pair{std::string_view("action"), Verb::Action},
    std::pair{std::string_view("sword"), Verb::Sword},
    std::pair{std::string_view("shield"), Verb::Shield},
    std::pair{std::string_view("target"), Verb::Target},
    std::pair{std::string_view("first_person"), Verb::FirstPerson},
    std::pair{std::string_view("pause"), Verb::Pause},
    std::pair{std::string_view("map"), Verb::Map},
    std::pair{std::string_view("item_screen"), Verb::ItemScreen},
    std::pair{std::string_view("ocarina"), Verb::Ocarina}};

// What the picker and menus read: the host's buttons by their names on an Xbox pad, and the
// keys that stand for them, before any game's layout.
struct MenuPad {
  // The D-pad, the left stick or the arrow keys.
  bool up = false;
  bool down = false;
  bool left = false;
  bool right = false;
  bool a = false;
  bool b = false;
  bool x = false;
  bool y = false;
  bool start = false;
  // The tabs left and right of the one that is up. On the keyboard `next` shares its key with a,
  // and a screen with tabs reads it first.
  bool previous = false;
  bool next = false;
};

// What the player last pressed something on; the mouse counts as the keyboard.
enum class HostDevice : uint8_t { Pad, Keyboard, Touch };
// The devices' names in a HUD's description and the tools' commands.
inline constexpr std::array kDeviceNames{
    std::pair{std::string_view("pad"), HostDevice::Pad},
    std::pair{std::string_view("keyboard"), HostDevice::Keyboard},
    std::pair{std::string_view("touch"), HostDevice::Touch}};

// What the fingers on the screen hold (touch_controls.hpp): verbs by Verb and 3DS buttons by
// NativeButton as bits, the slots, and the circle pad, x right and y up.
struct TouchHeld {
  uint32_t verbs = 0;
  uint32_t buttons = 0;
  uint16_t slots = 0;
  std::array<float, 2> stick{};
};

// Which ways the sticks and a finger turn a look the other way round.
struct InvertedLook {
  bool x = false;
  bool y = false;
};

// The player's choices of it: the free camera's, and first person's with every aimed item.
struct InvertedLooks {
  InvertedLook camera;
  InvertedLook aim;
};

// The device in use, and whose buttons a pad's prompts show.
struct InUse {
  HostDevice device = HostDevice::Pad;
  PadArt art = PadArt::Xbox;
};

// The host inputs that press something, for whoever draws a prompt: a pad button (with the
// chord held or not), and a key or a mouse button (SDL_BUTTON_*).
struct Prompt {
  std::optional<SDL_GamepadButton> pad;
  std::optional<SDL_GamepadAxis> trigger;
  bool chord = false;
  std::optional<SDL_Scancode> key;
  std::optional<uint8_t> mouse;
};

class PadInput {
public:
  // The pad button that is the chord.
  static constexpr SDL_GamepadButton kChord = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;

  // Registers the engine; the core's devices made from profile() read this pad until destruction.
  // With `testPads` it opens the input tests' own pads alone (test_pad.hpp), never one of the
  // system's.
  // `icons` is the file of the player's button icons (button_icons.hpp), or empty.
  PadInput(bool testPads, std::filesystem::path icons);
  ~PadInput();
  PadInput(const PadInput &) = delete;
  PadInput &operator=(const PadInput &) = delete;
  PadInput(PadInput &&) = delete;
  PadInput &operator=(PadInput &&) = delete;

  // Every button and stick on this engine, touch on the window.
  [[nodiscard]] static Settings::InputProfile profile();

  // Opens and closes gamepads as they come and go.
  void handle(const SDL_Event &event);
  // A key or pad button went down (no repeat): the menus read it as pressed even when it was let
  // go before the next readHost, as on a slow frame.
  void wentDown(SDL_Scancode key);
  void wentDown(SDL_JoystickID pad, SDL_GamepadButton button);
  // A hint that names a pad's button was tapped, whether or not a pad is connected.
  void tapped(SDL_GamepadButton button);
  // The fingers' part of the next readHost.
  void setTouch(const TouchHeld &held) {
    touch_ = held;
  }
  // The player's keyboard, mouse buttons, gamepads and fingers, as they are held now.
  void readHost();
  // NativeButton bits, which the app's own pages read as well (menu(), songsHeld()).
  void setButtons(uint32_t mask);
  void setStick(Settings::NativeAnalog::Values stick, float x, float y);
  // PadState::gyro, held until set again.
  void setGyro(float x, float y, float z);
  // PadState::gyroSource, which outlives its stay here; null takes it out.
  void setGyroSource(GyroSource *source) {
    state_->gyroSource = source;
  }
  void useCirclePad(CirclePadUse use) {
    state_->circlePad = use;
  }
  // The play layout of the game with this title ID from here on; a game without one is by name.
  void bindGame(std::string_view titleId);
  // The table from the next readHost on, and whether the ocarina's screen is up.
  void setMode(PadMode mode, bool ocarinaUp = false) {
    mode_ = assigns_ ? PadMode::Assign : mode;
    ocarinaUp_ = ocarinaUp;
  }
  [[nodiscard]] PadMode mode() const {
    return mode_;
  }
  // B held for the game's next few reads, long enough for it to see the press.
  void pressBack() {
    backUntil_ = SDL_GetTicks() + kBackPress;
  }
  // The keyboard types text: of its keys only the arrows go on to the game.
  void typeText(bool typing) {
    typing_ = typing;
    staleKeys_.set();
  }
  // The game gets nothing of what is held, which a keyboard over it reads as a menu does.
  void withhold(bool withheld) {
    withheld_ = withheld;
  }
  // The app's own screen takes a slot: the host's inputs are the slots', and the game still gets
  // nothing of them (withhold).
  void assignSlots(bool assigns) {
    assigns_ = assigns;
    mode_ = assigns ? PadMode::Assign : PadMode::ByName;
  }
  // The ocarina's note `note`, 0 to 4 low to high: the 3DS button that plays it in this game, and
  // what presses it. What puts the ocarina away.
  static constexpr size_t kNotes = 5;
  [[nodiscard]] Settings::NativeButton::Values noteButton(size_t note) const;
  [[nodiscard]] Prompt notePrompt(size_t note) const;
  [[nodiscard]] Settings::NativeButton::Values awayButton() const;
  [[nodiscard]] Prompt awayPrompt() const;
  // What opens the ocarina's song list, and whether it is held.
  [[nodiscard]] static Prompt songsPrompt();
  [[nodiscard]] bool songsHeld() const {
    return songsHeld_;
  }
  // The slots held now, bit n for slot n.
  [[nodiscard]] uint16_t slotsHeld() const {
    return slots_;
  }
  // Whether the pad's chord is held.
  [[nodiscard]] bool chordHeld() const {
    return chord_;
  }
  // The tools hold slots and the chord themselves.
  void setSlots(uint16_t slots, bool chord) {
    slots_ = slots;
    chord_ = chord;
  }
  // Whether readHost found a button, slot or the fire of play held: the game would read it.
  [[nodiscard]] bool gameInputHeld() const {
    return gameHeld_;
  }
  [[nodiscard]] HostDevice lastDevice() const {
    return lastDevice_;
  }
  [[nodiscard]] InUse inUse() const {
    return {lastDevice_, icons_.chosen().value_or(padArt_)};
  }
  // The player's choice of them.
  [[nodiscard]] ButtonIcons &icons() {
    return icons_;
  }
  // A finger or a click says it is the one in use; the tools, which their input stands for.
  void setDevice(HostDevice device) {
    lastDevice_ = device;
  }
  // What presses a slot and a verb in play.
  [[nodiscard]] static Prompt slotPrompt(size_t slot);
  [[nodiscard]] static Prompt verbPrompt(Verb verb);
  // What presses a button of the menus: a MenuPad member.
  [[nodiscard]] static Prompt menuPrompt(bool MenuPad::*held);
  // Every key and mouse binding, a "<table>\t<name>\t<key>" line each, for the tools
  // (tools/z3dmods/app_keys.py): menu, name (a 3DS button outside play), play (a verb), mouse
  // (a verb's mouse button, or a 3DS button's outside play), slot, stick and chord.
  static void listKeys(std::ostream &out);
  // Game options (game_options.hpp).
  void scaleMouse(double scale) {
    mouseScale_ = scale;
  }
  // Times the mouse's degrees a count (mouse_aim.hpp).
  [[nodiscard]] double mouseScale() const {
    return mouseScale_;
  }
  void invertLooks(const InvertedLooks &inverted) {
    inverted_ = inverted;
  }
  [[nodiscard]] const InvertedLooks &invertedLooks() const {
    return inverted_;
  }
  void chooseGyro(const GyroAim::Choice &choice) {
    gyro_.choose(choice);
  }
  // Whether a game plays, which the gyroscopes are on for.
  void listenToGyro(bool listening) {
    gyro_.listen(listening);
  }
  // The view's turn by the gyroscope in the player's hands since the last call: degrees right and
  // down.
  [[nodiscard]] std::array<double, 2> takeGyroTurn() {
    return gyro_.takeTurn(lastDevice_ == HostDevice::Touch);
  }
  // Whether an item is aimed (mouse_aim.hpp), in first person or ready while targeting: the left
  // mouse button and RT then press what took it out, which fires it, instead of the sword and the
  // shield: its slot, or the sword button for what a form does with that (Deku Link's bubble); so
  // does the sword's place on the screen.
  void aimItem(bool aimed) {
    itemAimed_ = aimed;
  }
  // What the player's hands and eyes are at (mouse_aim.hpp), for the right mouse button and
  // Escape: `look` in a first-person view, an item aimed or not, which they leave; `inHand` with
  // an item that aims in Link's hand and no look, which the right button takes up. It is the
  // shield's everywhere else. `holds`: that item is aimed while its slot is held and thrown as it
  // is let go, so the slot is held here for as long as the aim lasts.
  void aimByMouse(bool look, bool inHand, bool holds) {
    // The hold ends with the aim it brought up.
    holdsSlot_ = holdsSlot_ && holds && (look || !lookUp_);
    lookUp_ = look;
    itemInHand_ = inHand;
    itemHolds_ = holds;
    leaveAsked_ = leaveAsked_ && look;
  }
  // Leaves the first-person view with the item still in hand; false without one, or where it has
  // been asked to end and stays (a shooting gallery's).
  bool leaveLook();
  // Whether a minigame lends an item (hud.hpp): it is on the sword's button, whatever slot was
  // pressed before, and that button fires it.
  void lendItem(bool lent) {
    itemLent_ = lent;
  }

  [[nodiscard]] const PadState &state() const {
    return *state_;
  }
  // As readHost last found the host.
  [[nodiscard]] const MenuPad &menu() const {
    return menu_;
  }
  // menu() from the pads alone, for a screen whose keyboard types text.
  [[nodiscard]] const MenuPad &padMenu() const {
    return padMenu_;
  }

private:
  // What presses a 3DS button outside play.
  [[nodiscard]] static Prompt namePrompt(Settings::NativeButton::Values button);
  struct MenuReads {
    // Held now.
    const MenuPad &held;
    // Went down since the last read.
    const MenuPad &down;
    // What the last read showed.
    const MenuPad &shown;
  };
  // What the menus read: what is held, with each press that went down and up between reads held
  // once, and a press the last read already held kept in `pending` for the next.
  static MenuPad shownMenu(const MenuReads &reads, MenuPad &pending);
  // The 3DS buttons a game's mod set reads for each verb: NativeButton bits by Verb.
  struct GameVerbs {
    std::string_view titleId;
    std::array<uint32_t, kVerbCount> buttons;
    // What leaves a screen that assigns slots.
    uint32_t leave;
    // The ocarina's page that plays takes the pad's A as its B, which puts it away, and B as its A.
    bool ocarinaSwaps;
  };
  static const std::array<GameVerbs, 2> kGames;

  std::shared_ptr<PadState> state_;
  MenuPad menu_;
  MenuPad padMenu_;
  // What went down since the last readHost.
  std::bitset<SDL_SCANCODE_COUNT> keysDown_;
  std::bitset<SDL_GAMEPAD_BUTTON_COUNT> buttonsDown_;
  // Menu presses held back a read, so the menus see the release before them.
  MenuPad menuPending_;
  MenuPad padMenuPending_;
  // A pad with the buttons that were held as it came, or as the pause menus' table came or went:
  // they are not presses until they are let go.
  struct HostPad {
    SDL_Gamepad *pad = nullptr;
    std::bitset<SDL_GAMEPAD_BUTTON_COUNT> heldSince;

    [[nodiscard]] bool holds(SDL_GamepadButton button) const;
  };
  std::vector<HostPad> pads_;
  bool testPads_;
  const GameVerbs *game_ = nullptr;
  PadMode mode_ = PadMode::ByName;
  bool ocarinaUp_ = false;
  // How long pressBack holds B, in milliseconds: three of the game's 30 Hz updates.
  static constexpr uint64_t kBackPress = 100;
  uint64_t backUntil_ = 0;
  bool typing_ = false;
  bool withheld_ = false;
  bool assigns_ = false;
  bool songsHeld_ = false;
  uint16_t slots_ = 0;
  bool chord_ = false;
  HostDevice lastDevice_ = HostDevice::Pad;
  ButtonIcons icons_;
  // The buttons of the pad last pressed.
  PadArt padArt_ = PadArt::Xbox;
  TouchHeld touch_;
  bool gameHeld_ = false;
  double mouseScale_ = 1.0;
  InvertedLooks inverted_;
  GyroAim gyro_;
  bool itemAimed_ = false;
  bool itemLent_ = false;
  bool lookUp_ = false;
  bool itemInHand_ = false;
  bool leaveAsked_ = false;
  bool itemHolds_ = false;
  // Whether the item's slot is held for the player, and whether it is spent: thrown, and up until
  // the player lets go of it.
  bool holdsSlot_ = false;
  bool slotSpent_ = false;
  // What the right mouse button does from its press until it is let go.
  enum class RightMouse : uint8_t { Up, Shield, TakeAim, Leave };
  RightMouse rightMouse_ = RightMouse::Up;
  uint64_t rightSince_ = 0;
  // How long a press the app makes for the player holds its button, and the longest click of the
  // right button that leaves the aim up, in milliseconds.
  static constexpr uint64_t kOwnPress = 100;
  static constexpr uint64_t kClick = 250;
  uint64_t leaveUntil_ = 0;
  // Follows the right mouse button in play: whether it is the shield now, and whether it presses
  // the item's slot to aim.
  struct RightPress {
    bool shield = false;
    bool aim = false;
  };
  RightPress readRightMouse(bool held, bool targeting);
  // The keys held as the pause menus' table came or went, which press nothing until let go (the
  // pads' in HostPad): what opened, closed or assigned means something else on the other side.
  PadMode readMode_ = PadMode::ByName;
  std::bitset<SDL_SCANCODE_COUNT> staleKeys_;
  // The slot last pressed in play, none when the sword button was: what took out the item in hand.
  std::optional<size_t> aimedBy_;
  bool swordHeld_ = false;
  // Whether what fires an aimed item was held as the host was last read.
  bool firing_ = false;
};

} // namespace z3d::app
