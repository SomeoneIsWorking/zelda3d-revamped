// What the files of Clock Town's crossing read of the play state and of a scene's or room's file.
#pragma once

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// A file's command by its number; nullptr for none.
inline uint8_t *commandOf(uint8_t *file, uint32_t id) {
  uint8_t *command = file + kRoomBase;
  while (command[0] != id) {
    if (command[0] == kRoomCommandEnd) {
      return nullptr;
    }
    command += kRoomCommandSize;
  }
  return command;
}

inline void swapWords(void *one, void *other, uint32_t size) {
  auto *const a = static_cast<uint32_t *>(one);
  auto *const b = static_cast<uint32_t *>(other);
  for (uint32_t i = 0; i < size / sizeof(uint32_t); ++i) {
    const uint32_t word = a[i];
    a[i] = b[i];
    b[i] = word;
  }
}

// Every actor in play.
template <typename Visit> void eachActor(const void *play, const Visit &visit) {
  for (uint32_t category = 0; category < kActorCatCount; ++category) {
    for (auto *actor = guest::read<uint8_t *>(
             play, kPlayActorCtx + kActorCtxLists + category * kActorListEntrySize + kActorListHead);
         actor != nullptr; actor = guest::read<uint8_t *>(actor, kActorNext)) {
      visit(actor);
    }
  }
}

} // namespace z3dmods::mm3d
