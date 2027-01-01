#include "game_options.hpp"

#include "emulator.hpp"
#include "pad_input.hpp"

#include "core/3ds.h"

#include <lucent/json.h>
#include <lucent/log.h>
#include <lucent/text.h>

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace z3d::app {
namespace {

constexpr const char *kTexturesId = "textures";
constexpr const char *kResolutionId = "resolution";
// "Auto" (the launch's scale), then 1x to this.
constexpr uint8_t kMaxResolution = 10;
constexpr const char *kHudSizeId = "hud_size";
constexpr const char *kHudOpacityId = "hud_opacity";
// The picture's shape: the window's, then the games' own.
constexpr const char *kShapeId = "picture_shape";
constexpr uint8_t kShapeWindow = 0;
// The HUD's sizes and opacities, the default of each its 1; past 1.5 the D-pad meets the keys.
constexpr std::array kHudSizes{0.5, 0.75, 1.0, 1.25, 1.5};
constexpr std::array kHudOpacities{0.25, 0.5, 0.75, 1.0};
constexpr double kPercent = 100.0;
constexpr const char *kFastForwardId = "fast_forward";
constexpr std::array kFastSpeeds{1.0, 2.0, 3.0, 4.0};
constexpr uint8_t kFastDefault = 1;
constexpr std::string_view kMouseScale = "mouse_scale";
constexpr std::string_view kGyroAim = "gyro_aim";
constexpr std::string_view kGyroScale = "gyro_scale";
constexpr std::string_view kGyroInvert = "gyro_invert";
// The sticks' and a finger's inversion: first person's, and the free camera's, which Ocarina has as
// two switches.
constexpr std::string_view kAimInvert = "first_person_invert";
constexpr std::string_view kCameraInvert = "free_camera_invert";
constexpr std::string_view kCameraInvertX = "free_camera_invert_x";
constexpr std::string_view kCameraInvertY = "free_camera_invert_y";
constexpr std::string_view kFrameInterpolation = "frame_interpolation";
constexpr std::string_view kOcarinaMicrophone = "ocarina_microphone";
// The group of the app's own options.
constexpr const char *kDisplay = "Display";
// Its submenus, which the patches' options (patch/<game>/options.toml) join by name.
constexpr const char *kPictureGroup = "Picture";
constexpr const char *kHudGroup = "HUD and menus";
constexpr const char *kWorldGroup = "World";
// Of the choices Normal, Invert Y, Invert X and Invert both.
InvertedLook invertedBy(uint8_t choice) {
  return {.x = (choice & 2U) != 0, .y = (choice & 1U) != 0};
}

std::vector<std::string> switchChoices() {
  return {"Off", "On"};
}

std::optional<lucent::json::Value> readJson(const std::filesystem::path &path) {
  std::ifstream file(path);
  if (!file) {
    return std::nullopt;
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  auto document = lucent::json::parse(text, error);
  if (!document) {
    throw std::runtime_error(path.string() + " is not JSON " + error);
  }
  return document;
}

} // namespace

GameOptions::GameOptions(const GameSetup &setup, const Files &files)
    : setup_(setup), stored_(files.stored) {
  const std::filesystem::path &manifest = files.manifest;
  bool hud = false;
  bool shapes = false;
  if (const auto document = readJson(manifest)) {
    hud = document->find("hud") != nullptr;
    const lucent::json::Value *link = document->find("link");
    shapes = link != nullptr && link->find("view") != nullptr;
    const lucent::json::Value *address = document->find("address");
    const lucent::json::Value *options = document->find("options");
    const auto start = address != nullptr ? address->integer() : std::nullopt;
    if (!start || options == nullptr || options->array() == nullptr) {
      throw std::runtime_error(manifest.string() + " wants \"address\" and \"options\"");
    }
    address_ = static_cast<uint32_t>(*start);
    for (const lucent::json::Value &entry : *options->array()) {
      const lucent::json::Value *id = entry.find("id");
      const lucent::json::Value *label = entry.find("label");
      const lucent::json::Value *category = entry.find("category");
      const lucent::json::Value *fallback = entry.find("default");
      if (id == nullptr || id->string() == nullptr || label == nullptr ||
          label->string() == nullptr || category == nullptr || category->string() == nullptr ||
          fallback == nullptr) {
        throw std::runtime_error(manifest.string() +
                                 ": an option wants id, label, category and default");
      }
      // A switch is on or off by default; a choice of scales starts on one of them.
      std::vector<std::string> choices = switchChoices();
      std::vector<double> scales;
      std::vector<std::string> layers;
      std::optional<int64_t> value;
      if (const lucent::json::Value *list = entry.find("scales");
          list != nullptr && list->array() != nullptr) {
        choices.clear();
        for (const lucent::json::Value &scale : *list->array()) {
          if (!scale.real()) {
            throw std::runtime_error(manifest.string() + ": " + *id->string() +
                                     "'s scales are numbers");
          }
          scales.push_back(*scale.real());
          choices.push_back(std::format("{}x", scales.back()));
        }
        value = fallback->integer();
      } else if (const lucent::json::Value *list = entry.find("choices");
                 list != nullptr && list->array() != nullptr) {
        choices.clear();
        for (const lucent::json::Value &choice : *list->array()) {
          if (choice.string() == nullptr) {
            throw std::runtime_error(manifest.string() + ": " + *id->string() +
                                     "'s choices are labels");
          }
          choices.push_back(*choice.string());
        }
        value = fallback->integer();
      } else if (const lucent::json::Value *list = entry.find("layers");
                 list != nullptr && list->array() != nullptr) {
        // Off, then each layer by its label.
        choices.resize(1);
        for (const lucent::json::Value &layer : *list->array()) {
          const lucent::json::Value *name = layer.find("label");
          const lucent::json::Value *folder = layer.find("folder");
          if (name == nullptr || name->string() == nullptr || folder == nullptr ||
              folder->string() == nullptr) {
            throw std::runtime_error(manifest.string() + ": " + *id->string() +
                                     "'s layers want a label and a folder");
          }
          choices.push_back(*name->string());
          layers.push_back(*folder->string());
        }
        value = fallback->integer();
      } else if (fallback->boolean() != nullptr) {
        value = *fallback->boolean() ? 1 : 0;
      }
      if (!value || *value < 0 || static_cast<size_t>(*value) >= choices.size()) {
        throw std::runtime_error(manifest.string() + ": " + *id->string() +
                                 "'s default is not one of its choices");
      }
      const lucent::json::Value *group = entry.find("group");
      const lucent::json::Value *pad = entry.find("pad");
      const bool onPad = pad != nullptr && pad->string() != nullptr;
      const lucent::json::Value *app = entry.find("app");
      const bool onApp = app != nullptr && app->string() != nullptr;
      const lucent::json::Value *hidden = entry.find("hidden");
      const bool isHidden = hidden != nullptr && hidden->boolean() != nullptr && *hidden->boolean();
      const bool inBlock = !onPad && !onApp && layers.empty();
      if (inBlock && blockCount_ != items_.size()) {
        throw std::runtime_error(manifest.string() + ": the patch's options come before the app's");
      }
      items_.push_back(
          {*id->string(), *label->string(), *category->string(),
           group != nullptr && group->string() != nullptr ? *group->string() : std::string(),
           std::move(choices), static_cast<uint8_t>(*value), onPad ? *pad->string() : std::string(),
           std::move(scales), std::move(layers), onApp ? *app->string() : std::string(), isHidden});
      blockCount_ += inBlock ? 1 : 0;
    }
  }
  Option fast;
  fast.id = kFastForwardId;
  fast.label = "Fast-forward speed";
  fast.category = "Gameplay";
  for (const double speed : kFastSpeeds) {
    fast.scales.push_back(speed);
    fast.choices.push_back(speed > 1.0 ? std::format("{}x", speed) : "Off");
  }
  fast.value = kFastDefault;
  items_.push_back(std::move(fast));
  Option resolution;
  resolution.id = kResolutionId;
  resolution.label = "Resolution";
  resolution.category = kDisplay;
  resolution.group = kPictureGroup;
  resolution.choices.emplace_back("Auto");
  for (uint8_t scale = 1; scale <= kMaxResolution; ++scale) {
    resolution.choices.push_back(std::format("{}x ({}p)", scale, scale * Core::kScreenTopHeight));
  }
  items_.push_back(std::move(resolution));
  if (shapes) {
    Option shape;
    shape.id = kShapeId;
    shape.label = "Picture shape";
    shape.category = kDisplay;
    shape.group = kPictureGroup;
    shape.choices = {"Fill the screen", "Original (5:3)"};
    shape.value = kShapeWindow;
    items_.push_back(std::move(shape));
  }
  if (hud) {
    Option size;
    size.id = kHudSizeId;
    size.label = "HUD size";
    size.category = kDisplay;
    size.group = kHudGroup;
    for (const double scale : kHudSizes) {
      size.scales.push_back(scale);
      size.choices.push_back(std::format("{}x", scale));
    }
    size.value = static_cast<uint8_t>(std::ranges::find(kHudSizes, 1.0) - kHudSizes.begin());
    items_.push_back(std::move(size));
    Option opacity;
    opacity.id = kHudOpacityId;
    opacity.label = "HUD opacity";
    opacity.category = kDisplay;
    opacity.group = kHudGroup;
    for (const double share : kHudOpacities) {
      opacity.scales.push_back(share);
      opacity.choices.push_back(std::format("{}%", share * kPercent));
    }
    opacity.value = static_cast<uint8_t>(kHudOpacities.size() - 1);
    items_.push_back(std::move(opacity));
  }
  if (setup_.customTextures) {
    items_.push_back({kTexturesId,
                      "Texture pack",
                      kDisplay,
                      kWorldGroup,
                      switchChoices(),
                      1,
                      {},
                      {},
                      {},
                      {},
                      false});
  }
  if (stored_.empty()) {
    return;
  }
  if (const auto document = readJson(stored_)) {
    for (Option &item : items_) {
      const lucent::json::Value *value = item.hidden ? nullptr : document->find(item.id);
      const auto choice = value != nullptr ? value->integer() : std::nullopt;
      if (choice && *choice >= 0 && static_cast<size_t>(*choice) < item.choices.size()) {
        item.value = static_cast<uint8_t>(*choice);
      }
    }
  }
}

void GameOptions::step(size_t index, Step step) {
  Option &item = items_.at(index);
  const auto count = static_cast<int>(item.choices.size());
  item.value = static_cast<uint8_t>((item.value + count + static_cast<int>(step)) % count);
  save();
}

bool GameOptions::set(std::string_view id, uint8_t value) {
  for (Option &item : items_) {
    if (item.id == id && value < item.choices.size()) {
      item.value = value;
      save();
      return true;
    }
  }
  return false;
}

GameSetup GameOptions::setup() const {
  GameSetup result = setup_;
  for (const Option &item : items_) {
    if (item.id == kResolutionId && item.value != 0) {
      result.resolution = item.value;
    } else if (item.id == kTexturesId) {
      result.texturePack = item.value != 0;
    } else if (!item.layers.empty() && item.value != 0) {
      result.romfsLayers.push_back(item.layers.at(item.value - 1));
    }
  }
  return result;
}

HudLook GameOptions::hudLook() const {
  HudLook look;
  for (const Option &item : items_) {
    if (item.id == kHudSizeId) {
      look.size = static_cast<float>(item.scales.at(item.value));
    } else if (item.id == kHudOpacityId) {
      look.opacity = static_cast<float>(item.scales.at(item.value));
    }
  }
  return look;
}

bool GameOptions::fillsScreen() const {
  return std::ranges::any_of(items_, [](const Option &item) {
    return item.id == kShapeId && item.value == kShapeWindow;
  });
}

std::string_view GameOptions::choice(std::string_view id) const {
  const auto found = std::ranges::find(items_, id, &Option::id);
  return found != items_.end() ? std::string_view(found->choices.at(found->value))
                               : std::string_view();
}

bool GameOptions::appSwitch(std::string_view owner) const {
  return std::ranges::any_of(items_, [owner](const Option &item) {
    return item.app == owner && item.value != 0;
  });
}

bool GameOptions::frameInterpolation() const {
  return appSwitch(kFrameInterpolation);
}

double GameOptions::fastForward() const {
  const auto found = std::ranges::find(items_, kFastForwardId, &Option::id);
  return found != items_.end() ? found->scales.at(found->value) : 1.0;
}

bool GameOptions::ocarinaMicrophone() const {
  return appSwitch(kOcarinaMicrophone);
}

void GameOptions::apply(Emulator &emulator, PadInput &pad) const {
  double mouseScale = 1.0;
  GyroAim::Choice gyro;
  InvertedLooks inverted;
  for (const Option &item : items_) {
    if (item.id == kAimInvert) {
      inverted.aim = invertedBy(item.value);
    } else if (item.id == kCameraInvert) {
      inverted.camera = invertedBy(item.value);
    } else if (item.id == kCameraInvertX) {
      inverted.camera.x = item.value != 0;
    } else if (item.id == kCameraInvertY) {
      inverted.camera.y = item.value != 0;
    }
    if (item.pad == kMouseScale) {
      mouseScale = item.scales.at(item.value);
    } else if (item.pad == kGyroAim) {
      gyro.on = item.value != 0;
    } else if (item.pad == kGyroScale) {
      gyro.scale = item.scales.at(item.value);
    } else if (item.pad == kGyroInvert) {
      gyro.inverted = item.value != 0;
    }
  }
  pad.scaleMouse(mouseScale);
  pad.chooseGyro(gyro);
  pad.invertLooks(inverted);
  // The manifest sits in the mod folder named by the title ID.
  pad.bindGame(setup_.options.parent_path().filename().string());
  if (blockCount_ == 0) {
    return;
  }
  std::vector<uint8_t> block;
  block.reserve(blockCount_);
  for (size_t i = 0; i < blockCount_; ++i) {
    block.push_back(items_[i].value);
  }
  if (!emulator.write(address_, block)) {
    throw std::runtime_error("the patch's options block is not mapped in the running game");
  }
  lucent::info("z3d", "wrote {} patch options", block.size());
}

void GameOptions::save() const {
  if (stored_.empty()) {
    return;
  }
  // What the file holds beside these stays: until the game's set is made again after an update, its
  // patch's options are not known here.
  std::vector<std::pair<std::string, int64_t>> others;
  if (const auto document = readJson(stored_); document && document->object() != nullptr) {
    for (const auto &[id, value] : *document->object()) {
      if (const auto choice = value.integer();
          choice && std::ranges::find(items_, id, &Option::id) == items_.end()) {
        others.emplace_back(id, *choice);
      }
    }
  }
  std::filesystem::create_directories(stored_.parent_path());
  std::ofstream file(stored_);
  file << "{";
  const char *between = "\n";
  for (const Option &item : items_) {
    if (!item.hidden) {
      file << between << "  \"" << item.id << "\": " << static_cast<int>(item.value);
      between = ",\n";
    }
  }
  for (const auto &[id, value] : others) {
    file << between << "  " << lucent::text::json_quote(id) << ": " << value;
    between = ",\n";
  }
  file << "\n}\n";
  if (!file) {
    throw std::runtime_error("cannot write " + stored_.string());
  }
}

} // namespace z3d::app
