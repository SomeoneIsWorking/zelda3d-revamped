#include "vine_host.hpp"

#include "emulator.hpp"
#include "link_fields.hpp"

#include "video_core/gpu.h"
#include "video_core/rasterizer_interface.h"
#include "video_core/renderer_base.h"
#include "video_core/vines.h"

#include <lucent/log.h>

#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace z3d::app {

namespace {

// A scene's table (tools/z3dmods/vine_walls.py): its magic, the segment count and the distance
// from the marker's positions to its normals, then the segments.
constexpr std::array<char, 4> kMagic = {'V', 'I', 'N', '1'};
struct TableHead {
  std::array<char, 4> magic;
  uint32_t count;
  uint32_t normals;
};
static_assert(sizeof(TableHead) == 12 && sizeof(VideoCore::VineInstance) == 128);

// GPU virtual addresses of VRAM to its physical ones.
constexpr uint32_t kVramVirtual = 0x1F000000;
constexpr uint32_t kVramPhysical = 0x18000000;
constexpr uint32_t kVramSize = 0x600000;

std::vector<uint8_t> readFile(const std::filesystem::path &path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

} // namespace

VineHost::VineHost(Emulator &emulator, const std::filesystem::path &manifest)
    : emulator_(emulator), folder_(manifest.parent_path() / "romfs" / "vines") {
  const auto link = LinkFields::read(manifest);
  if (!link || !link->has("vine_scene")) {
    return;
  }
  linked_ = true;
  sceneField_ = link->at("vine_scene");
  markerField_ = link->at("vine_marker");
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

VineHost::~VineHost() {
  if (linked_) {
    emulator_.gpu().Renderer().Rasterizer()->SetVines(nullptr);
  }
}

void VineHost::update() {
  std::array<uint8_t, sizeof(uint16_t)> sceneBytes{};
  std::array<uint8_t, sizeof(uint32_t)> markerBytes{};
  // A process without the patch's pages (a game still loading) has no vines.
  if (!emulator_.read(sceneField_, sceneBytes) || !emulator_.read(markerField_, markerBytes)) {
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
  emulator_.gpu().Renderer().Rasterizer()->SetVines(
      scene != 0 && marker != 0 ? load(static_cast<uint16_t>(scene - 1)) : nullptr);
}

std::shared_ptr<const VideoCore::VineScene> VineHost::load(uint16_t scene) const {
  if (marker_ < kVramVirtual || marker_ >= kVramVirtual + kVramSize) {
    lucent::warn("vines", "the marker's vertices are at {:08X}, outside VRAM", marker_);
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
  if (head.magic != kMagic || data.size() != sizeof(head) + size_t{head.count} * sizeof(VideoCore::VineInstance)) {
    throw std::runtime_error(path.string() + ": not a vines table of its header's size");
  }
  auto vines = std::make_shared<VideoCore::VineScene>();
  vines->marker = marker_ - kVramVirtual + kVramPhysical;
  vines->normals = vines->marker + head.normals;
  vines->instances.resize(head.count);
  std::memcpy(vines->instances.data(), data.data() + sizeof(head), size_t{head.count} * sizeof(VideoCore::VineInstance));
  lucent::info("vines", "scene {}: {} segments", scene, head.count);
  return vines;
}

} // namespace z3d::app
