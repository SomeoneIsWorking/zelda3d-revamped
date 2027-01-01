#include "town_people.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using SpawnDoorsFn = void (*)(void *play, void *actors);

constexpr int16_t kAtOnce = 3;

// The room's whole list, while some of it is to come.
struct Waiting {
  const void *play;
  uintptr_t list;
  int16_t count;
  int16_t handed;
  bool doors; // to come, before all others
};

Waiting waiting;

void hand(void *play, int16_t first, int16_t count) {
  guest::write(play, kPlayPeople, waiting.list + static_cast<uint32_t>(first) * kActorEntrySize);
  guest::write(play, kPlayPeopleCount, count);
}

} // namespace

void holdTownPeople(void *play) {
  waiting = {.play = play,
             .list = guest::read<uintptr_t>(play, kPlayPeople),
             .count = guest::read<int16_t>(play, kPlayPeopleCount),
             .handed = 0,
             .doors = true};
  hand(play, 0, 0);
}

void bringTownPeople(void *play) {
  if (waiting.play != play) {
    waiting.play = nullptr;
    return;
  }
  if (waiting.doors) {
    waiting.doors = false;
    guest::function<SpawnDoorsFn>(kActorSpawnTransitionActors)(
        play, static_cast<uint8_t *>(play) + kPlayActorCtx);
    return;
  }
  const auto left = static_cast<int16_t>(waiting.count - waiting.handed);
  if (left <= 0) {
    // As the game leaves it once all are started.
    hand(play, 0, static_cast<int16_t>(-waiting.count));
    waiting.play = nullptr;
    return;
  }
  const int16_t now = left < kAtOnce ? left : kAtOnce;
  hand(play, waiting.handed, now);
  // Else whoever is there in the same half day as those before is taken to be there already.
  guest::write<uint16_t>(play, kPlayActorCtx + kActorCtxHalfDay, 0);
  waiting.handed = static_cast<int16_t>(waiting.handed + now);
}

} // namespace z3dmods::mm3d
