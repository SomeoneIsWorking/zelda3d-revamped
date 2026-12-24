#include "game_screens.hpp"

#include "emulator.hpp"
#include "game_window.hpp"

#include "common/settings.h"
#include "core/3ds.h"

#include <lucent/json.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

namespace z3d::app {
namespace {

std::optional<uint32_t> readPointer(const Emulator &emulator, uint32_t address) {
  std::array<uint8_t, sizeof(uint32_t)> bytes{};
  if (!emulator.read(address, bytes)) {
    return std::nullopt;
  }
  uint32_t value = 0;
  std::memcpy(&value, bytes.data(), sizeof(value));
  return value;
}

ScreenMode parseMode(const lucent::json::Value &value, const std::string &name) {
  ScreenMode mode;
  if (const lucent::json::Value *hud = value.find("hud")) {
    mode.hud = hud->boolean() != nullptr && *hud->boolean();
  }
  if (const lucent::json::Value *touch = value.find("touch")) {
    mode.touch = parseViewRect(touch, "mode " + name + ": \"touch\"");
  }
  return mode;
}

// The top screen's 400x240 in a window. A window narrower than 5:3 (a 16:10 screen) has bars
// above and below, a wider one beside it.
struct Fit {
  float unit;
  float left;
  float top;
};

Fit fit(unsigned width, unsigned height) {
  const auto w = static_cast<float>(width);
  const auto h = static_cast<float>(height);
  const float unit = std::min(h / kViewHeight, w / kViewWidth);
  return {unit, (w - kViewWidth * unit) / 2.0F, (h - kViewHeight * unit) / 2.0F};
}

} // namespace

ViewRect parseViewRect(const lucent::json::Value *value, const std::string &where) {
  if (value == nullptr || value->array() == nullptr || value->array()->size() != 4) {
    throw std::runtime_error(where + " wants [x, y, width, height]");
  }
  std::array<float, 4> sides{};
  for (size_t i = 0; i < sides.size(); ++i) {
    const std::optional<double> side = (*value->array())[i].real();
    if (!side) {
      throw std::runtime_error(where + " holds numbers");
    }
    sides[i] = static_cast<float>(*side);
  }
  return {sides[0], sides[1], sides[2], sides[3]};
}

ViewRect viewWindowRect(unsigned width, unsigned height, const ViewRect &rect) {
  const Fit at = fit(width, height);
  return {at.left + rect.x * at.unit, at.top + rect.y * at.unit, rect.w * at.unit,
          rect.h * at.unit};
}

void placeScreens(unsigned width, unsigned height, const ScreenMode &mode) {
  auto &values = Settings::values;
  values.layout_option = Settings::LayoutOption::CustomLayout;
  const ViewRect top = viewWindowRect(width, height, {0.0F, 0.0F, kViewWidth, kViewHeight});
  const ViewRect touch = viewWindowRect(width, height, mode.touch.value_or(ViewRect{}));
  values.custom_top_x = static_cast<uint16_t>(std::max(top.x, 0.0F));
  values.custom_top_y = static_cast<uint16_t>(std::max(top.y, 0.0F));
  values.custom_top_width = static_cast<uint16_t>(top.w);
  values.custom_top_height = static_cast<uint16_t>(top.h);
  values.custom_bottom_x = static_cast<uint16_t>(std::max(touch.x, 0.0F));
  values.custom_bottom_y = static_cast<uint16_t>(std::max(touch.y, 0.0F));
  values.custom_bottom_width = static_cast<uint16_t>(touch.w);
  values.custom_bottom_height = static_cast<uint16_t>(touch.h);
  // Touches land in the touch screen's rectangle; it is never seen.
  values.custom_second_layer_opacity = 0;
  values.custom_bottom_pieces.clear();
}

std::optional<TouchPoint> screenTouch(unsigned width, unsigned height, const ScreenMode &mode,
                                      float x, float y) {
  if (!mode.touch) {
    return std::nullopt;
  }
  const Fit at = fit(width, height);
  const float ux = (x - at.left) / at.unit;
  const float uy = (y - at.top) / at.unit;
  const ViewRect &to = *mode.touch;
  if (ux < 0.0F || ux >= kViewWidth || uy < to.y || uy >= to.y + to.h) {
    return std::nullopt;
  }
  const float tx = (ux - to.x) * static_cast<float>(Core::kScreenBottomWidth) / to.w;
  const float ty = (uy - to.y) * static_cast<float>(Core::kScreenBottomHeight) / to.h;
  // What a patch moves past the touch screen's edge (BACK, in the view's corner) is still pressed
  // at that edge, and the games' own boxes begin some pixels inside it: 4 for BACK.
  constexpr float kInset = 6.0F;
  constexpr float kRight = static_cast<float>(Core::kScreenBottomWidth) - 1.0F - kInset;
  constexpr float kFoot = static_cast<float>(Core::kScreenBottomHeight) - 1.0F - kInset;
  return TouchPoint{static_cast<uint16_t>(std::clamp(tx, kInset, kRight)),
                    static_cast<uint16_t>(std::clamp(ty, kInset, kFoot))};
}

GameScreens::GameScreens(GameWindow &window, Emulator &emulator,
                         const std::filesystem::path &manifest)
    : window_(window), emulator_(emulator) {
  std::ifstream file(manifest);
  if (!file) {
    return;
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(text, error);
  if (!document) {
    throw std::runtime_error(manifest.string() + " is not JSON " + error);
  }
  const lucent::json::Value *screens = document->find("screens");
  if (screens == nullptr) {
    return;
  }
  Screens found;
  for (const auto &[name, field] :
       {std::pair{"active", &found.active}, std::pair{"table", &found.table},
        std::pair{"hud", &found.hud}}) {
    const lucent::json::Value *value = screens->find(name);
    const auto number = value != nullptr ? value->integer() : std::nullopt;
    if (!number) {
      throw std::runtime_error(manifest.string() + ": \"screens\" wants active, table and hud");
    }
    *field = static_cast<uint32_t>(*number);
  }
  const lucent::json::Value *modes = screens->find("modes");
  const lucent::json::Value *placements = screens->find("placements");
  const lucent::json::Value *hidden = screens->find("hud_hidden");
  const lucent::json::Value *outside = screens->find("outside");
  if (modes == nullptr || modes->object() == nullptr || placements == nullptr ||
      placements->array() == nullptr || hidden == nullptr || hidden->array() == nullptr ||
      outside == nullptr || outside->string() == nullptr) {
    throw std::runtime_error(manifest.string() +
                             ": \"screens\" wants modes, placements, hud_hidden and outside");
  }
  std::vector<std::string> names;
  for (const auto &[name, mode] : *modes->object()) {
    names.push_back(name);
    found.modes.push_back(parseMode(mode, name));
  }
  const auto named = [&](const lucent::json::Value *name) {
    const auto at = name != nullptr && name->string() != nullptr
                        ? std::ranges::find(names, *name->string())
                        : names.end();
    if (at == names.end()) {
      throw std::runtime_error(manifest.string() + ": a screen names a mode that is not there");
    }
    return static_cast<size_t>(at - names.begin());
  };
  for (const lucent::json::Value &entry : *hidden->array()) {
    const auto number = entry.integer();
    if (!number) {
      throw std::runtime_error(manifest.string() + ": hud_hidden holds numbers");
    }
    found.hudHidden.push_back(static_cast<uint16_t>(*number));
  }
  for (const lucent::json::Value &entry : *placements->array()) {
    ScreenPlacement placement{named(entry.find("mode")), std::nullopt};
    if (const lucent::json::Value *whenHidden = entry.find("hidden")) {
      placement.hidden = named(whenHidden);
    }
    found.placements.push_back(placement);
  }
  found.outside = named(outside);
  const Screens &table = screens_.emplace(std::move(found));
  update(table);
  frameObservation_ = emulator_.onFrame([this, &table] {
    update(table);
  });
}

size_t GameScreens::mode(const Screens &screens) const {
  const std::optional<uint32_t> active = readPointer(emulator_, screens.active);
  if (!active || *active == 0) {
    return screens.outside;
  }
  for (size_t i = 0; i < screens.placements.size(); ++i) {
    if (readPointer(emulator_, screens.table + static_cast<uint32_t>(i * sizeof(uint32_t))) ==
        active) {
      const ScreenPlacement &screen = screens.placements[i];
      return screen.hidden && hudHidden(screens) ? *screen.hidden : screen.mode;
    }
  }
  return screens.outside;
}

bool GameScreens::hudHidden(const Screens &screens) const {
  std::array<uint8_t, sizeof(uint16_t)> bytes{};
  if (!emulator_.read(screens.hud, bytes)) {
    return false;
  }
  uint16_t visibility = 0;
  std::memcpy(&visibility, bytes.data(), sizeof(visibility));
  return std::ranges::find(screens.hudHidden, visibility) != screens.hudHidden.end();
}

void GameScreens::update(const Screens &screens) {
  const size_t now = mode(screens);
  if (now != mode_) {
    mode_ = now;
    window_.showScreen(screens.modes[now]);
  }
}

} // namespace z3d::app
