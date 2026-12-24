// The app's SDL3 window as the core's EmuWindow: the native surface the Vulkan renderer presents
// to, the event pump the renderer runs once per emulated frame, and touch from the mouse. Between
// games the title picker draws on it and pumps it with pollMenu().
#pragma once

#include "display_loss.hpp"
#include "app_config.hpp"
#include "game_screens.hpp"
#include "window_mode.hpp"
#include "window_presence.hpp"

#include "core/frontend/emu_window.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_scancode.h>

#include <array>
#include <cstdint>
#include <iosfwd>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

struct SDL_Window;
union SDL_Event;

namespace z3d::app {

class PadInput;
struct Prompt;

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
// What asks for the menu: the picker from a game, the way out of a screen of the picker's.
inline constexpr SDL_Scancode kMenuKey = SDL_SCANCODE_F10;
inline constexpr SDL_GamepadButton kMenuButton = SDL_GAMEPAD_BUTTON_GUIDE;
// Holds the game and opens a bug report on it (bug_report_screen.hpp).
inline constexpr SDL_Scancode kReportKey = SDL_SCANCODE_B;
// Holds the game and opens its options over it (options_menu.hpp); the pad's View with the chord
// held is the game's instead (pad_input.hpp).
inline constexpr SDL_Scancode kSettingsKey = SDL_SCANCODE_ESCAPE;
inline constexpr SDL_GamepadButton kSettingsButton = SDL_GAMEPAD_BUTTON_BACK;
// Flips fullscreen, as Alt+Enter does.
inline constexpr SDL_Scancode kFullscreenKey = SDL_SCANCODE_F11;

class GameWindow final : public Frontend::EmuWindow {
public:
  // Hidden windows are never mapped; their size is the screenshot layout at the render scale.
  GameWindow(const AppConfig &config, PadInput &pad);
  ~GameWindow() override;
  GameWindow(const GameWindow &) = delete;
  GameWindow &operator=(const GameWindow &) = delete;
  GameWindow(GameWindow &&) = delete;
  GameWindow &operator=(GameWindow &&) = delete;

  // Called by the renderer at the end of every emulated frame; it pumps the events unless a menu
  // pumps them itself (pollMenu) while it runs a game.
  void PollEvents() override;
  // The compositor ended under the app: the window's loop is asked to close. From any thread.
  void OnDisplayLost() override;
  void setMenuPumps(bool menuPumps) {
    menuPumps_ = menuPumps;
  }
  // The picker's pump: no touch; left clicks come back in window pixels. `each` is also given
  // every event, for a screen that reads them itself.
  [[nodiscard]] std::vector<SDL_FPoint>
  pollMenu(const std::function<void(const SDL_Event &)> &each = {});
  // A game's title on the window and the window in its layout's shape (core_settings.hpp).
  void boot(const std::string &title);
  // The screens placed again for the core's layout setting, at the window's size, after it
  // changed under a running game (core_settings.hpp).
  void relayout();

  [[nodiscard]] WindowPresence &presence() {
    return presence_;
  }

  // The window's size in pixels.
  [[nodiscard]] std::pair<unsigned, unsigned> pixelSize() const;
  // What the game shows on the top screen from now on.
  void showScreen(const ScreenMode &mode);

  // A stylus held at a point of the 320x240 touch screen, wherever the layout draws it, or lifted.
  void touchScreen(std::optional<TouchPoint> at);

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
  // kMenuKey or kMenuButton since the last call.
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

private:
  void pump(bool inGame, const std::function<void(const SDL_Event &)> &each);
  void setAway(bool away);
  void fitToDisplay();
  void updateLayout();
  // The pointer pressed, dragged or let go: the stylus through the screen's touch rectangle.
  void touch(SDL_FPoint at, bool pressed);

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
  bool menuPumps_ = false;
  bool closeRequested_ = false;
  bool menuRequested_ = false;
  bool reportRequested_ = false;
  bool settingsRequested_ = false;
  bool settingsByKey_ = false;
  std::optional<ModKey> modKey_;
  bool touching_ = false;
  bool mouseCaptured_ = false;
  SDL_FPoint mouseMotion_{};
  ScreenMode screen_ = kCentredTouch;
  std::vector<SDL_FPoint> clicks_;
};

} // namespace z3d::app
