#include "game_window.hpp"

#include "pad_input.hpp"
#include "run_mark.hpp"
#include "game_screens.hpp"

#include "common/settings.h"
#include "core/3ds.h"
#include "core/frontend/framebuffer_layout.h"

#include <lucent/log.h>
#include <self_update/self_update.h>

#include <SDL3/SDL.h>
#ifdef SDL_PLATFORM_ANDROID
#include <android/native_window.h>
#endif

#include <algorithm>
#include <cmath>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

std::runtime_error sdlError(const char *what) {
  return std::runtime_error(std::string(what) + ": " + SDL_GetError());
}

// The first window takes this much of the display, in the frame's shape.
constexpr float kDisplayShare = 0.85F;
// How far a menu's pointer goes, in window points, before the prompts are the keyboard's: a nudged
// table is no move.
constexpr float kPointerMoved = 16.0F;
// The app works once its events were read this many times.
constexpr uint32_t kWorkingPumps = 60;
// The mouse among the fingers, whose own numbers start at 1.
constexpr SDL_FingerID kPointer = 0;

// `metalView` receives the view a macOS window's layer lives in, for the window to free.
Frontend::EmuWindow::WindowSystemInfo nativeSurface(SDL_Window *window, SDL_MetalView &metalView) {
  Frontend::EmuWindow::WindowSystemInfo info;
  const SDL_PropertiesID props = SDL_GetWindowProperties(window);
  const std::string_view driver = SDL_GetCurrentVideoDriver();
  if (driver == "wayland") {
    info.type = Frontend::WindowSystemType::Wayland;
    info.display_connection =
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
    info.render_surface =
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
  } else if (driver == "x11") {
    info.type = Frontend::WindowSystemType::X11;
    info.display_connection =
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
    // The core takes an X11 window id in its surface pointer.
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    info.render_surface = reinterpret_cast<void *>(
        static_cast<uintptr_t>(SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)));
  } else if (driver == "cocoa") {
    // MoltenVK draws to a CAMetalLayer, which needs no display connection.
    info.type = Frontend::WindowSystemType::MacOS;
    metalView = SDL_Metal_CreateView(window);
    if (metalView == nullptr) {
      throw sdlError("SDL_Metal_CreateView");
    }
    info.render_surface = SDL_Metal_GetLayer(metalView);
  } else if (driver == "windows") {
    // A Win32 surface takes the window's HWND alone.
    info.type = Frontend::WindowSystemType::Windows;
    info.render_surface =
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
  } else if (driver == "android") {
#ifdef SDL_PLATFORM_ANDROID
    // The activity's ANativeWindow alone, which another replaces when the app comes back. Its
    // thread lets go of it at any time, under the properties' lock: this holds one of its own.
    info.type = Frontend::WindowSystemType::Android;
    SDL_LockProperties(props);
    info.render_surface =
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr);
    if (info.render_surface != nullptr) {
      ANativeWindow_acquire(static_cast<ANativeWindow *>(info.render_surface));
    }
    SDL_UnlockProperties(props);
#endif
  } else {
    throw std::runtime_error("no Vulkan surface for SDL video driver " + std::string(driver));
  }
  const bool needsDisplay = info.type == Frontend::WindowSystemType::Wayland ||
                            info.type == Frontend::WindowSystemType::X11;
  // Android's may be between two; whoever takes it sees to that.
  const bool needsSurface = info.type != Frontend::WindowSystemType::Android;
  if ((needsDisplay && info.display_connection == nullptr) ||
      (needsSurface && info.render_surface == nullptr)) {
    throw std::runtime_error("SDL window has no native surface");
  }
  info.render_surface_scale = SDL_GetWindowPixelDensity(window);
  return info;
}

#ifdef SDL_PLATFORM_ANDROID
// Only Android's window is ever without one.
bool hasSurface(SDL_Window *window) {
  return SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr) != nullptr;
}
#endif

} // namespace

GameWindow::GameWindow(const AppConfig &config, PadInput &pad)
    : pad_(pad), hidden_(config.hidden),
      mode_(hidden_ ? std::filesystem::path() : config.userDir / "window.json", config.bigPicture) {
  SDL_SetHint(SDL_HINT_APP_ID, config.appId.c_str());
  // A touch is a touch alone, and a mouse never one.
  SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
  SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
  // Android's Back is a key the app answers (kBackKey), not the end of the activity.
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
    throw sdlError("SDL_Init");
  }
  const Layout::FramebufferLayout shape =
      Layout::FrameLayoutFromResolutionScale(hidden_ ? config.resolution : 1);
  // A hidden window's pixels are the frame's, whatever the display's scale.
  SDL_WindowFlags flags = SDL_WINDOW_VULKAN;
  flags |= hidden_ ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
  const FrameSize size =
      hidden_ && config.window.width != 0 ? config.window : FrameSize{shape.width, shape.height};
  window_ = SDL_CreateWindow(config.title.c_str(), static_cast<int>(size.width),
                             static_cast<int>(size.height), flags);
  if (window_ == nullptr) {
    SDL_Quit();
    throw sdlError("SDL_CreateWindow");
  }
  if (!hidden_) {
    fitToDisplay();
    SDL_SetWindowFullscreen(window_, mode_.fullscreen());
  }
  SDL_AddEventWatch(&GameWindow::lifecycle, this);
  awaitSurface();
  takeSurface();
#ifdef SDL_PLATFORM_ANDROID
  // Until a pad or a key is pressed.
  pad_.setDevice(HostDevice::Touch);
#else
  // A hidden window has no player: the tools say whose prompts they want.
  pad_.setDevice(hidden_ || SDL_HasGamepad() ? HostDevice::Pad : HostDevice::Keyboard);
#endif
  displayLoss_.watch(window_info.type == Frontend::WindowSystemType::Wayland
                         ? window_info.display_connection
                         : nullptr);
  updateLayout();
}

GameWindow::~GameWindow() {
  SDL_RemoveEventWatch(&GameWindow::lifecycle, this);
  dropSurface();
  if (metalView_ != nullptr) {
    SDL_Metal_DestroyView(metalView_);
  }
  SDL_DestroyWindow(window_);
  SDL_Quit();
}

void GameWindow::pumpGame() {
  if (!menuPumps_) {
    pump(true, listener_);
  }
}

void GameWindow::OnDisplayLost() {
  lucent::warn("z3d", "the display is gone, closing");
  SDL_Event quit{};
  quit.type = SDL_EVENT_QUIT;
  SDL_PushEvent(&quit);
}

std::vector<SDL_FPoint> GameWindow::pollMenu(const std::function<void(const SDL_Event &)> &each) {
  // Outside play the mouse is the menus' pointer; MouseAim takes it again in play.
  captureMouse(false);
  touch_.release();
  clicks_.clear();
  pump(false, each);
  tapTargets_.clear();
  return std::exchange(clicks_, {});
}

std::pair<unsigned, unsigned> GameWindow::pixelSize() const {
  int width = 0;
  int height = 0;
  SDL_GetWindowSizeInPixels(window_, &width, &height);
  return {static_cast<unsigned>(std::max(width, 1)), static_cast<unsigned>(std::max(height, 1))};
}

SDL_FRect GameWindow::safeArea() const {
  const auto [width, height] = pixelSize();
  SDL_Rect safe{};
  if (hidden_ || !SDL_GetWindowSafeArea(window_, &safe) || safe.w <= 0 || safe.h <= 0) {
    return {0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
  }
  const float density = SDL_GetWindowPixelDensity(window_);
  return {static_cast<float>(safe.x) * density, static_cast<float>(safe.y) * density,
          static_cast<float>(safe.w) * density, static_cast<float>(safe.h) * density};
}

float GameWindow::point() const {
  const float scale = SDL_GetWindowDisplayScale(window_);
#ifdef SDL_PLATFORM_ANDROID
  return scale > 0.0F ? scale : 1.0F;
#else
  // A desktop's scale says how large its user wants things, not how large its pixels are, and a
  // handheld's is often 1: the window counts as at most kTallest points tall.
  constexpr float kTallest = 540.0F;
  const auto [width, height] = pixelSize();
  return std::max(scale, static_cast<float>(std::min(width, height)) / kTallest);
#endif
}

SDL_FPoint GameWindow::pixels(float x, float y) const {
  const float density = SDL_GetWindowPixelDensity(window_);
  return {x * density, y * density};
}

void GameWindow::showScreen(const ScreenMode &mode) {
  screen_ = mode;
  updateLayout();
}

void GameWindow::showView(const ViewSize &view) {
  view_ = view;
  updateLayout();
}

void GameWindow::boot(const std::string &title) {
  SDL_SetWindowTitle(window_, title.c_str());
  if (!hidden_) {
    fitToDisplay();
  }
  relayout();
}

void GameWindow::relayout() {
  screen_ = kCentredTouch;
  updateLayout();
}

Prompt GameWindow::menuPrompt() {
  Prompt prompt;
  prompt.key = kMenuKey;
  return prompt;
}

void GameWindow::listKeys(std::ostream &out) {
  out << "window\tmenu\t" << SDL_GetScancodeName(kMenuKey) << '\n';
  out << "window\tfullscreen\t" << SDL_GetScancodeName(kFullscreenKey) << '\n';
  out << "window\treport\t" << SDL_GetScancodeName(kReportKey) << '\n';
  out << "window\tsettings\t" << SDL_GetScancodeName(kSettingsKey) << '\n';
  out << "window\tfast_forward\t" << SDL_GetScancodeName(kFastKey) << '\n';
  for (const ModKeyBinding &binding : kModKeys) {
    out << "window\t" << binding.name << '\t' << SDL_GetScancodeName(binding.key) << '\n';
  }
}

void GameWindow::setAway(bool away) {
  lucent::info("z3d", "window {}", away ? "away" : "back");
  away_ = away;
  RunMark::front(!away);
  if (!away) {
    takeSurface();
  }
  if (away) {
    presence_.tell(SurfaceChange::Away);
    presence_.tell(SurfaceChange::Left);
  } else {
    presence_.tell(SurfaceChange::Back);
  }
}

bool GameWindow::lifecycle(void *self, SDL_Event *event) {
  auto &window = *static_cast<GameWindow *>(self);
  if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND) {
    window.setAway(true);
  } else if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
    window.setAway(false);
  }
  return true;
}

void GameWindow::takeSurface() {
  const WindowSystemInfo taken = nativeSurface(window_, metalView_);
  if (taken.render_surface == nullptr) {
    // Gone again already: the app is told so next, and keeps the dead one until it has another.
    return;
  }
  // The one it had was held until here, so the new one never has its address.
  dropSurface();
  window_info = taken;
}

void GameWindow::dropSurface() {
#ifdef SDL_PLATFORM_ANDROID
  if (window_info.type == Frontend::WindowSystemType::Android &&
      window_info.render_surface != nullptr) {
    ANativeWindow_release(static_cast<ANativeWindow *>(window_info.render_surface));
  }
#endif
  window_info.render_surface = nullptr;
}

void GameWindow::awaitSurface() {
#ifdef SDL_PLATFORM_ANDROID
  constexpr Uint32 kStepMs = 10;
  // The pump waits while the app is away, and takes the new surface as it comes back.
  SDL_PumpEvents();
  while ((away_ || !hasSurface(window_)) && !SDL_HasEvent(SDL_EVENT_QUIT)) {
    SDL_Delay(kStepMs);
    SDL_PumpEvents();
  }
#endif
}

void GameWindow::pump(bool inGame, const std::function<void(const SDL_Event &)> &each) {
  if (pumps_ < kWorkingPumps) {
    ++pumps_;
    if (pumps_ == kWorkingPumps) {
      // A new version that comes this far is kept (app_update.hpp).
      self_update::confirm_started();
    }
  }
  // The keys are a listener's to type with.
  const bool typing = inGame && listener_ != nullptr;
  SDL_Event event;
  // SDL gives the app one more turn before it waits for its return: nothing is drawn in it.
  while (SDL_PollEvent(&event) || (away_ && !closeRequested_ && SDL_WaitEvent(&event))) {
    if (each) {
      each(event);
    }
    switch (event.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      closeRequested_ = true;
      break;
    case SDL_EVENT_RENDER_DEVICE_RESET:
      presence_.tell(SurfaceChange::RendererRemade);
      break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
      updateLayout();
      break;
    case SDL_EVENT_KEY_DOWN:
      if (event.key.repeat) {
        break;
      }
      pad_.wentDown(event.key.scancode);
      if (event.key.scancode == kFullscreenKey ||
          (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT) != 0)) {
        setFullscreen(!mode_.fullscreen());
      } else if (event.key.scancode == kMenuKey) {
        menuRequested_ = true;
      } else if (event.key.scancode == kReportKey && inGame && !typing) {
        reportRequested_ = true;
      } else if (event.key.scancode == kFastKey && inGame && !typing) {
        fastRequested_ = true;
      } else if (event.key.scancode == kSettingsKey || event.key.scancode == kBackKey) {
        settingsRequested_ = !typing;
        settingsByKey_ = true;
      } else if (const auto *mod =
                     std::ranges::find(kModKeys, event.key.scancode, &ModKeyBinding::key);
                 mod != kModKeys.end()) {
        modKey_ = mod->does;
      }
      break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: {
      pad_.wentDown(event.gbutton.which, static_cast<SDL_GamepadButton>(event.gbutton.button));
      pointerWay_ = 0.0F;
      const bool chord =
          SDL_GetGamepadButton(SDL_GetGamepadFromID(event.gbutton.which), PadInput::kChord);
      if (event.gbutton.button == kSettingsButton && !chord) {
        settingsRequested_ = true;
        settingsByKey_ = false;
      } else if (event.gbutton.button == kFastButton && chord && inGame) {
        fastRequested_ = true;
      }
      break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      if (event.button.which != SDL_TOUCH_MOUSEID) {
        pad_.setDevice(HostDevice::Keyboard);
      }
      if (event.button.button == SDL_BUTTON_LEFT && !mouseCaptured_) {
        if (inGame && pointerPresses_) {
          pointerDown_ = true;
          touch_.began(kPointer, pixels(event.button.x, event.button.y));
        } else if (inGame) {
          touchingByFinger_ = false;
          stylus(pixels(event.button.x, event.button.y));
        } else {
          clicked(pixels(event.button.x, event.button.y));
        }
      }
      break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
      if (event.button.button == SDL_BUTTON_LEFT && std::exchange(pointerDown_, false)) {
        touch_.ended(kPointer, pixels(event.button.x, event.button.y));
      } else if (event.button.button == SDL_BUTTON_LEFT && touching_) {
        stylus(std::nullopt);
      }
      break;
    case SDL_EVENT_MOUSE_MOTION:
      if (mouseCaptured_) {
        mouseMotion_.x += event.motion.xrel;
        mouseMotion_.y += event.motion.yrel;
        break;
      }
      if (pointerDown_) {
        touch_.moved(kPointer, pixels(event.motion.x, event.motion.y));
      } else if (touching_ && !touchingByFinger_) {
        stylus(pixels(event.motion.x, event.motion.y));
      }
      if (event.motion.which != SDL_TOUCH_MOUSEID) {
        // A menu's pointer: the prompts become the keyboard's once it is really moved.
        pointerWay_ += std::abs(event.motion.xrel) + std::abs(event.motion.yrel);
        if (pointerWay_ >= kPointerMoved) {
          pointerWay_ = 0.0F;
          pad_.setDevice(HostDevice::Keyboard);
        }
      }
      break;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
      finger(event.tfinger, inGame, each);
      break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
      liftFingers();
      break;
    default:
      pad_.handle(event);
      break;
    }
  }
  if (!hidden_) {
    pad_.setTouch(touch_.held());
    pad_.readHost();
  }
  if (pad_.lastDevice() != HostDevice::Touch && !pointerPresses_) {
    // A key or a pad took over: its hands are not on the screen.
    touch_.release();
    pad_.setTouch({});
  }
  fastRequested_ = touch_.takeFast() || fastRequested_;
  if (touch_.takeOptions()) {
    settingsRequested_ = true;
    settingsByKey_ = false;
  }
  if (inGame) {
    if (const std::optional<SDL_FPoint> at = touch_.stylus()) {
      touchingByFinger_ = true;
      stylus(at);
    } else if (touchingByFinger_) {
      touchingByFinger_ = false;
      stylus(std::nullopt);
    }
  }
}

void GameWindow::liftFingers() {
  touch_.release();
  menuFinger_.reset();
  pointerDown_ = false;
}

void GameWindow::finger(const SDL_TouchFingerEvent &event, bool inGame,
                        const std::function<void(const SDL_Event &)> &each) {
  const auto [width, height] = pixelSize();
  const SDL_FPoint at{event.x * static_cast<float>(width), event.y * static_cast<float>(height)};
  if (event.type == SDL_EVENT_FINGER_DOWN) {
    pad_.setDevice(HostDevice::Touch);
  }
  if (!inGame) {
    if (each) {
      fingerAsMouse(event, each);
    }
    menuFinger(event, at);
    return;
  }
  menuFinger_.reset();
  if (event.type == SDL_EVENT_FINGER_DOWN) {
    touch_.began(event.fingerID, at);
  } else if (event.type == SDL_EVENT_FINGER_MOTION) {
    touch_.moved(event.fingerID, at);
  } else {
    touch_.ended(event.fingerID, at);
  }
}

void GameWindow::menuFinger(const SDL_TouchFingerEvent &event, SDL_FPoint at) {
  // Further than this from where it came down, in points, a finger drags.
  constexpr float kTapSlop = 12.0F;
  if (event.type == SDL_EVENT_FINGER_DOWN) {
    if (!menuFinger_) {
      menuFinger_ = {event.fingerID, at, at, false};
    }
    return;
  }
  if (!menuFinger_ || menuFinger_->id != event.fingerID) {
    return;
  }
  MenuFinger &down = *menuFinger_;
  down.strayed =
      down.strayed || std::hypot(at.x - down.origin.x, at.y - down.origin.y) > kTapSlop * point();
  if (down.strayed) {
    menuDrag_ += at.y - down.at.y;
  }
  down.at = at;
  if (event.type == SDL_EVENT_FINGER_MOTION) {
    return;
  }
  const bool tapped = event.type == SDL_EVENT_FINGER_UP && !down.strayed;
  const SDL_FPoint origin = down.origin;
  menuFinger_.reset();
  if (tapped) {
    clicked(origin);
  }
}

void GameWindow::fingerAsMouse(const SDL_TouchFingerEvent &event,
                               const std::function<void(const SDL_Event &)> &each) const {
  if (event.type != SDL_EVENT_FINGER_DOWN && (!menuFinger_ || menuFinger_->id != event.fingerID)) {
    return;
  }
  if (event.type == SDL_EVENT_FINGER_DOWN && menuFinger_) {
    return;
  }
  int width = 0;
  int height = 0;
  SDL_GetWindowSize(window_, &width, &height);
  SDL_Event mouse{};
  mouse.type = SDL_EVENT_MOUSE_MOTION;
  mouse.motion.timestamp = event.timestamp;
  mouse.motion.windowID = event.windowID;
  mouse.motion.which = SDL_TOUCH_MOUSEID;
  mouse.motion.x = event.x * static_cast<float>(width);
  mouse.motion.y = event.y * static_cast<float>(height);
  each(mouse);
  if (event.type == SDL_EVENT_FINGER_MOTION) {
    return;
  }
  const bool down = event.type == SDL_EVENT_FINGER_DOWN;
  SDL_Event button{};
  button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
  button.button.timestamp = event.timestamp;
  button.button.windowID = event.windowID;
  button.button.which = SDL_TOUCH_MOUSEID;
  button.button.button = SDL_BUTTON_LEFT;
  button.button.down = down;
  button.button.clicks = 1;
  button.button.x = mouse.motion.x;
  button.button.y = mouse.motion.y;
  each(button);
}

void GameWindow::clicked(SDL_FPoint at) {
  const auto target = std::ranges::find_if(tapTargets_, [&at](const TapTarget &each) {
    return SDL_PointInRectFloat(&at, &each.box);
  });
  if (target == tapTargets_.end()) {
    clicks_.push_back(at);
  } else if (target->presses.key == kMenuKey) {
    menuRequested_ = true;
  } else if (target->presses.pad) {
    pad_.tapped(*target->presses.pad);
  } else if (target->presses.key == kSettingsKey) {
    settingsRequested_ = true;
    settingsByKey_ = true;
  } else if (target->presses.key) {
    pad_.wentDown(*target->presses.key);
  }
}

void GameWindow::setFullscreen(bool fullscreen) {
  mode_.setFullscreen(fullscreen);
  if (!hidden_ && !SDL_SetWindowFullscreen(window_, fullscreen)) {
    lucent::warn("z3d", "fullscreen: {}", SDL_GetError());
  }
  lucent::info("z3d", "fullscreen {}", fullscreen ? "on" : "off");
}

void GameWindow::fitToDisplay() {
  const Layout::FramebufferLayout shape = Layout::FrameLayoutFromResolutionScale(1);
  SDL_Rect usable{};
  if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window_), &usable)) {
    return;
  }
  const float scale =
      std::min(static_cast<float>(usable.w) * kDisplayShare / static_cast<float>(shape.width),
               static_cast<float>(usable.h) * kDisplayShare / static_cast<float>(shape.height));
  SDL_SetWindowSize(window_, static_cast<int>(static_cast<float>(shape.width) * scale),
                    static_cast<int>(static_cast<float>(shape.height) * scale));
  SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

void GameWindow::updateLayout() {
  int width = 0;
  int height = 0;
  SDL_GetWindowSizeInPixels(window_, &width, &height);
  placeScreens(
      {{static_cast<unsigned>(std::max(width, 1)), static_cast<unsigned>(std::max(height, 1))},
       view_},
      screen_);
  UpdateCurrentFramebufferLayout(static_cast<unsigned>(std::max(width, 1)),
                                 static_cast<unsigned>(std::max(height, 1)));
}

void GameWindow::touchScreen(std::optional<SDL_FPoint> at) {
  if (!at) {
    TouchReleased();
    touching_ = false;
    return;
  }
  pressedAt_ = *at;
  const TouchPoint point = nearestTouch(*at);
  const auto &screen = GetFramebufferLayout().bottom_screen;
  // The middle of the touched pixel.
  const auto px = screen.left + (static_cast<unsigned>(point.x) * 2 + 1) * screen.GetWidth() /
                                    (Core::kScreenBottomWidth * 2);
  const auto py = screen.top + (static_cast<unsigned>(point.y) * 2 + 1) * screen.GetHeight() /
                                   (Core::kScreenBottomHeight * 2);
  if (touching_) {
    TouchMoved(px, py);
  } else {
    touching_ = TouchPressed(px, py);
  }
}

void GameWindow::captureMouse(bool captured) {
  if (hidden_ || captured == mouseCaptured_) {
    return;
  }
  if (!SDL_SetWindowRelativeMouseMode(window_, captured)) {
    lucent::warn("z3d", "mouse capture: {}", SDL_GetError());
    return;
  }
  mouseCaptured_ = captured;
  lucent::info("z3d", "mouse {}", captured ? "captured" : "released");
  mouseMotion_ = {};
  if (captured) {
    touchScreen(std::nullopt);
  }
}

void GameWindow::stylus(std::optional<SDL_FPoint> at) {
  if (!at) {
    touchScreen(std::nullopt);
    return;
  }
  const auto [width, height] = pixelSize();
  const std::optional<SDL_FPoint> point = screenTouch({{width, height}, view_}, screen_, *at);
  if (point || touching_) {
    touchScreen(point);
  }
}

} // namespace z3d::app
