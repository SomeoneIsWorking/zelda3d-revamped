// What the game shows on the one screen the window has, the top screen: play under our HUD, or a
// touch screen's menu the game draws there (its patch), where the pointer is the stylus. The touch
// screen itself is never shown; it keeps a rectangle of the top screen for touches to land in.
#pragma once

#include "emulator.hpp"
#include "frame.hpp"

#include <SDL3/SDL_rect.h>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace lucent::json {
class Value;
}

namespace z3d::app {

class GameWindow;

// A pixel of the 320x240 touch screen.
struct TouchPoint {
  uint16_t x = 0;
  uint16_t y = 0;
};

// The top screen's own 400x240 pixels, whatever the window's size.
inline constexpr float kViewWidth = 400.0F;
inline constexpr float kViewHeight = 240.0F;

// The part of the plane around the top screen that a picture shows, in the top screen's pixels: its
// 400x240 lie in the middle, and a view wider or taller than them shows more at the sides or above
// and below (screen_view.hpp).
struct ViewSize {
  float width = kViewWidth;
  float height = kViewHeight;
  bool operator==(const ViewSize &) const = default;
};
// Past these a window has bars again.
inline constexpr float kWidestView = 1200.0F;
inline constexpr float kTallestView = 960.0F;

// The view of a window's own shape.
[[nodiscard]] ViewSize filling(FrameSize window);

// A view as large as its window holds it whole, in its middle.
struct ViewPlace {
  FrameSize window;
  ViewSize view;
};

struct ViewRect {
  float x = 0.0F;
  float y = 0.0F;
  float w = 0.0F;
  float h = 0.0F;
};

struct ScreenMode {
  // The part of the top screen the touch screen's 320x240 spans, where a touch screen's menu is
  // drawn; none takes no touches.
  std::optional<ViewRect> touch;
  // Play's view: our HUD (hud.hpp) is drawn over it.
  bool hud = false;
};

// A game without a table of its screens: the touch screen under the top screen's middle.
inline constexpr ScreenMode kCentredTouch{
    ViewRect{(kViewWidth - 320.0F) / 2.0F, 0.0F, 320.0F, kViewHeight}, false};

// [x, y, width, height] of a manifest; `where` names it in the refusal.
[[nodiscard]] ViewRect parseViewRect(const lucent::json::Value *value, const std::string &where);

// All of a view, in the top screen's pixels.
[[nodiscard]] ViewRect wholeView(const ViewSize &view);

// A rectangle of the top screen in the window's pixels.
[[nodiscard]] ViewRect viewWindowRect(const ViewPlace &place, const ViewRect &rect);

// The same for what belongs in the corner of the top screen nearest its middle: where the view goes
// on past that corner it lies as far from the view's own, or from `safe`, the part of the window no
// cutout covers.
[[nodiscard]] ViewRect cornerWindowRect(const ViewPlace &place, const SDL_FRect &safe,
                                        const ViewRect &rect);

// Writes the core's custom layout for a view in its window.
void placeScreens(const ViewPlace &place, const ScreenMode &mode);

// Where a window pixel is in the touch screen's pixels: inside the touch rectangle, or beside,
// above or below it in the view, past the screen's edges.
[[nodiscard]] std::optional<SDL_FPoint> screenTouch(const ViewPlace &place, const ScreenMode &mode,
                                                    SDL_FPoint point);
// The touch screen's pixel for such a place: the nearest, some pixels inside its edges. What a
// patch moves past the edge is still pressed there, and the games' own boxes begin some pixels in:
// 4 for BACK.
[[nodiscard]] TouchPoint nearestTouch(SDL_FPoint place);

class GameScreens {
public:
  // Follows the running game when `manifest` (z3d-options.json, "screens") names the game's
  // touch screens and a mode for each; without it the window keeps kCentredTouch.
  GameScreens(GameWindow &window, Emulator &emulator, const std::filesystem::path &manifest);

  // Whether play's view is up.
  [[nodiscard]] bool hudShown() const {
    return screens_ && mode_ && screens_->modes.at(*mode_).hud;
  }

private:
  struct ScreenPlacement {
    size_t mode = 0;
    // The mode while the game's HUD visibility hides this screen, if it has one.
    std::optional<size_t> hidden;
  };

  struct Screens {
    // Guest addresses of the pointer to the screen that is up and of the table of play's
    // screens, the mode for each of the table's entries and the one outside play.
    uint32_t active = 0;
    uint32_t table = 0;
    std::vector<ScreenMode> modes;
    std::vector<ScreenPlacement> placements;
    size_t outside = 0;
    // The game's 16-bit HUD visibility and its values that blank or dim a screen.
    uint32_t hud = 0;
    std::vector<uint16_t> hudHidden;
  };

  [[nodiscard]] size_t mode(const Screens &screens) const;
  [[nodiscard]] bool hudHidden(const Screens &screens) const;

  void update(const Screens &screens);

  GameWindow &window_;
  Emulator &emulator_;
  std::optional<Screens> screens_;
  std::optional<size_t> mode_;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
