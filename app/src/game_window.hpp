// The app's SDL3 window as the core's EmuWindow: the native surface the Vulkan renderer presents
// to, the event pump the renderer runs once per emulated frame, and the stylus from the mouse or a
// finger. Between games the title picker draws on it and pumps it with pollMenu(). A finger is
// never also a mouse: SDL makes no mouse events of touches, the window reads them itself.
#pragma once

#include "display_loss.hpp"
#include "app_config.hpp"
#include "game_screens.hpp"
#include "pad_input.hpp"
#include "touch_controls.hpp"
#include "window_mode.hpp"
#include "window_presence.hpp"

#include "core/frontend/emu_window.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_touch.h>

#include <array>
#include <cstdint>
#include <iosfwd>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

struct SDL_Window;
struct SDL_TouchFingerEvent;
union SDL_Event;

namespace z3d::app {

// Keys the player's loop acts on while a game runs (mod_swap.hpp): F5 reads the patch again from
// disk, F6 takes it out or puts it back, F7 turns the texture pack off or on.
enum class ModKey : uint8_t { ReloadPatch, TogglePatch, ToggleTextures };

struct ModKeyBinding {
  SDL_Scancode key;
  ModKey does;
  // Its name in listKeys.
  const char *name;
};
inline constexpr std::array kModKeys{
    ModKeyBinding{SDL_SCANCODE_F5, ModKey::ReloadPatch, "reload_patch"},
    ModKeyBinding{SDL_SCANCODE_F6, ModKey::TogglePatch, "toggle_patch"},
    ModKeyBinding{SDL_SCANCODE_F7, ModKey::ToggleTextures, "toggle_textures"},
};
// What asks for the menu: the picker from a game, the way out of a screen of the picker's. A pad
// has it in the options (options_menu.hpp): its guide button is Steam's, openSU's and the system's.
inline constexpr SDL_Scancode kMenuKey = SDL_SCANCODE_F10;
// Holds the game and opens a bug report on it (bug_report_screen.hpp).
inline constexpr SDL_Scancode kReportKey = SDL_SCANCODE_B;
// Holds the game and opens its options over it (options_menu.hpp); the pad's View with the chord
// held is the game's instead (pad_input.hpp).
inline constexpr SDL_Scancode kSettingsKey = SDL_SCANCODE_ESCAPE;
inline constexpr SDL_GamepadButton kSettingsButton = SDL_GAMEPAD_BUTTON_BACK;
// Android's Back, which does as kSettingsKey.
inline constexpr SDL_Scancode kBackKey = SDL_SCANCODE_AC_BACK;
// Fast-forward on and off (fast_forward.hpp): a key, and the pad's button with the chord held.
inline constexpr SDL_Scancode kFastKey = SDL_SCANCODE_T;
inline constexpr SDL_GamepadButton kFastButton = SDL_GAMEPAD_BUTTON_LEFT_STICK;
// Flips fullscreen, as Alt+Enter does.
inline constexpr SDL_Scancode kFullscreenKey = SDL_SCANCODE_F11;

// A place on a menu that stands for a host input: a click or a tap there presses it.
struct TapTarget {
  SDL_FRect box;
  Prompt presses;
};

class GameWindow final : public Frontend::EmuWindow {
public:
  // Hidden windows are never mapped; their size is the screenshot layout at the render scale.
  GameWindow(const AppConfig &config, PadInput &pad);
  ~GameWindow() override;
  GameWindow(const GameWindow &) = delete;
  GameWindow &operator=(const GameWindow &) = delete;
  GameWindow(GameWindow &&) = delete;
  GameWindow &operator=(GameWindow &&) = delete;

  // Called by the renderer at the end of every emulated frame, in the middle of the core's step.
  void PollEvents() override {
    ++frames_;
  }
  // The events of a game in play, after the step that ended a frame: an app that is left then takes
  // the game's state between two steps. Nothing while a menu pumps them itself (pollMenu).
  void pumpGame();
  // The compositor ended under the app: the window's loop is asked to close. From any thread.
  void OnDisplayLost() override;
  void setMenuPumps(bool menuPumps) {
    menuPumps_ = menuPumps;
  }
  // The picker's pump: no stylus; left clicks and taps come back in window pixels, but for those on
  // a tap target, which press its input. `each` is also given every event, for a screen that reads
  // them itself, and a finger's as a mouse's.
  [[nodiscard]] std::vector<SDL_FPoint>
  pollMenu(const std::function<void(const SDL_Event &)> &each = {});
  // The tap targets of the frame just shown, for the next pollMenu alone.
  void setTapTargets(std::vector<TapTarget> targets) {
    tapTargets_ = std::move(targets);
  }
  // How far a finger was dragged down a menu since the last call, in window pixels.
  [[nodiscard]] float takeMenuDrag() {
    return std::exchange(menuDrag_, 0.0F);
  }
  // Gives a running game's events to `each` too, which types with the keyboard: the letters and
  // Escape ask the window for nothing meanwhile. Empty ends it.
  void listen(std::function<void(const SDL_Event &)> each) {
    listener_ = std::move(each);
  }
  // A game's title on the window and the window in its layout's shape (core_settings.hpp).
  void boot(const std::string &title);
  // The screens placed again for the core's layout setting, at the window's size, after it
  // changed under a running game (core_settings.hpp).
  void relayout();

  [[nodiscard]] WindowPresence &presence() {
    return presence_;
  }
  // Returns once the window has a surface: before a renderer is made on it. Without one only when
  // the app is ending.
  void awaitSurface();

  // The window's size in pixels.
  [[nodiscard]] std::pair<unsigned, unsigned> pixelSize() const;
  // The part of the window no cutout or system bar covers, in pixels.
  [[nodiscard]] SDL_FRect safeArea() const;
  // A density-independent point (a 160th of an inch) in pixels, which sizes what fingers press.
  [[nodiscard]] float point() const;
  // The fingers in a game.
  [[nodiscard]] TouchControls &touch() {
    return touch_;
  }
  // The left mouse button presses what fingers do: the app's own screen is up over the game.
  void setPointerPresses(bool presses) {
    pointerPresses_ = presses;
  }
  // What the game shows on the top screen from now on.
  void showScreen(const ScreenMode &mode);
  // How much of the plane around the top screen the game's picture shows from now on.
  void showView(const ViewSize &view);
  [[nodiscard]] const ViewSize &view() const {
    return view_;
  }

  // A stylus held at a point of the 320x240 touch screen, wherever the layout draws it, or lifted.
  // A point past its edges is held at the edge, and pressedAt has it whole.
  void touchScreen(std::optional<SDL_FPoint> at);
  // Where the stylus was last held, in the touch screen's pixels, on it or past its edges.
  [[nodiscard]] const SDL_FPoint &pressedAt() const {
    return pressedAt_;
  }

  // Captured, the mouse is hidden and held in the window, the stylus is lifted and its motion
  // is counted for takeMouseMotion (mouse_aim.hpp); released, it is the stylus again. A hidden
  // window has no mouse.
  void captureMouse(bool captured);
  // Mouse counts since the last call while captured, x right and y down.
  [[nodiscard]] SDL_FPoint takeMouseMotion() {
    return std::exchange(mouseMotion_, {});
  }

  // Saved for the next start; F11 or Alt+Enter flips it too. A hidden window stays unmapped.
  [[nodiscard]] bool fullscreen() const {
    return mode_.fullscreen();
  }
  void setFullscreen(bool fullscreen);

  [[nodiscard]] SDL_Window *sdlWindow() const {
    return window_;
  }
  // The window's own keys as PadInput::listKeys lists the pad's, in the table "window".
  static void listKeys(std::ostream &out);
  // What asks for the menu, for a hint.
  [[nodiscard]] static Prompt menuPrompt();
  // kMenuKey since the last call.
  [[nodiscard]] bool takeMenuRequest() {
    return std::exchange(menuRequested_, false);
  }

  // kReportKey since the last call.
  [[nodiscard]] bool takeReportRequest() {
    return std::exchange(reportRequested_, false);
  }

  // kSettingsKey or kSettingsButton since the last call: a game's options, or back out of them.
  [[nodiscard]] bool takeSettingsRequest() {
    return std::exchange(settingsRequested_, false);
  }

  // kFastKey, kFastButton or its touch button since the last call.
  [[nodiscard]] bool takeFastRequest() {
    return std::exchange(fastRequested_, false);
  }

  // Whether kSettingsKey, not the pad's button, made the last settings request.
  [[nodiscard]] bool settingsByKey() const {
    return settingsByKey_;
  }

  // The mod key pressed since the last call, if any.
  [[nodiscard]] std::optional<ModKey> takeModKey() {
    return std::exchange(modKey_, std::nullopt);
  }

  [[nodiscard]] uint64_t framesShown() const {
    return frames_;
  }
  [[nodiscard]] bool closeRequested() const {
    return closeRequested_;
  }
  // Whether the app is in the background.
  [[nodiscard]] bool away() const {
    return away_;
  }
  // As if the player had closed the window.
  void close() {
    closeRequested_ = true;
  }

private:
  void pump(bool inGame, const std::function<void(const SDL_Event &)> &each);
  // SDL tells of the app leaving and coming back to an event watch alone, never in the queue, on
  // the thread that pumps and before it waits.
  static bool lifecycle(void *self, SDL_Event *event);
  void setAway(bool away);
  void takeSurface();
  void dropSurface();
  // Their going up is not told once the window is left.
  void liftFingers();
  void fitToDisplay();
  void updateLayout();
  // The pointer pressed, dragged or let go, in window pixels: the stylus through the screen's
  // touch rectangle.
  void stylus(std::optional<SDL_FPoint> at);
  void finger(const SDL_TouchFingerEvent &event, bool inGame,
              const std::function<void(const SDL_Event &)> &each);
  void menuFinger(const SDL_TouchFingerEvent &event, SDL_FPoint at);
  // A finger's event as the left mouse button's, for a screen that reads the mouse.
  void fingerAsMouse(const SDL_TouchFingerEvent &event,
                     const std::function<void(const SDL_Event &)> &each) const;
  // A click or a tap on a menu.
  void clicked(SDL_FPoint at);
  [[nodiscard]] SDL_FPoint pixels(float x, float y) const;

  PadInput &pad_;
  bool hidden_;
  WindowMode mode_;
  SDL_Window *window_ = nullptr;
  DisplayLoss displayLoss_;
  // macOS only: the view of the window's CAMetalLayer (SDL_MetalView).
  void *metalView_ = nullptr;
  uint64_t frames_ = 0;
  // Times the events were read: a loop that comes back to them shows its pictures.
  uint32_t pumps_ = 0;
  WindowPresence presence_;
  bool away_ = false;
  bool menuPumps_ = false;
  std::function<void(const SDL_Event &)> listener_;
  bool closeRequested_ = false;
  bool menuRequested_ = false;
  bool reportRequested_ = false;
  bool settingsRequested_ = false;
  bool settingsByKey_ = false;
  bool fastRequested_ = false;
  std::optional<ModKey> modKey_;
  bool touching_ = false;
  // Whether the stylus down is a finger's.
  bool touchingByFinger_ = false;
  TouchControls touch_;
  bool pointerPresses_ = false;
  // Whether the mouse holds one of them.
  bool pointerDown_ = false;
  // The finger on a menu: where it came down and was last, and whether it went further than a tap.
  struct MenuFinger {
    SDL_FingerID id;
    SDL_FPoint origin;
    SDL_FPoint at;
    bool strayed;
  };
  std::optional<MenuFinger> menuFinger_;
  float menuDrag_ = 0.0F;
  std::vector<TapTarget> tapTargets_;
  // How far a free pointer went since the pad was last pressed.
  float pointerWay_ = 0.0F;
  bool mouseCaptured_ = false;
  SDL_FPoint mouseMotion_{};
  ScreenMode screen_ = kCentredTouch;
  ViewSize view_;
  SDL_FPoint pressedAt_{};
  std::vector<SDL_FPoint> clicks_;
};

} // namespace z3d::app
