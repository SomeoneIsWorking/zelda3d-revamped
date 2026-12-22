// Kaepora Gaebora's talks left out, an option: EnOwl_Init overridden, so an owl who only talks is
// gone as one already heard is. His rides, from Lake Hylia and down Death Mountain, stay.
#include "../common/guest.hpp"
#include "options.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's EnOwl_Init, from hooks.s.
void initOwlGame(void *owl, void *play);

namespace {

using ActorKillFn = void (*)(void *actor);

bool rides(const void *owl) {
  const uint32_t type = (guest::read<uint16_t>(owl, kActorParams) & kOwlTypeMask) >> kOwlTypeShift;
  return type == kOwlLakeHyliaRide || type == kOwlDeathMountainRide ||
         type == kOwlDeathMountainRide2;
}

} // namespace

// EnOwl_Init, overridden. The game's runs first: it is what the actor's Destroy undoes. The talk's
// switch stays clear, so with the option off again he is back.
void initOwl(void *owl, void *play) {
  initOwlGame(owl, play);
  if (options().skipOwl != 0 && !rides(owl)) {
    guest::function<ActorKillFn>(kActorKill)(owl);
  }
}

} // namespace z3dmods::oot3d
