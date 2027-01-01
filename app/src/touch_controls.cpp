#include "touch_controls.hpp"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>

namespace z3d::app {
namespace {

// A press lasts at least this long, in milliseconds: two updates of a game at 20 a second.
constexpr uint64_t kPressLeast = 100;
// A tap is shorter than this and stays this close, in points.
constexpr uint64_t kTapMost = 300;
constexpr float kTapSlop = 12.0F;
// The stick's middle rests this share of its radius.
constexpr float kStickRest = 0.12F;
// From this share of it on the push is full: a thumb held there wanders without slowing Link.
constexpr float kStickFull = 0.65F;
// The middle comes along only once the thumb is this many radii away, so that the thumb then has
// all from there down to kStickFull to wander in.
constexpr float kStickLeash = 1.5F;
constexpr uint32_t kUseShift = 8;

// The router's zone of a target; 0 is none.
uint32_t zoneOf(TouchTarget target) {
  return ((static_cast<uint32_t>(target.use) + 1U) << kUseShift) | target.which;
}

TouchTarget targetOf(uint32_t zone) {
  return {static_cast<TouchUse>((zone >> kUseShift) - 1U), static_cast<uint8_t>(zone & 0xFFU)};
}

constexpr TouchTarget kConfirm{TouchUse::Button, Settings::NativeButton::A};

} // namespace

void TouchControls::setZones(std::span<const TouchZone> zones, float unit, bool confirms) {
  unit_ = unit;
  confirms_ = confirms;
  std::vector<lucent::touch::Zone> routed;
  routed.reserve(zones.size());
  int priority = static_cast<int>(zones.size());
  for (const TouchZone &zone : zones) {
    routed.push_back({zoneOf(zone.target), zone.box.x, zone.box.y, zone.box.x + zone.box.w,
                      zone.box.y + zone.box.h, priority--});
  }
  router_.set_zones(routed);
  // A tap still counting is not for what comes after its button (a skip's Start is play's save).
  std::erase_if(presses_, [&](const Press &press) {
    return !press.contact && press.target.use == TouchUse::Button &&
           std::ranges::find(zones, press.target, &TouchZone::target) == zones.end();
  });
  // A copy: routing the cancel changes the presses.
  const std::vector<Press> before = presses_;
  for (const Press &press : before) {
    if (press.contact &&
        std::ranges::find(zones, press.target, &TouchZone::target) == zones.end()) {
      route(*press.contact, press.at, lucent::touch::Phase::canceled);
    }
  }
}

void TouchControls::began(SDL_FingerID finger, SDL_FPoint at) {
  touched_ = SDL_GetTicks();
  route(static_cast<int64_t>(finger), at, lucent::touch::Phase::began);
}

void TouchControls::moved(SDL_FingerID finger, SDL_FPoint at) {
  route(static_cast<int64_t>(finger), at, lucent::touch::Phase::moved);
}

void TouchControls::ended(SDL_FingerID finger, SDL_FPoint at) {
  touched_ = SDL_GetTicks();
  route(static_cast<int64_t>(finger), at, lucent::touch::Phase::ended);
}

void TouchControls::release() {
  (void)router_.cancel();
  presses_.clear();
  look_ = {};
  options_ = false;
  fast_ = false;
  answer_.reset();
  ocarina_.reset();
}

void TouchControls::route(int64_t contact, SDL_FPoint at, lucent::touch::Phase phase) {
  const lucent::touch::Contact one{contact, {at.x, at.y}, phase};
  for (const lucent::touch::Event &event : router_.route({&one, 1})) {
    apply(event);
  }
}

void TouchControls::apply(const lucent::touch::Event &event) {
  using lucent::touch::Phase;
  const TouchTarget target = targetOf(event.zone_id);
  const SDL_FPoint at{event.position.x, event.position.y};
  const uint64_t now = SDL_GetTicks();
  if (event.phase == Phase::began) {
    std::erase_if(presses_, [&](const Press &press) {
      return !press.contact && (press.target == target || !counts(press, now));
    });
    presses_.push_back({target, event.contact_id, at, at, now});
    options_ = options_ || target.use == TouchUse::Options;
    fast_ = fast_ || target.use == TouchUse::FastForward;
    if (target.use == TouchUse::Ocarina) {
      ocarina_ = target.which;
    }
    return;
  }
  const auto press = std::ranges::find(presses_, std::optional(event.contact_id), &Press::contact);
  if (press == presses_.end()) {
    return;
  }
  if (target.use == TouchUse::Look) {
    look_.x += (at.x - press->at.x) / unit_;
    look_.y += (at.y - press->at.y) / unit_;
  }
  press->at = at;
  press->strayed = press->strayed ||
                   std::hypot(at.x - press->origin.x, at.y - press->origin.y) > kTapSlop * unit_;
  if (target.use == TouchUse::Stick) {
    // A thumb that goes further takes the stick's middle with it, so turning back is never far.
    const float leash = kStickLeash * kStickRadius * unit_;
    const float far = std::hypot(at.x - press->origin.x, at.y - press->origin.y);
    if (far > leash) {
      const float pull = (far - leash) / far;
      press->origin.x += (at.x - press->origin.x) * pull;
      press->origin.y += (at.y - press->origin.y) * pull;
    }
  }
  if (event.phase == Phase::moved) {
    return;
  }
  const bool tapped =
      event.phase == Phase::ended && !press->strayed && now - press->since < kTapMost;
  press->contact.reset();
  if (event.phase == Phase::canceled) {
    presses_.erase(press);
  } else if (tapped && confirms_ && target.use == TouchUse::Stick) {
    *press = {kConfirm, std::nullopt, at, at, now};
  } else if (tapped && target.use == TouchUse::Answer) {
    answer_ = target.which;
  }
}

bool TouchControls::counts(const Press &press, uint64_t now) {
  return press.contact || now - press.since < kPressLeast;
}

TouchHeld TouchControls::held() const {
  TouchHeld held;
  const uint64_t now = SDL_GetTicks();
  for (const Press &press : presses_) {
    if (!counts(press, now)) {
      continue;
    }
    const uint32_t bit = 1U << (press.target.which % 32U);
    switch (press.target.use) {
    case TouchUse::Verb:
      held.verbs |= bit;
      break;
    case TouchUse::Slot:
      held.slots |= static_cast<uint16_t>(bit);
      break;
    case TouchUse::Button:
      held.buttons |= bit;
      break;
    case TouchUse::Stick:
      if (press.contact) {
        const float radius = kStickRadius * unit_;
        const float x = (press.at.x - press.origin.x) / radius;
        const float y = (press.at.y - press.origin.y) / radius;
        const float far = std::hypot(x, y);
        const float push = std::clamp((far - kStickRest) / (kStickFull - kStickRest), 0.0F, 1.0F);
        if (far > 0.0F) {
          // The window's y grows downward; the 3DS's grows upward.
          held.stick = {x / far * push, -y / far * push};
        }
      }
      break;
    case TouchUse::Look:
    case TouchUse::Stylus:
    case TouchUse::Options:
    case TouchUse::FastForward:
    case TouchUse::Answer:
    case TouchUse::Ocarina:
      break;
    }
  }
  return held;
}

std::optional<SDL_FPoint> TouchControls::stylus() const {
  const uint64_t now = SDL_GetTicks();
  const auto press = std::ranges::find_if(presses_, [now](const Press &each) {
    return each.target.use == TouchUse::Stylus && counts(each, now);
  });
  return press != presses_.end() ? std::optional(press->at) : std::nullopt;
}

bool TouchControls::pressed(TouchTarget target) const {
  const uint64_t now = SDL_GetTicks();
  return std::ranges::any_of(presses_, [&](const Press &press) {
    return press.target == target && counts(press, now);
  });
}

std::optional<TouchControls::Stick> TouchControls::stick() const {
  const auto press = std::ranges::find_if(presses_, [](const Press &each) {
    return each.target.use == TouchUse::Stick && each.contact;
  });
  return press != presses_.end() ? std::optional(Stick{press->origin, press->at}) : std::nullopt;
}

} // namespace z3d::app
