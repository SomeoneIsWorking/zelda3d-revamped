#include "install/debug_places.hpp"

#include "base/kit.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace z3d::setup {
namespace {

std::string text(View code, uint32_t address) {
  const View rest = code.subspan(std::min<size_t>(address - kCodeBase, code.size()));
  return {rest.begin(), std::ranges::find(rest, 0)};
}

// OoT3D's table keeps an entrance's scene number, MM3D's a scene's name and how many spawns it has.
bool leadsThere(const json::Value &place, View code) {
  const auto at = [&](std::string_view key) {
    return static_cast<size_t>(json::integer(json::at(place, key))) - kCodeBase;
  };
  if (place.find("scene_at") != nullptr) {
    return read<int8_t>(code, at("scene_at")) == json::integer(json::at(place, "scene"));
  }
  const auto name = read<uint32_t>(code, at("name_at"));
  return name >= kCodeBase &&
         json::integer(json::at(place, "spawn")) < read<int32_t>(code, at("count_at")) &&
         text(code, name) == json::string(json::at(place, "scene"));
}

} // namespace

void checkDebugPlaces(const json::Value &checks, View code) {
  for (const json::Value &place : json::array(checks)) {
    if (!leadsThere(place, code)) {
      throw std::runtime_error("the entrance of " + json::string(json::at(place, "name")) +
                               " leads elsewhere in this game");
    }
  }
}

} // namespace z3d::setup
