// The Great Fairy's Mask's hair, our own motion in place of the game's: three strands of two
// segments that hang, trail and swing. The game keeps each segment as a heading and a pitch with
// narrow limits, which makes the strands stiff, and it steps them in the draw, so an in-between
// picture (docs/plans/replay-interpolation.md) stepped them once more from a head halfway.
// Here a real draw steps them once, and an in-between draws each segment on the way from the step
// before to this one. RE: decomp/mm3d docs/player_draw.md, "The Great Fairy's Mask".
#include "../common/guest.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

constexpr int kStrands = 3;
constexpr int kSegments = 2;

struct Vec {
  float x, y, z;
};

constexpr Vec operator+(Vec a, Vec b) {
  return {a.x + b.x, a.y + b.y, a.z + b.z};
}
constexpr Vec operator-(Vec a, Vec b) {
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}
constexpr Vec operator*(Vec a, float by) {
  return {a.x * by, a.y * by, a.z * by};
}
constexpr float dot(Vec a, Vec b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

float root(float value) {
  float result = 0.0F;
  __asm__("vsqrt.f32 %0, %1" : "=t"(result) : "t"(value));
  return result;
}

// Of length 1; `otherwise` for one too short to have a direction.
Vec unit(Vec a, Vec otherwise) {
  const float square = dot(a, a);
  return square > 1.0e-6F ? a * (1.0F / root(square)) : otherwise;
}

// A strand's root on the head, and the side it hangs on, which it leaves by little. The head's x is
// forward, its y down, its z across.
struct Root {
  Vec at;
  Vec side;
};
constexpr Root kRoots[kStrands] = {
    {{174.0F, -1269.0F, -1.0F}, {-1.0F, 0.0F, 0.0F}},
    {{401.0F, -729.0F, -701.0F}, {0.0F, 0.0F, -1.0F}},
    {{401.0F, -729.0F, 699.0F}, {0.0F, 0.0F, 1.0F}},
};
// The game's lengths, in the world's units, and the second's place along the first in the model's.
constexpr float kLength[kSegments] = {16.8F, 30.0F};
constexpr float kFirstLengthOfModel = 1680.0F;

// Units a tick, a tick.
constexpr float kGravity = 1.1F;
// What is left of a segment's speed after a tick: the air, which lays the hair back as Link runs.
constexpr float kKept = 0.88F;
// How much of the way it grows is in a segment's, and the cosine of the most it bends from that.
constexpr float kSpring[kSegments] = {0.10F, 0.06F};
constexpr float kMostBend[kSegments] = {0.50F, 0.42F};
constexpr float kInward = 0.10F;
// The way the hair grows, which its springs pull to, and the least of a segment that lies back from
// the head: Link's cap, his shield and his back are below.
constexpr Vec kGrowth = {-0.75F, 0.66F, 0.0F};
constexpr float kLeastBack = 0.25F;
// A strand's end stays this far over the ground Link stands on.
constexpr float kOverGround = 3.0F;
// Near a stray fairy the hair floats: a slow wave, up and down.
constexpr float kFloatWave = 0.25F;
constexpr int kFloatTicks = 64;
// The head went somewhere else.
constexpr float kFarthest = 150.0F;

struct Strand {
  Vec end[kSegments];
  Vec speed[kSegments];
  Vec way[kSegments];
  Vec wayBefore[kSegments];
};
Strand strands[kStrands];
Vec headWas;
// Straight back from the head, as the model has the hair: this step's and the one's before.
Vec back;
Vec backBefore;
int32_t steppedAt = 0;
bool grown = false;

struct Matrix {
  float m[3][4];
  [[nodiscard]] Vec column(int i) const {
    return {m[0][i], m[1][i], m[2][i]};
  }
  void setColumn(int i, Vec to) {
    m[0][i] = to.x;
    m[1][i] = to.y;
    m[2][i] = to.z;
  }
  [[nodiscard]] Vec turned(Vec a) const {
    return column(0) * a.x + column(1) * a.y + column(2) * a.z;
  }
};

struct Head {
  const Matrix &matrix;
  Vec back;
  Vec growth;
  float ground;
};

void grow(const Head &head) {
  for (int s = 0; s < kStrands; ++s) {
    Vec from = head.matrix.turned(kRoots[s].at) + head.matrix.column(3);
    for (int i = 0; i < kSegments; ++i) {
      from = from + head.growth * kLength[i];
      strands[s].end[i] = from;
      strands[s].speed[i] = {};
      strands[s].way[i] = head.growth;
      strands[s].wayBefore[i] = head.growth;
    }
  }
  back = head.back;
  grown = true;
}

// Turned towards `wanted` until at least `least` of it lies that way.
Vec atLeast(Vec way, Vec wanted, float least) {
  const float has = dot(way, wanted);
  if (has >= least) {
    return way;
  }
  const Vec aside = unit(way - wanted * has, {});
  return aside * root(1.0F - least * least) + wanted * least;
}

void step(const Head &head, bool floats, int32_t tick) {
  backBefore = back;
  back = head.back;
  for (int s = 0; s < kStrands; ++s) {
    Strand &strand = strands[s];
    Vec from = head.matrix.turned(kRoots[s].at) + head.matrix.column(3);
    Vec along = head.growth;
    const Vec side = unit(head.matrix.turned(kRoots[s].side), head.back);
    float pull = -kGravity;
    if (floats) {
      const int32_t at = (tick + s * 11) % kFloatTicks;
      const int32_t half = kFloatTicks / 2;
      const int32_t up = at < half ? at : kFloatTicks - at;
      pull = kFloatWave * (2.0F * static_cast<float>(up) / static_cast<float>(half) - 1.0F);
    }
    for (int i = 0; i < kSegments; ++i) {
      strand.wayBefore[i] = strand.way[i];
      Vec to = strand.end[i] + strand.speed[i];
      to.y += pull;
      Vec way = unit(unit(to - from, along) + along * kSpring[i], along);
      way = atLeast(way, along, kMostBend[i]);
      way = atLeast(way, side, -kInward);
      way = atLeast(way, head.back, kLeastBack);
      const float low = (head.ground + kOverGround - from.y) / kLength[i];
      if (low < 0.95F) {
        way = atLeast(way, {0.0F, 1.0F, 0.0F}, low);
      }
      strand.way[i] = way;
      to = from + way * kLength[i];
      strand.speed[i] = (to - strand.end[i]) * kKept;
      strand.end[i] = to;
      from = to;
      along = way;
    }
  }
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
      Vec at = strands[s].end[i];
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
  const Head head{.matrix = *matrix,
                  .back = unit(matrix->column(0) * -1.0F, {0.0F, 0.0F, 1.0F}),
                  .growth = unit(matrix->turned(kGrowth), {0.0F, -1.0F, 0.0F}),
                  .ground = guest::read<float>(player, kActorWorld + sizeof(float))};
  const Vec moved = matrix->column(3) - headWas;
  headWas = matrix->column(3);
  // Since it was last worn, or since the head was here.
  const bool anew = !grown || static_cast<uint32_t>(tick - steppedAt) > 2U ||
                    dot(moved, moved) > kFarthest * kFarthest;
  if (anew) {
    grow(head);
  }
  const bool floats = (guest::read<uint8_t>(play, kPlayStrayFairyNear) & kStrayFairyNear) != 0;
  step(head, floats, tick);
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
  const Strand &strand = strands[kStrandOf[(bone - 1) / kSegments]];
  const int segment = (bone - 1) % kSegments;
  const float t = 1.0F + slotLink().draw_fraction;
  const auto now = [t](Vec before, Vec after) {
    return unit(before + (after - before) * t, after);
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
