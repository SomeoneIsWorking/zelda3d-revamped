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

// A scene table's header and tuft (tools/z3dmods/lawn.py).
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

} // namespace

LawnHost::LawnHost(Emulator &emulator, const std::filesystem::path &manifest)
    : emulator_(emulator), folder_(manifest.parent_path() / "romfs" / "grass") {
  const auto link = LinkFields::read(manifest);
  if (!link || !link->has("lawn_scene")) {
    return;
  }
  if (link->at("trail") != VideoCore::LawnTrailPoints) {
    throw std::runtime_error(manifest.string() +
                             ": the patch's lawn trail is not the core's; install the game's set again");
  }
  linked_ = true;
  layout_ = Layout{link->at("lawn_scene"), link->at("lawn_marker"), link->at("lawn_ticks"),
                   link->at("lawn_eye"),   link->at("lawn_at"),     link->at("lawn_trail")};
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

LawnHost::~LawnHost() {
  if (linked_) {
    show(nullptr);
  }
}

void LawnHost::update() {
  std::array<uint8_t, sizeof(uint16_t)> sceneBytes{};
  std::array<uint8_t, sizeof(uint32_t)> markerBytes{};
  // A process without the patch's pages (a game still loading) has no lawn.
  if (!emulator_.read(layout_.scene, sceneBytes) || !emulator_.read(layout_.marker, markerBytes)) {
    sceneBytes = {};
  }
  uint16_t scene = 0;
  uint32_t marker = 0;
  std::memcpy(&scene, sceneBytes.data(), sizeof(scene));
  std::memcpy(&marker, markerBytes.data(), sizeof(marker));
  if (scene == scene_ && marker == marker_) {
    return;
  }
  scene_ = scene;
  marker_ = marker;
  show(scene != 0 && marker != 0 ? load(static_cast<uint16_t>(scene - 1)) : nullptr);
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
  TableHead head{};
  if (data.size() < sizeof(head)) {
    throw std::runtime_error(path.string() + ": shorter than its header");
  }
  std::memcpy(&head, data.data(), sizeof(head));
  const size_t cells = size_t{head.columns} * head.rows;
  const size_t startsAt = sizeof(head);
  const size_t tuftsAt = startsAt + (cells + 1) * sizeof(uint32_t);
  if (cells == 0 || data.size() != tuftsAt + size_t{head.count} * sizeof(Tuft)) {
    throw std::runtime_error(path.string() + ": its size is not its header's");
  }
  auto lawn = std::make_shared<VideoCore::LawnScene>();
  lawn->marker = marker_ - kVramVirtual + kVramPhysical;
  lawn->low_x = head.lowX;
  lawn->low_z = head.lowZ;
  lawn->cell = head.cell;
  lawn->columns = head.columns;
  lawn->rows = head.rows;
  lawn->cell_starts.resize(cells + 1);
  std::memcpy(lawn->cell_starts.data(), data.data() + startsAt, (cells + 1) * sizeof(uint32_t));
  if (lawn->cell_starts.back() != head.count) {
    throw std::runtime_error(path.string() + ": its cells do not end at its count");
  }
  lawn->instances.reserve(head.count);
  for (size_t i = 0; i < head.count; ++i) {
    Tuft tuft{};
    std::memcpy(&tuft, data.data() + tuftsAt + i * sizeof(Tuft), sizeof(tuft));
    const float turn = static_cast<float>(tuft.turn) * kTurn;
    lawn->instances.push_back({tuft.x, tuft.y, tuft.z, turn, static_cast<float>(tuft.color[0]) / 255.0F,
                               static_cast<float>(tuft.color[1]) / 255.0F,
                               static_cast<float>(tuft.color[2]) / 255.0F, turn * kPhaseSpread});
  }
  lawn->view = [this] {
    return view();
  };
  lucent::info("lawn", "scene {}: {} tufts in {} by {} cells", scene, head.count, head.columns, head.rows);
  return lawn;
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

} // namespace z3d::app
