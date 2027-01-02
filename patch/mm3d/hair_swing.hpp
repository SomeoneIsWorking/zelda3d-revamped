// The motion of the Great Fairy's Mask's hair (mask_hair.cpp): strands of two weights that hang
// from the head. They know where they are fixed, their weight, the air and what of Link is in the
// way, and not which way he faces: as he circles they lag behind him and swing out.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d::hair {

inline constexpr int kStrands = 3;
inline constexpr int kSegments = 2;
// The game's lengths, in the world's units.
inline constexpr float kLength[kSegments] = {16.8F, 30.0F};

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
constexpr Vec between(Vec a, Vec b, float t) {
  return a + (b - a) * t;
}

inline float root(float value) {
#ifdef __arm__
  float result = 0.0F;
  __asm__("vsqrt.f32 %0, %1" : "=t"(result) : "t"(value));
  return result;
#else
  return __builtin_sqrtf(value);
#endif
}

// Of length 1; `otherwise` for one too short to have a direction.
inline Vec unit(Vec a, Vec otherwise) {
  const float square = dot(a, a);
  return square > 1.0e-6F ? a * (1.0F / root(square)) : otherwise;
}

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

// Where a strand is fixed on the head, and the way out of the skull there, which a strand cannot
// point into. The head's x is forward, its y down, its z across.
struct Root {
  Vec at;
  Vec out;
};
inline constexpr Root kRoots[kStrands] = {
    {{174.0F, -1269.0F, -1.0F}, {-0.77F, -0.64F, 0.0F}},
    {{401.0F, -729.0F, -701.0F}, {-0.25F, -0.05F, -0.97F}},
    {{401.0F, -729.0F, 699.0F}, {-0.25F, -0.05F, 0.97F}},
};

// A tick is stepped in this many parts, the head moved along between them.
inline constexpr int kParts = 4;
inline constexpr float kPart = 1.0F / static_cast<float>(kParts);
inline constexpr int kRounds = 3;
// Units a tick, a tick; and the share of its speed the air takes from a weight a tick, which lays
// the hair back as Link runs and lets it swing out.
inline constexpr float kGravity = 0.70F;
inline constexpr float kAir = 0.085F;
// The share of its speed past the head's that a weight loses a tick, which ends its swinging.
inline constexpr float kFriction = 0.12F;
// How much of the way from a straight strand its end goes back a tick.
inline constexpr float kStraighten = 0.05F;
// Link's trunk with what he has on his back: how far down from the neck, how far behind it, how
// wide.
inline constexpr float kTrunkDown = 24.0F;
inline constexpr float kTrunkBehind = 1.5F;
inline constexpr float kTrunkWide = 7.0F;
// A strand's end stays this far over the ground Link stands on.
inline constexpr float kOverGround = 3.0F;
// An end on the ground drags: the share of its speed it loses a tick. It slips, this share of the
// way a tick, to where it lies this far behind Link's neck.
inline constexpr float kDrag = 0.45F;
inline constexpr float kSlip = 0.05F;
inline constexpr float kLiesBehind = 20.0F;

struct Strand {
  Vec at[kSegments];
  Vec was[kSegments];
  Vec way[kSegments];
  Vec wayBefore[kSegments];
};

class Hair {
public:
  [[nodiscard]] const Strand &strand(int index) const {
    return strands_[index];
  }

  // Hanging at rest from the head at `head`.
  void hang(const Matrix &head) {
    for (int s = 0; s < kStrands; ++s) {
      const Vec out = unit(head.turned(kRoots[s].out), {0.0F, 1.0F, 0.0F});
      const Vec way = clear({0.0F, -1.0F, 0.0F}, out);
      Vec from = head.turned(kRoots[s].at) + head.column(3);
      for (int i = 0; i < kSegments; ++i) {
        from = from + way * kLength[i];
        strands_[s].at[i] = strands_[s].was[i] = from;
        strands_[s].way[i] = strands_[s].wayBefore[i] = way;
      }
    }
    head_ = head;
  }

  // A tick, in which the head went to `head`; `pull` is each strand's weight.
  void step(const Matrix &head, const float (&pull)[kStrands], float ground) {
    for (Strand &strand : strands_) {
      for (int i = 0; i < kSegments; ++i) {
        strand.wayBefore[i] = strand.way[i];
      }
    }
    Matrix before = head_;
    for (int part = 1; part <= kParts; ++part) {
      const Matrix now = partway(head, static_cast<float>(part) * kPart);
      for (int s = 0; s < kStrands; ++s) {
        const Vec carried = now.turned(kRoots[s].at) + now.column(3) - before.turned(kRoots[s].at) -
                            before.column(3);
        stepPart(strands_[s], kRoots[s], now, carried, pull[s], ground);
      }
      before = now;
    }
    head_ = head;
  }

private:
  // `way` turned out of what lies behind `out`.
  static Vec clear(Vec way, Vec out) {
    const float into = dot(way, out);
    return into >= 0.0F ? way : unit(way - out * into, out);
  }

  [[nodiscard]] Matrix partway(const Matrix &head, float t) const {
    Matrix now = head;
    for (int i = 0; i < 4; ++i) {
      now.setColumn(i, between(head_.column(i), head.column(i), t));
    }
    return now;
  }

  // Out of Link's trunk, a rounded column down from the neck.
  static Vec outOfTrunk(Vec at, Vec neck) {
    float down = neck.y - at.y;
    down = down < kTrunkWide ? kTrunkWide : (down > kTrunkDown ? kTrunkDown : down);
    const Vec from = at - Vec{neck.x, neck.y - down, neck.z};
    const float square = dot(from, from);
    if (square >= kTrunkWide * kTrunkWide || square < 1.0e-4F) {
      return at;
    }
    return at + from * (kTrunkWide / root(square) - 1.0F);
  }

  // `carried` is the way the strand's root went.
  static void stepPart(Strand &strand, const Root &root, const Matrix &head, Vec carried,
                       float pull, float ground) {
    const Vec from = head.turned(root.at) + head.column(3);
    const Vec out = unit(head.turned(root.out), {0.0F, 1.0F, 0.0F});
    const Vec back = unit(head.column(0) * -1.0F, {});
    const Vec neck = head.column(3) + Vec{back.x, 0.0F, back.z} * kTrunkBehind;
    float energy = 0.0F;
    for (int i = 0; i < kSegments; ++i) {
      const Vec kept = (strand.at[i] - strand.was[i]) * (1.0F - kAir * kPart);
      const Vec speed = between(kept, carried, kFriction * kPart);
      strand.was[i] = strand.at[i];
      strand.at[i] = strand.at[i] + speed;
      strand.at[i].y += pull * kPart * kPart;
      const Vec past = strand.at[i] - strand.was[i] - carried;
      energy += dot(past, past);
    }
    Vec &joint = strand.at[0];
    Vec &end = strand.at[1];
    const Vec straight = joint + unit(joint - from, out) * kLength[1];
    // Both ways, or it would be a push from nowhere that keeps a strand on the ground going round.
    const Vec bend = (straight - end) * (kStraighten * kPart * 0.5F);
    end = end + bend;
    joint = joint - bend;
    if (strand.was[1].y <= ground + kOverGround + 0.5F) {
      const Vec lies = between(from, head.column(3), 0.3F) + back * kLiesBehind;
      end = between(end, {strand.was[1].x, end.y, strand.was[1].z}, kDrag * kPart);
      end = between(end, {lies.x, end.y, lies.z}, kSlip * kPart);
    }
    for (int round = 0; round < kRounds; ++round) {
      joint = from + clear(unit(joint - from, out), out) * kLength[0];
      const Vec apart = end - joint;
      const Vec off = apart - unit(apart, out) * kLength[1];
      joint = joint + off * 0.5F;
      end = end - off * 0.5F;
      joint = outOfTrunk(joint, neck);
      end = outOfTrunk(end, neck);
      const Vec middle = between(joint, end, 0.5F);
      end = end + (outOfTrunk(middle, neck) - middle) * 2.0F;
      end.y = end.y < ground + kOverGround ? ground + kOverGround : end.y;
    }
    strand.way[0] = clear(unit(joint - from, out), out);
    joint = from + strand.way[0] * kLength[0];
    strand.way[1] = unit(end - joint, strand.way[0]);
    end = joint + strand.way[1] * kLength[1];
    calm(strand, carried, energy);
  }

  // What holds a strand, and what it is pushed out of, turn its speed and add none: pushes out of
  // the trunk would keep it swinging for good.
  static void calm(Strand &strand, Vec carried, float energy) {
    float now = 0.0F;
    for (int i = 0; i < kSegments; ++i) {
      const Vec past = strand.at[i] - strand.was[i] - carried;
      now += dot(past, past);
    }
    if (now <= energy) {
      return;
    }
    const float share = root(energy / now);
    for (int i = 0; i < kSegments; ++i) {
      const Vec past = strand.at[i] - strand.was[i] - carried;
      strand.was[i] = strand.at[i] - carried - past * share;
    }
  }

  Strand strands_[kStrands]{};
  Matrix head_{};
};

} // namespace z3dmods::mm3d::hair
