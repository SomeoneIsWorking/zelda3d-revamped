// The Great Fairy's Mask's hair, our own motion (hair_swing.hpp) in place of the game's, which
// steps it in the draw. Here it moves in the update, and a draw places the bones: an in-between
// picture (docs/plans/replay-interpolation.md), each segment on the way from the tick before to
// this one. RE: decomp/mm3d docs/player_draw.md, "The Great Fairy's Mask".
#include "../common/guest.hpp"
#include "hair_swing.hpp"
#include "play_update.hpp"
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
constexpr float kFloatLift = 0.55F;
constexpr float kFloatWave = 0.25F;
constexpr int kFloatTicks = 64;
constexpr float kFarthest = 50.0F;
// Updates without a draw of it until the mask is off.
constexpr uint32_t kNotWorn = 3;

hair::Hair swing;
// The head as it was last drawn, and where it is from Link's own place.
Matrix head;
Vec headOver;
Vec placeWas;
int32_t drawnAt = 0;
bool grown = false;

// How much a strand floats.
float lift(int strand, int32_t tick) {
  const int32_t at = (tick + strand * 11) % kFloatTicks;
  const int32_t half = kFloatTicks / 2;
  const int32_t up = at < half ? at : kFloatTicks - at;
  return kFloatLift +
         kFloatWave * (2.0F * static_cast<float>(up) / static_cast<float>(half) - 1.0F);
}

// The sine of a binary angle, to a thousandth.
float sine(uint16_t angle) {
  const auto signedAngle = static_cast<float>(static_cast<int16_t>(angle)) / 32768.0F; // -1 to 1
  const float size = signedAngle < 0.0F ? -signedAngle : signedAngle;
  const float arch = 4.0F * signedAngle * (1.0F - size);
  const float archSize = arch < 0.0F ? -arch : arch;
  return 0.225F * (arch * archSize - arch) + arch;
}

Vec placeOf(const void *player) {
  const auto at = [player](uint32_t axis) {
    return guest::read<float>(player, kActorWorld + axis * sizeof(float));
  };
  return {at(0), at(1), at(2)};
}

Vec facingOf(const void *player) {
  const auto yaw = guest::read<uint16_t>(player, kActorShape + sizeof(int16_t));
  return hair::unit({sine(yaw), 0.0F, sine(static_cast<uint16_t>(yaw + 0x4000U))},
                    {0.0F, 0.0F, 1.0F});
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

// Player_UpdateFairyHair, from the player's draw with the head's matrix: only whose hair it is and
// where the head is. The hair moves in the update, as an in-between is drawn before its tick is.
extern "C" void fairyHair(void *play, void *player, const Matrix *matrix) {
  if (slotLink().draw_fraction < 0.0F) {
    return;
  }
  head = *matrix;
  drawnAt = guest::read<int32_t>(play, kPlayFrames);
  if (!grown) {
    swing.hang(head, facingOf(player));
    placeWas = placeOf(player);
    headOver = head.column(3) - placeWas;
    grown = true;
  }
}

// After the game's update: the hair's tick.
void moveMaskHair(void *play) {
  using CheckFn = uint32_t (*)(void *play, int32_t what);
  const void *const player = playerOf(play);
  const auto tick = guest::read<int32_t>(play, kPlayFrames);
  // Taken off, or another play state.
  if (player == nullptr || static_cast<uint32_t>(tick - drawnAt) > kNotWorn) {
    grown = false;
  }
  if (!grown) {
    return;
  }
  const Vec place = placeOf(player);
  const Vec moved = place - placeWas;
  placeWas = place;
  if (guest::function<CheckFn>(kPlayPlayerCheck)(play, kPlayerCheckHairStill) != 0) {
    swing.rest();
    return;
  }
  const bool floats = (guest::read<uint8_t>(play, kPlayStrayFairyNear) & kStrayFairyNear) != 0;
  float lifts[kStrands] = {};
  if (floats) {
    for (int s = 0; s < kStrands; ++s) {
      lifts[s] = lift(s, tick);
    }
  }
  // The last draw's head, where Link is now.
  Matrix now = head;
  now.setColumn(3, place + headOver);
  // Put somewhere else he did not run there.
  const bool put = dot(moved, moved) > kFarthest * kFarthest;
  swing.step(now, facingOf(player), put ? Vec{} : moved, lifts, place.y);
  if (floats) {
    glitter(play, tick);
  }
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
  // The model is drawn with each segment along its bone's x, straight on from the one before: from
  // the matrix of this very picture, as an in-between's head is not where a tick's was.
  const Vec straight = hair::unit(matrix->column(0), way);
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
