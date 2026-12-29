#include "romfs_file.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

using MbstowcsFn = uint32_t (*)(uint16_t *wide, const char *text, uint32_t length);
using FileRequestNewFn = void *(*)(const uint16_t *path, int32_t, int32_t, uint8_t);
using FileRequestWaitFn = bool (*)(void *request, int32_t block);
using FileRequestDataFn = void *(*)(void *request);
using FreeFn = void (*)(void *memory);
using TextureInitFn = void *(*)(void *texture, const void *data, int32_t, int32_t);
using AllocFn = void *(*)(void *allocator, uint32_t size);

// gGfxAllocator's vtable entry that allocates.
inline constexpr uint32_t kAllocEntry = 2 * sizeof(uint32_t);

} // namespace

void *readRomFile(const char *path) {
  uint16_t wide[kMenuTexturePathLength];
  guest::function<MbstowcsFn>(kMbstowcs)(wide, path, kMenuTexturePathLength);
  void *request = guest::function<FileRequestNewFn>(kFileRequestNew)(wide, 0, 0, 0);
  guest::function<FileRequestWaitFn>(kFileRequestWait)(request, 1);
  void *data = guest::function<FileRequestDataFn>(kFileRequestData)(request);
  guest::function<FreeFn>(kFileRequestDelete)(request);
  return data;
}

void freeRomFile(void *data) {
  guest::function<FreeFn>(kSystemArenaFree)(data);
}

void *makeTexture(const void *ctxb) {
  const auto allocator = guest::read<uintptr_t>(kGfxAllocator);
  const auto alloc = guest::read<AllocFn>(guest::read<uintptr_t>(allocator) + kAllocEntry);
  return guest::function<TextureInitFn>(kTextureInit)(
      alloc(reinterpret_cast<void *>(allocator), kTextureSize), ctxb, 0, 0);
}

void makeTextureAt(void *texture, const char *path) {
  void *data = readRomFile(path);
  guest::function<TextureInitFn>(kTextureInit)(texture, data, 0, 0);
  freeRomFile(data);
}

void *loadRomTexture(const char *path) {
  void *data = readRomFile(path);
  void *texture = makeTexture(data);
  freeRomFile(data);
  return texture;
}

} // namespace z3dmods::oot3d
