// The fingers on the screen while a game runs. Lucent's router owns each contact: one that begins
// in a zone stays that zone's until it lifts, several at once. The HUD (hud.hpp) says once a
// frame which zones there are and draws them; what they hold goes into the pad (pad_input.hpp), the
// free side's drags turn the view (mouse_aim.hpp), and a menu's contact is the stylus
// (game_window.hpp). Fingers are in window pixels.
#pragma once

#include "pad_input.hpp"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_touch.h>
#include <lucent/touch.h>

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace z3d::app {

enum class TouchUse : uint8_t {
  // The circle pad, about the point the finger came down on; a tap confirms while text is up.
  Stick,
  // Turns the camera or the aim.
  Look,
  // The game's own touch screen.
  Stylus,
  // A verb of play, an item slot, a 3DS button by name (Settings::NativeButton).
  Verb,
  Slot,
  Button,
  // A row of a text's answers, given by a tap.
  Answer,
  // The app's options over the game.
  Options,
  // Fast-forward, on and off.
  FastForward,
  // One of the ocarina screen's own (ocarina_screen.hpp).
  Ocarina
};

struct TouchTarget {
  TouchUse use = TouchUse::Stylus;
  // The verb, slot or button.
  uint8_t which = 0;
  bool operator==(const TouchTarget &) const = default;
};

struct TouchZone {
  TouchTarget target;
  SDL_FRect box;
};

class TouchControls {
public:
  // From here on fingers land in the first of `zones` that holds them; a finger whose target is
  // in none of them any more is let go. `unit` is a density-independent point in pixels;
  // `confirms` makes a tap on the stick's side press A.
  void setZones(std::span<const TouchZone> zones, float unit, bool confirms);

  void began(SDL_FingerID finger, SDL_FPoint at);
  void moved(SDL_FingerID finger, SDL_FPoint at);
  void ended(SDL_FingerID finger, SDL_FPoint at);
  // Lets every finger and press go; one still down does nothing until it comes down again.
  void release();

  // What the fingers hold now, a short tap as long as the game needs to see it.
  [[nodiscard]] TouchHeld held() const;
  // Where the stylus is, if it is down.
  [[nodiscard]] std::optional<SDL_FPoint> stylus() const;
  // How far the free side was dragged since the last call, in points.
  [[nodiscard]] SDL_FPoint takeLook() {
    return std::exchange(look_, {});
  }
  // The answer tapped since the last call, 0 the first.
  [[nodiscard]] std::optional<uint8_t> takeAnswer() {
    return std::exchange(answer_, std::nullopt);
  }
  // What of the ocarina's screen was pressed since the last call.
  [[nodiscard]] std::optional<uint8_t> takeOcarina() {
    return std::exchange(ocarina_, std::nullopt);
  }
  // Whether the options' button was pressed since the last call.
  [[nodiscard]] bool takeOptions() {
    return std::exchange(options_, false);
  }
  // Whether fast-forward's was.
  [[nodiscard]] bool takeFast() {
    return std::exchange(fast_, false);
  }
  [[nodiscard]] bool pressed(TouchTarget target) const;
  // The stick's middle and the finger on it, for its drawing.
  struct Stick {
    SDL_FPoint middle;
    SDL_FPoint at;
  };
  [[nodiscard]] std::optional<Stick> stick() const;
  // When a finger last touched the screen, in SDL_GetTicks' milliseconds; none before one has.
  [[nodiscard]] std::optional<uint64_t> lastTouched() const {
    return touched_;
  }

  // The drawn stick's reach, in points from its middle; the push is full before it.
  static constexpr float kStickRadius = 52.0F;

private:
  struct Press {
    TouchTarget target;
    // While its finger is down.
    std::optional<int64_t> contact;
    SDL_FPoint origin;
    SDL_FPoint at;
    uint64_t since = 0;
    bool strayed = false;
  };

  void route(int64_t contact, SDL_FPoint at, lucent::touch::Phase phase);
  void apply(const lucent::touch::Event &event);
  [[nodiscard]] static bool counts(const Press &press, uint64_t now);

  lucent::touch::Router router_;
  std::vector<Press> presses_;
  SDL_FPoint look_{};
  bool options_ = false;
  bool fast_ = false;
  std::optional<uint8_t> answer_;
  std::optional<uint8_t> ocarina_;
  bool confirms_ = false;
  float unit_ = 1.0F;
  std::optional<uint64_t> touched_;
};

} // namespace z3d::app
