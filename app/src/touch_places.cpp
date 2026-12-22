#include "touch_places.hpp"

#include <lucent/json.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace z3d::app {
namespace {

// A side's buttons take at most this share of the window's width.
constexpr float kSideShare = 0.44F;

float number(const lucent::json::Value *value, const std::string &where) {
  const std::optional<double> found = value != nullptr ? value->real() : std::nullopt;
  if (!found) {
    throw std::runtime_error(where + " wants side, row, middle = [x, y] and size");
  }
  return static_cast<float>(*found);
}

} // namespace

TouchPlace parseTouchPlace(const lucent::json::Value &value, const std::string &where) {
  const lucent::json::Value *side = value.find("side");
  const lucent::json::Value *at = value.find("middle");
  if (side == nullptr || side->string() == nullptr ||
      (*side->string() != "left" && *side->string() != "right") || at == nullptr ||
      at->array() == nullptr || at->array()->size() != 2) {
    throw std::runtime_error(where + " wants side, row, middle = [x, y] and size");
  }
  return {*side->string() == "right", number(value.find("row"), where),
          number(&(*at->array())[0], where), number(&(*at->array())[1], where),
          number(value.find("size"), where)};
}

ViewRect TouchPlaces::box(const TouchPlace &place, const Screen &screen) const {
  const float bottom = screen.safe.y + screen.safe.h;
  const float view = viewWindowRect(screen.width, screen.height, {0.0F, place.row, 0.0F, 0.0F}).y;
  const float row = place.row <= 0.0F          ? screen.safe.y
                    : place.row >= kViewHeight ? bottom
                                               : std::clamp(view, screen.safe.y, bottom);
  const bool up = place.y < 0.0F;
  // What the place's group asks for, in points.
  float tall = 1.0F;
  float wide = 1.0F;
  for (const TouchPlace &each : places_) {
    if (each.right == place.right && each.row == place.row && (each.y < 0.0F) == up) {
      tall = std::max(tall, std::abs(each.y) + each.size / 2.0F);
      wide = std::max(wide, each.x + each.size / 2.0F);
    }
  }
  const float room = up ? row - screen.safe.y : bottom - row;
  const float unit =
      std::min({screen.point, room / tall, static_cast<float>(screen.safe.w) * kSideShare / wide});
  const float size = place.size * unit;
  const float x =
      place.right ? screen.safe.x + screen.safe.w - place.x * unit : screen.safe.x + place.x * unit;
  return {x - size / 2.0F, row + place.y * unit - size / 2.0F, size, size};
}

} // namespace z3d::app
