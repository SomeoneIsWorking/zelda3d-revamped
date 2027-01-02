// The motion of the Great Fairy's Mask's hair (mask_hair.cpp): three strands of two segments that
// hang together behind Link. They keep their own way in the world, so they lag as he turns and come
// after him, lie back in the wind as he runs, and never get over his head or around to his face.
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

// Where a strand is fixed on the head, in the head's own units. Its x is forward, its y down, its z
// across.
inline constexpr Vec kRoots[kStrands] = {
    {174.0F, -1269.0F, -1.0F}, {401.0F, -729.0F, -701.0F}, {401.0F, -729.0F, 699.0F}};

// How a segment hangs while Link stands: back, down, and to the side for the two at the sides.
struct Hang {
  float back;
  float down;
  float side;
};
inline constexpr Hang kHang[kSegments] = {{0.76F, 0.62F, 0.30F}, {0.50F, 0.84F, 0.26F}};
// A segment is drawn to where it hangs by this share of the way a tick, and loses this share of its
// speed: it lags as Link turns, and sways over a little before it rests. The ends are slower.
inline constexpr float kDraw[kSegments] = {0.17F, 0.10F};
inline constexpr float kLoss[kSegments] = {0.50F, 0.40F};
// The three do not move as one: each strand's share of that.
inline constexpr float kOwn[kStrands] = {0.90F, 1.05F, 1.0F};
// The wind of Link's own way lifts and lays back a segment, for each unit a tick.
inline constexpr float kWind[kSegments] = {0.060F, 0.085F};
inline constexpr float kMostWind = 12.0F;
// How far it gets from where it hangs, and the ends from the first segment: cosines.
inline constexpr float kFarthestOff[kSegments] = {0.64F, 0.45F};
inline constexpr float kMostBend = 0.55F;
// A segment points down by this at least, so that none gets over the head.
inline constexpr float kLeastDown[kSegments] = {0.05F, 0.12F};
// A head that tumbles, as in a roll, takes the hair over with it: from this turn of its up a tick,
// by so much more for each more, and this share of it left a tick later. The hair is then drawn
// harder.
inline constexpr float kTumbleFrom = 0.20F;
inline constexpr float kTumbleBy = 3.0F;
inline constexpr float kTumbleLeft = 0.80F;
inline constexpr float kTumbleDraw[kSegments] = {0.42F, 0.30F};
// Each half of a strand stays this far over the ground Link stands on.
inline constexpr float kOverGround = 3.0F;

struct Strand {
  Vec at[kSegments];
  Vec way[kSegments];
  Vec wayBefore[kSegments];
  Vec speed[kSegments];
};

class Hair {
public:
  [[nodiscard]] const Strand &strand(int index) const {
    return strands_[index];
  }

  // At rest on the head at `head`, behind who faces `facing`.
  void hang(const Matrix &head, Vec facing) {
    for (int s = 0; s < kStrands; ++s) {
      for (int i = 0; i < kSegments; ++i) {
        strands_[s].way[i] = strands_[s].wayBefore[i] = hangs(head, facing, s, i);
        strands_[s].speed[i] = {};
      }
    }
    smoothed_ = {};
    tumble_ = 0.0F;
    upWas_ = upOf(head);
    place(head);
  }

  // A tick without motion.
  void rest() {
    for (Strand &strand : strands_) {
      for (int i = 0; i < kSegments; ++i) {
        strand.wayBefore[i] = strand.way[i];
      }
    }
  }

  // A tick, in which Link went by `moved` and his head to `head`; `lift` is how much each strand
  // floats.
  void step(const Matrix &head, Vec facing, Vec moved, const float (&lift)[kStrands],
            float ground) {
    // A step's bob is not wind.
    smoothed_ = between(smoothed_, moved, 0.35F);
    Vec wind = smoothed_;
    const float square = dot(wind, wind);
    if (square > kMostWind * kMostWind) {
      wind = wind * (kMostWind / root(square));
    }
    stir(head);
    for (int s = 0; s < kStrands; ++s) {
      Strand &strand = strands_[s];
      for (int i = 0; i < kSegments; ++i) {
        const Vec hang = hangs(head, facing, s, i);
        const Vec to = unit(hang - wind * kWind[i] + Vec{0.0F, lift[s], 0.0F}, hang);
        const Vec from = strand.way[i];
        strand.wayBefore[i] = from;
        const Vec speed = strand.speed[i] * (1.0F - kLoss[i]) + (to - from) * (drawn(i) * kOwn[s]);
        Vec way = within(unit(from + speed, hang), hang, kFarthestOff[i]);
        if (i > 0) {
          way = within(way, strand.way[0], kMostBend);
        }
        way = downBy(way, hang, kLeastDown[i] * (1.0F - tumble_) - tumble_);
        strand.way[i] = way;
        strand.speed[i] = way - from;
      }
    }
    place(head);
    for (int s = 0; s < kStrands; ++s) {
      Strand &strand = strands_[s];
      Vec from = head.turned(kRoots[s]) + head.column(3);
      for (int i = 0; i < kSegments; ++i) {
        const float room = (from.y - ground - kOverGround) * (1.0F / kLength[i]);
        const float most = room < -0.9F ? -0.9F : room;
        if (most < 1.0F) {
          strand.way[i] = upTo(strand.way[i], facing * -1.0F, most);
        }
        from = from + strand.way[i] * kLength[i];
        strand.at[i] = from;
      }
    }
  }

private:
  // The model's head has its y down.
  static Vec upOf(const Matrix &head) {
    return unit(head.column(1) * -1.0F, {0.0F, 1.0F, 0.0F});
  }

  // How much the head tumbles, 0 to 1.
  void stir(const Matrix &head) {
    const Vec up = upOf(head);
    const Vec turn = up - upWas_;
    upWas_ = up;
    const float now = (root(dot(turn, turn)) - kTumbleFrom) * kTumbleBy;
    const float left = tumble_ * kTumbleLeft;
    tumble_ = now > left ? now : left;
    tumble_ = tumble_ > 1.0F ? 1.0F : tumble_;
  }

  [[nodiscard]] float drawn(int i) const {
    return kDraw[i] + (kTumbleDraw[i] - kDraw[i]) * tumble_;
  }

  // Where a segment hangs: behind Link and down, and behind a head that tumbles.
  [[nodiscard]] Vec hangs(const Matrix &head, Vec facing, int s, int i) const {
    const Vec left = {facing.z, 0.0F, -facing.x};
    // The head's own across, which a roll leaves where it is.
    const float across = dot(head.column(2), left) < 0.0F ? -1.0F : 1.0F;
    const float side = s == 0 ? 0.0F : (s == 1 ? -across : across);
    const Vec aside = left * (side * kHang[i].side);
    const Vec still = facing * -kHang[i].back + Vec{0.0F, -kHang[i].down, 0.0F} + aside;
    const Vec headBack = unit(head.column(0) * -1.0F, facing * -1.0F);
    const Vec over = headBack * kHang[i].back + upOf(head) * -kHang[i].down + aside;
    return unit(between(still, over, tumble_), {0.0F, -1.0F, 0.0F});
  }

  // `way`, no farther from `about` than `cosine`.
  static Vec within(Vec way, Vec about, float cosine) {
    const float along = dot(way, about);
    if (along >= cosine) {
      return way;
    }
    const Vec off = unit(way - about * along, {0.0F, -1.0F, 0.0F});
    return unit(about * cosine + off * root(1.0F - cosine * cosine), about);
  }

  // `way` raised or lowered until it points down by `down`.
  static Vec turnedTo(Vec way, Vec otherwise, float down) {
    const Vec level = unit({way.x, 0.0F, way.z}, unit({otherwise.x, 0.0F, otherwise.z}, {}));
    return level * root(1.0F - down * down) + Vec{0.0F, -down, 0.0F};
  }

  static Vec downBy(Vec way, Vec otherwise, float least) {
    return -way.y >= least ? way : turnedTo(way, otherwise, least);
  }

  static Vec upTo(Vec way, Vec otherwise, float most) {
    return -way.y <= most ? way : turnedTo(way, otherwise, most);
  }

  void place(const Matrix &head) {
    for (int s = 0; s < kStrands; ++s) {
      Vec from = head.turned(kRoots[s]) + head.column(3);
      for (int i = 0; i < kSegments; ++i) {
        from = from + strands_[s].way[i] * kLength[i];
        strands_[s].at[i] = from;
      }
    }
  }

  Strand strands_[kStrands]{};
  Vec smoothed_{};
  Vec upWas_{0.0F, 1.0F, 0.0F};
  float tumble_ = 0.0F;
};

} // namespace z3dmods::mm3d::hair
