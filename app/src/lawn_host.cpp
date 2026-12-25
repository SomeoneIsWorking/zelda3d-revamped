#include "lawn_host.hpp"

#include "emulator.hpp"
#include "link_fields.hpp"

#include "video_core/gpu.h"
#include "video_core/lawn.h"
#include "video_core/rasterizer_interface.h"
#include "video_core/renderer_base.h"

#include <lucent/log.h>

#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numbers>
#include <string>
#include <vector>

namespace z3d::app {

namespace {

// A scene table's header and tuft (app/setup/models/lawn.hpp).
struct TableHead {
  uint32_t count;
  uint16_t columns;
  uint16_t rows;
  float lowX;
  float lowZ;
  float cell;
};
struct Tuft {
  float x;
  float y;
  float z;
  std::array<uint8_t, 3> color;
  uint8_t turn;
};
static_assert(sizeof(TableHead) == 20 && sizeof(Tuft) == 16);
// An ivy table's instance is the core's (app/setup/vegetation/ivy.hpp writes it so).
static_assert(sizeof(VideoCore::IvyInstance) == 40);

// GPU virtual addresses of VRAM to its physical ones.
constexpr uint32_t kVramVirtual = 0x1F000000;
constexpr uint32_t kVramPhysical = 0x18000000;
constexpr uint32_t kVramSize = 0x600000;
constexpr float kTurn = 2.0F * std::numbers::pi_v<float> / 256.0F;
// Neighbouring tufts sway out of step: a tuft's phase is its turn times this.
constexpr float kPhaseSpread = 7.0F;

std::vector<uint8_t> readFile(const std::filesystem::path &path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// A table's header and cells into `lawn`, checked against the file's size for `item` bytes an
// instance; the instances' offset.
size_t readCells(const std::filesystem::path &path, const std::vector<uint8_t> &data, size_t item,
                 VideoCore::LawnScene &lawn, uint32_t &count) {
  TableHead head{};
  if (data.size() < sizeof(head)) {
    throw std::runtime_error(path.string() + ": shorter than its header");
  }
  std::memcpy(&head, data.data(), sizeof(head));
  const size_t cells = size_t{head.columns} * head.rows;
  const size_t startsAt = sizeof(head);
  const size_t itemsAt = startsAt + (cells + 1) * sizeof(uint32_t);
  if (cells == 0 || data.size() != itemsAt + size_t{head.count} * item) {
    throw std::runtime_error(path.string() + ": its size is not its header's");
  }
  lawn.low_x = head.lowX;
  lawn.low_z = head.lowZ;
  lawn.cell = head.cell;
  lawn.columns = head.columns;
  lawn.rows = head.rows;
  lawn.cell_starts.resize(cells + 1);
  std::memcpy(lawn.cell_starts.data(), data.data() + startsAt, (cells + 1) * sizeof(uint32_t));
  if (lawn.cell_starts.back() != head.count) {
    throw std::runtime_error(path.string() + ": its cells do not end at its count");
  }
  count = head.count;
  return itemsAt;
}

} // namespace

LawnHost::LawnHost(Emulator &emulator, const std::filesystem::path &manifest)
    : emulator_(emulator), folder_(manifest.parent_path() / "romfs" / "grass"),
      ivyFolder_(manifest.parent_path() / "romfs" / "ivy") {
  const auto link = LinkFields::read(manifest);
  if (!link || !link->has("lawn_scene")) {
    return;
  }
  if (link->at("trail") != VideoCore::LawnTrailPoints) {
    throw std::runtime_error(
        manifest.string() +
        ": the patch's lawn trail is not the core's; install the game's set again");
  }
  linked_ = true;
  layout_ = Layout{link->at("lawn_scene"),
                   link->at("lawn_marker"),
                   link->at("lawn_ticks"),
                   link->at("lawn_eye"),
                   link->at("lawn_at"),
                   link->at("lawn_trail"),
                   link->has("ivy_marker") ? link->at("ivy_marker") : 0,
                   link->has("ivy_table") ? link->at("ivy_table") : 0};
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

LawnHost::~LawnHost() {
  if (linked_) {
    show(nullptr);
    showIvy(nullptr);
  }
}

void LawnHost::update() {
  std::array<uint8_t, sizeof(uint16_t)> sceneBytes{};
  std::array<uint8_t, sizeof(uint32_t)> markerBytes{};
  std::array<uint8_t, sizeof(uint32_t)> ivyBytes{};
  // A patch without the table's field draws the ivy table.
  std::array<uint8_t, 1> tableBytes{static_cast<uint8_t>(IvyTable::Ivy)};
  // A process without the patch's pages (a game still loading) has no lawn.
  if (!emulator_.read(layout_.scene, sceneBytes) || !emulator_.read(layout_.marker, markerBytes) ||
      (layout_.ivy != 0 && !emulator_.read(layout_.ivy, ivyBytes)) ||
      (layout_.ivyTable != 0 && !emulator_.read(layout_.ivyTable, tableBytes))) {
    sceneBytes = {};
  }
  uint16_t scene = 0;
  uint32_t marker = 0;
  uint32_t ivy = 0;
  std::memcpy(&scene, sceneBytes.data(), sizeof(scene));
  std::memcpy(&marker, markerBytes.data(), sizeof(marker));
  std::memcpy(&ivy, ivyBytes.data(), sizeof(ivy));
  const auto table = static_cast<IvyTable>(tableBytes[0]);
  if (loads_ != emulator_.loads()) {
    // The renderer is new and has none of it.
    loads_ = emulator_.loads();
    scene_ = 0;
    marker_ = 0;
    ivy_ = 0;
    ivyTable_ = IvyTable::None;
  }
  if (scene == scene_ && marker == marker_ && ivy == ivy_ && table == ivyTable_) {
    return;
  }
  const bool sceneChanged = scene != scene_;
  if (sceneChanged || marker != marker_) {
    marker_ = marker;
    show(scene != 0 && marker != 0 ? load(static_cast<uint16_t>(scene - 1)) : nullptr);
  }
  if (sceneChanged || ivy != ivy_ || table != ivyTable_) {
    ivy_ = ivy;
    ivyTable_ = table;
    showIvy(scene != 0 && ivy != 0 && table != IvyTable::None
                ? loadIvy(static_cast<uint16_t>(scene - 1))
                : nullptr);
  }
  scene_ = scene;
}

std::shared_ptr<const VideoCore::LawnScene> LawnHost::load(uint16_t scene) const {
  if (marker_ < kVramVirtual || marker_ >= kVramVirtual + kVramSize) {
    lucent::warn("lawn", "the marker's positions are at {:08X}, outside VRAM", marker_);
    return nullptr;
  }
  const std::filesystem::path path = folder_ / (std::to_string(scene) + ".bin");
  const std::vector<uint8_t> data = readFile(path);
  if (data.empty()) {
    return nullptr;
  }
  auto lawn = std::make_shared<VideoCore::LawnScene>();
  lawn->marker = marker_ - kVramVirtual + kVramPhysical;
  TableHead head{};
  const size_t tuftsAt = readCells(path, data, sizeof(Tuft), *lawn, head.count);
  head.columns = static_cast<uint16_t>(lawn->columns);
  head.rows = static_cast<uint16_t>(lawn->rows);
  lawn->instances.reserve(head.count);
  for (size_t i = 0; i < head.count; ++i) {
    Tuft tuft{};
    std::memcpy(&tuft, data.data() + tuftsAt + i * sizeof(Tuft), sizeof(tuft));
    const float turn = static_cast<float>(tuft.turn) * kTurn;
    lawn->instances.push_back({tuft.x, tuft.y, tuft.z, turn,
                               static_cast<float>(tuft.color[0]) / 255.0F,
                               static_cast<float>(tuft.color[1]) / 255.0F,
                               static_cast<float>(tuft.color[2]) / 255.0F, turn * kPhaseSpread});
  }
  lawn->view = [this] {
    return view();
  };
  lucent::info("lawn", "scene {}: {} tufts in {} by {} cells", scene, head.count, head.columns,
               head.rows);
  return lawn;
}

std::shared_ptr<const VideoCore::LawnScene> LawnHost::loadIvy(uint16_t scene) const {
  if (ivy_ < kVramVirtual || ivy_ >= kVramVirtual + kVramSize) {
    lucent::warn("lawn", "the ivy marker's positions are at {:08X}, outside VRAM", ivy_);
    return nullptr;
  }
  const std::filesystem::path path =
      (ivyTable_ == IvyTable::Stems ? ivyFolder_ / "hang" : ivyFolder_) /
      (std::to_string(scene) + ".bin");
  const std::vector<uint8_t> data = readFile(path);
  if (data.empty()) {
    return nullptr;
  }
  auto ivy = std::make_shared<VideoCore::LawnScene>();
  ivy->kind = VideoCore::LawnKind::Ivy;
  ivy->marker = ivy_ - kVramVirtual + kVramPhysical;
  uint32_t count = 0;
  const size_t at = readCells(path, data, sizeof(VideoCore::IvyInstance), *ivy, count);
  ivy->ivy.resize(count);
  std::memcpy(ivy->ivy.data(), data.data() + at, count * sizeof(VideoCore::IvyInstance));
  ivy->view = [this] {
    return view();
  };
  lucent::info("lawn", "scene {}: {} ivy leaves and stem steps in {} by {} cells", scene, count,
               ivy->columns, ivy->rows);
  return ivy;
}

VideoCore::LawnView LawnHost::view() const {
  VideoCore::LawnView out;
  std::array<uint8_t, sizeof(float)> ticks{};
  std::array<uint8_t, sizeof(out.eye)> eye{};
  std::array<uint8_t, sizeof(out.at)> at{};
  std::array<uint8_t, sizeof(out.trail)> trail{};
  if (!emulator_.read(layout_.ticks, ticks) || !emulator_.read(layout_.eye, eye) ||
      !emulator_.read(layout_.at, at) || !emulator_.read(layout_.trail, trail)) {
    return out;
  }
  std::memcpy(&out.ticks, ticks.data(), ticks.size());
  std::memcpy(out.eye.data(), eye.data(), eye.size());
  std::memcpy(out.at.data(), at.data(), at.size());
  std::memcpy(out.trail.data(), trail.data(), trail.size());
  return out;
}

void LawnHost::show(std::shared_ptr<const VideoCore::LawnScene> scene) {
  emulator_.gpu().Renderer().Rasterizer()->SetLawn(std::move(scene));
}

void LawnHost::showIvy(std::shared_ptr<const VideoCore::LawnScene> scene) {
  emulator_.gpu().Renderer().Rasterizer()->SetIvy(std::move(scene));
}

} // namespace z3d::app
