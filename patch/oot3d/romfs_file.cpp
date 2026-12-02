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

} // namespace z3dmods::oot3d
