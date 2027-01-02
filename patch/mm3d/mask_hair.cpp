// The Great Fairy's Mask's hair, our own motion (hair_swing.hpp) in place of the game's: that keeps
// each segment as a heading and a pitch with narrow limits about the way Link faces, which makes
// the strands stiff, and steps them in the draw, so an in-between picture
// (docs/plans/replay-interpolation.md) stepped them once more from a head halfway. Here a tick's
// first draw steps them, and an in-between draws each segment on the way from the step before to
// this one. RE: decomp/mm3d docs/player_draw.md, "The Great Fairy's Mask".
#include "../common/guest.hpp"
#include "hair_swing.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using hair::dot;
using hair::kSegments;
using hair::kStrands;
using hair::Matrix;
using hair::Vec;
using hair::operator+;
using hair::operator-;
using hair::operator*;

// The second segment's place along the first, in the model's units.
constexpr float kFirstLengthOfModel = 1680.0F;
// Near a stray fairy the hair floats: a slow wave, up and down.
constexpr float kFloatWave = 0.25F;
constexpr int kFloatTicks = 64;
// The head went somewhere else.
constexpr float kFarthest = 150.0F;

hair::Hair swing;
Vec headWas;
// Straight back from the head, as the model has the hair: this tick's and the one's before.
Vec back;
Vec backBefore;
int32_t steppedAt = 0;
bool grown = false;

// A strand's weight; `floats` near a stray fairy.
float weight(int strand, bool floats, int32_t tick) {
  if (!floats) {
    return -hair::kGravity;
  }
  const int32_t at = (tick + strand * 11) % kFloatTicks;
  const int32_t half = kFloatTicks / 2;
  const int32_t up = at < half ? at : kFloatTicks - at;
  return kFloatWave * (2.0F * static_cast<float>(up) / static_cast<float>(half) - 1.0F);
}

float chance() {
  static uint32_t seed = 1;
  seed = seed * 1664525U + 1013904223U;
  return static_cast<float>(seed >> 16) / 65536.0F;
}

// The glitter off the strands near a stray fairy, as the game sheds it.
void glitter(void *play, int32_t tick) {
  using SpawnFn =
      void (*)(void *play, const Vec *at, const Vec *speed, const Vec *change,
               const uint32_t *colour, const uint32_t *edge, int32_t scale, int32_t life);
  constexpr uint32_t kColour = 0x006464FA;
  constexpr uint32_t kEdge = 0x00640000;
  for (int s = 0; s < kStrands; ++s) {
    for (int i = 0; i < kSegments; ++i) {
      if ((tick + s + i) % 3 != 0) {
        continue;
      }
      const float sideX = chance() < 0.5F ? -1.0F : 1.0F;
      const float sideZ = chance() < 0.5F ? -1.0F : 1.0F;
      const Vec speed = {sideX * (0.1F + 0.2F * chance()), -0.1F + 0.07F * chance(),
                         sideZ * (0.1F + 0.2F * chance())};
      const Vec change = {sideX * 0.1F * chance(), 0.04F + 0.1F * chance(),
                          sideZ * 0.1F * chance()};
      Vec at = swing.strand(s).at[i];
      at.y += 15.0F * chance();
      guest::function<SpawnFn>(kEffectSsKiraKiraSpawnDispersed)(play, &at, &speed, &change,
                                                                &kColour, &kEdge, -50, 11);
    }
  }
}

} // namespace

// Player_UpdateFairyHair, from the player's draw with the head's matrix.
extern "C" void fairyHair(void *play, void *player, const Matrix *matrix) {
  using CheckFn = uint32_t (*)(void *play, int32_t what);
  if (slotLink().draw_fraction < 0.0F ||
      guest::function<CheckFn>(kPlayPlayerCheck)(play, kPlayerCheckHairStill) != 0) {
    return;
  }
  const auto tick = guest::read<int32_t>(play, kPlayFrames);
  const Vec now = matrix->column(3);
  const Vec moved = now - headWas;
  // Since it was last worn, or since the head was here.
  const bool anew = !grown || static_cast<uint32_t>(tick - steppedAt) > 2U ||
                    dot(moved, moved) > kFarthest * kFarthest;
  // A tick drawn again has been stepped.
  if (!anew && tick == steppedAt) {
    return;
  }
  headWas = now;
  const Vec straight = hair::unit(matrix->column(0) * -1.0F, {0.0F, 0.0F, 1.0F});
  if (anew) {
    swing.hang(*matrix);
    back = straight;
    grown = true;
  }
  backBefore = back;
  back = straight;
  const bool floats = (guest::read<uint8_t>(play, kPlayStrayFairyNear) & kStrayFairyNear) != 0;
  const float pull[kStrands] = {weight(0, floats, tick), weight(1, floats, tick),
                                weight(2, floats, tick)};
  swing.step(*matrix, pull, guest::read<float>(player, kActorWorld + sizeof(float)));
  if (floats) {
    glitter(play, tick);
  }
  steppedAt = tick;
}

// The mask model's hook for each bone as it is placed: `matrix` is its parent's.
extern "C" void fairyHairBone(void * /*hook*/, int32_t bone, Matrix *matrix) {
  // Two bones a strand from bone 1 on: the back's, the right's and the left's.
  constexpr int kStrandOf[kStrands] = {0, 2, 1};
  if (bone < 1 || bone > kStrands * kSegments || !grown) {
    return;
  }
  const hair::Strand &strand = swing.strand(kStrandOf[(bone - 1) / kSegments]);
  const int segment = (bone - 1) % kSegments;
  const float t = 1.0F + slotLink().draw_fraction;
  const auto now = [t](Vec before, Vec after) {
    return hair::unit(before + (after - before) * t, after);
  };
  const Vec way = now(strand.wayBefore[segment], strand.way[segment]);
  // The model is drawn with each segment straight on from the one before, the first straight back.
  const Vec straight =
      segment == 0 ? now(backBefore, back) : now(strand.wayBefore[0], strand.way[0]);
  if (segment > 0) {
    matrix->setColumn(3, matrix->turned({kFirstLengthOfModel, 0.0F, 0.0F}) + matrix->column(3));
  }
  // The shortest turn from there to where the segment swung.
  const Vec axis = {straight.y * way.z - straight.z * way.y,
                    straight.z * way.x - straight.x * way.z,
                    straight.x * way.y - straight.y * way.x};
  const float cosine = dot(straight, way);
  // Straight back has no shortest turn.
  if (cosine < -0.999F) {
    return;
  }
  const float share = 1.0F / (1.0F + cosine);
  for (int i = 0; i < 3; ++i) {
    const Vec a = matrix->column(i);
    const Vec across = {axis.y * a.z - axis.z * a.y, axis.z * a.x - axis.x * a.z,
                        axis.x * a.y - axis.y * a.x};
    matrix->setColumn(i, a * cosine + across + axis * (dot(axis, a) * share));
  }
}

} // namespace z3dmods::mm3d
