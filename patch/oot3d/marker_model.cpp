// A marker model made as an actor's model is (decomp docs/frame.md "Models") with lights of its
// own, drawn as the rooms are lit (marker_model.hpp).
#include "marker_model.hpp"

#include "../common/guest.hpp"
#include "romfs_file.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

namespace {

using AllocFn = void *(*)(void *allocator, uint32_t size, const char *file, uint32_t line);
using CmbInitFn = void (*)(void *manager, void *cmb);
using CmbUploadFn = uint32_t (*)(void *manager, int32_t gpu);
using CreateFn = void *(*)(void *factory, void *manager, int32_t shared);
using SetMatrixFn = void (*)(void *model, const float *matrix);
using QueueFn = void (*)(void *model, int32_t arg);
using LightsInitFn = void (*)(void *lights);
using NewLightsFn = uint8_t *(*)(void *lightCtx, void *gfx);
using BindAllFn = void (*)(void *lights, void *listHead, const float *position);
using LightsDrawFn = void (*)(void *lights, void *modelLights);

// gResourceAllocator's and gModelLightsAllocator's vtable entry that allocates.
inline constexpr uint32_t kAllocEntry = 3 * sizeof(uint32_t);
inline constexpr int32_t kMatrixFloats = 12;
inline constexpr float kIdentity[kMatrixFloats] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};

void *allocate(uintptr_t allocatorAt, uint32_t size, const char *path) {
  const auto allocator = guest::read<uintptr_t>(allocatorAt);
  const auto alloc = guest::read<AllocFn>(guest::read<uintptr_t>(allocator) + kAllocEntry);
  return alloc(reinterpret_cast<void *>(allocator), size, path, 0);
}

} // namespace

// Its CMB manager, uploaded as ZAR_GetCMBByIndex makes one; the model made with lights of its own
// that draw() lights.
void MarkerModel::load(const char *path) {
  void *cmb = readRomFile(path);
  if (cmb == nullptr) {
    return;
  }
  void *manager = allocate(kResourceAllocator, kCmbManagerSize, path);
  guest::function<CmbInitFn>(kCmbManagerInit)(manager, cmb);
  guest::write<uintptr_t>(manager, kCmbManagerOwner, kModelSystem + kModelSystemCmbOwner);
  guest::function<CmbUploadFn>(kCmbManagerUpload)(manager, 1);
  auto *factory = guest::read<uint8_t *>(kModelSystem + kModelSystemFactory);
  lights_ = allocate(kModelLightsAllocator, kModelLightsSize, path);
  guest::function<LightsInitFn>(kModelLightsInit)(lights_);
  guest::write<uint32_t>(lights_, 0, guest::read<uint32_t>(factory, kModelFactoryLightsOwner));
  void *shared = guest::read<void *>(factory, kModelFactorySharedContext);
  guest::write<void *>(factory, kModelFactorySharedContext, lights_);
  model_ = guest::function<CreateFn>(kModelFactoryCreate)(factory, manager, 1);
  guest::write<void *>(factory, kModelFactorySharedContext, shared);
  vertices_ = guest::read<uint32_t>(manager, kCmbManagerVertices);
}

// Lit as Gameplay_Draw lights the rooms' models (Room_LightAll): the scene's lights, no point lights.
void MarkerModel::draw(uint8_t *play) {
  if (model_ == nullptr) {
    return;
  }
  void *lightCtx = play + kPlayLightCtx;
  uint8_t *bound = guest::function<NewLightsFn>(kLightContextNewLights)(lightCtx, guest::read<void *>(play, 0));
  guest::function<BindAllFn>(kLightsBindAll)(bound, guest::read<void *>(lightCtx, 0), nullptr);
  guest::function<LightsDrawFn>(kLightsDrawRoom)(bound, lights_);
  guest::write<uint8_t>(model_, kModelDrawn, 1);
  guest::function<SetMatrixFn>(kModelSetMatrix)(model_, kIdentity);
  guest::function<QueueFn>(kModelQueue)(model_, 0);
}

} // namespace z3dmods::oot3d
