#include "town_fade.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Actor_Draw, from hooks.s.
void drawActorGame(void *play, void *actor);

namespace {

constexpr uint8_t kFadeUpdates = 15; // half a second
constexpr uint8_t kGameLength = 10;  // the game's, where an actor names none
// All of a section are started in about twenty updates, three in each.
constexpr int32_t kWatched = 60;
constexpr uint32_t kMostAlong = 16;
constexpr uint32_t kMostNew = 96; // the sections start up to 50
// The PICA's blending by a constant alpha, which a material's own colours have no part in.
constexpr uint8_t kByConstantAlpha = 12;
constexpr uint8_t kByTheRest = 13;
constexpr uint8_t kAlphaColour = 1U << 3;

// An actor by its place in memory and its kind: who is started may get the place of one just gone.
struct Who {
  const uint8_t *actor;
  int16_t id;
};

struct Newcomer {
  Who who;
  const uint8_t *state; // its draw state
  uint8_t updates;
  bool fadesItself; // the game's own, which goes on with it
  uint8_t length;   // and its own length
  bool hadColour;
};

const void *fadingIn = nullptr;
int32_t watched = 0;
uint32_t alongCount = 0;
uint32_t newCount = 0;
Who along[kMostAlong];
Newcomer newcomers[kMostNew];
alignas(4) uint8_t fadedBlend[kMaterialBlendSize];

template <typename Visit> void eachActor(const void *play, const Visit &visit) {
  for (uint32_t category = 0; category < kActorCatCount; ++category) {
    auto *actor = guest::read<uint8_t *>(play, kPlayActorCtx + kActorCtxLists +
                                                   category * kActorListEntrySize + kActorListHead);
    for (; actor != nullptr; actor = guest::read<uint8_t *>(actor, kActorNext)) {
      visit(actor);
    }
  }
}

Who whoIs(const uint8_t *actor) {
  return {actor, guest::read<int16_t>(actor, kActorId)};
}

bool isHere(const void *play, const Who &who) {
  bool here = false;
  eachActor(play, [&](const uint8_t *actor) {
    here = here || (actor == who.actor && whoIs(actor).id == who.id);
  });
  return here;
}

// Before who is new is looked for, so that nobody is taken for one who has gone.
void forgetTheGone(const void *play) {
  for (uint32_t i = alongCount; i-- > 0;) {
    if (!isHere(play, along[i])) {
      along[i] = along[--alongCount];
    }
  }
  for (uint32_t i = newCount; i-- > 0;) {
    if (!isHere(play, newcomers[i].who)) {
      newcomers[i] = newcomers[--newCount];
    }
  }
}

bool cameAlong(const uint8_t *actor) {
  for (uint32_t i = 0; i < alongCount; ++i) {
    if (along[i].actor == actor) {
      return true;
    }
  }
  return false;
}

uint8_t *drawStateOf(const uint8_t *actor) {
  return guest::read<uint8_t *>(actor, kActorDrawState);
}

Newcomer *started(const uint8_t *actor) {
  for (uint32_t i = 0; i < newCount; ++i) {
    if (newcomers[i].who.actor == actor) {
      return &newcomers[i];
    }
  }
  return nullptr;
}

// The one of `actor`, a new one for who has just been started.
Newcomer *known(const uint8_t *actor) {
  if (Newcomer *const one = started(actor); one != nullptr) {
    return one;
  }
  if (newCount == kMostNew || watched >= kWatched) {
    return nullptr;
  }
  Newcomer &one = newcomers[newCount++];
  const uint8_t *const state = drawStateOf(actor);
  one.who = whoIs(actor);
  one.state = nullptr;
  one.updates = 0;
  one.fadesItself = (guest::read<uint8_t>(actor, kActorDrawFlags) & kActorDrawFades) != 0;
  one.length = guest::read<uint8_t>(actor, kActorFadeLength);
  one.hadColour =
      state != nullptr && (guest::read<uint8_t>(state, kDrawStateColours) & kAlphaColour) != 0;
  return &one;
}

void step(uint8_t *actor) {
  Newcomer *const one = known(actor);
  uint8_t *const state = drawStateOf(actor);
  if (one == nullptr || one->updates > kFadeUpdates || state == nullptr) {
    return;
  }
  const auto flags = guest::read<uint8_t>(actor, kActorDrawFlags);
  ++one->updates;
  one->state = state;
  if (one->updates > kFadeUpdates) {
    // The last draw was whole, which left the materials as they were.
    guest::write<uint8_t>(actor, kActorFadeHeld, 0);
    if (one->fadesItself) {
      guest::write(actor, kActorFadeLength, one->length);
      guest::write(actor, kActorFade, one->length != 0 ? one->length : kGameLength);
      return;
    }
    guest::write(actor, kActorDrawFlags, static_cast<uint8_t>(flags & ~kActorDrawFades));
    if (!one->hadColour) {
      const auto colours = guest::read<uint8_t>(state, kDrawStateColours);
      guest::write(state, kDrawStateColours, static_cast<uint8_t>(colours & ~kAlphaColour));
    }
    return;
  }
  guest::write(actor, kActorDrawFlags, static_cast<uint8_t>(flags | kActorDrawFades));
  guest::write(actor, kActorFade, one->updates);
  guest::write(actor, kActorFadeLength, kFadeUpdates);
  // Else the game's own count takes one who is in view as whole.
  guest::write<uint8_t>(actor, kActorFadeHeld, 1);
}

} // namespace

void beginTownFade(void *play) {
  fadingIn = play;
  watched = 0;
  alongCount = 0;
  newCount = 0;
  eachActor(play, [](const uint8_t *actor) {
    if (alongCount < kMostAlong) {
      along[alongCount++] = whoIs(actor);
    }
  });
}

void stepTownFade(void *play) {
  if (fadingIn != play) {
    fadingIn = nullptr;
    return;
  }
  forgetTheGone(play);
  eachActor(play, [](uint8_t *actor) {
    if (!cameAlong(actor)) {
      step(actor);
    }
  });
  if (++watched > kWatched + kFadeUpdates) {
    fadingIn = nullptr;
  }
}

void drawActor(void *play, void *actor) {
  const Newcomer *const one = fadingIn == play ? started(static_cast<uint8_t *>(actor)) : nullptr;
  const auto flags = guest::read<uint32_t>(actor, kActorFlags);
  if (one == nullptr || one->updates > kFadeUpdates || (flags & kActorFlagDrawnWhole) == 0) {
    drawActorGame(play, actor);
    return;
  }
  guest::write(actor, kActorFlags, flags & ~static_cast<uint32_t>(kActorFlagDrawnWhole));
  drawActorGame(play, actor);
  guest::write(actor, kActorFlags,
               guest::read<uint32_t>(actor, kActorFlags) | kActorFlagDrawnWhole);
}

const void *materialBlend(bool blends, const void *blend, const void *drawer) {
  if (fadingIn == nullptr || blends) {
    return blend;
  }
  const auto *const state = guest::read<const uint8_t *>(drawer, kMaterialDrawerState);
  for (uint32_t i = 0; i < newCount; ++i) {
    const Newcomer &one = newcomers[i];
    if (one.state != state || one.updates >= kFadeUpdates) {
      continue;
    }
    guest::write<uint8_t>(fadedBlend, kMaterialBlendOn, 1);
    for (uint32_t part = 0; part < 2; ++part) { // colour, alpha
      guest::write(fadedBlend, kMaterialBlendSource + part * 2, kByConstantAlpha);
      guest::write(fadedBlend, kMaterialBlendSource + part * 2 + 1, kByTheRest);
      guest::write<uint8_t>(fadedBlend, kMaterialBlendEquation + part, 0);
    }
    const uint32_t alpha = one.updates * 255U / kFadeUpdates;
    guest::write(fadedBlend, kMaterialBlendColour, alpha << 24U);
    return fadedBlend;
  }
  return blend;
}

} // namespace z3dmods::mm3d
