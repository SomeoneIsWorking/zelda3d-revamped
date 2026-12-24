// The blends of frame interpolation's motion tracks, one of each
// (docs/plans/replay-interpolation.md).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace z3d::app {

using Vec3 = std::array<float, 3>;
using Vec3s = std::array<int16_t, 3>;

[[nodiscard]] inline float lerp(float from, float to, float t) {
  return from + (to - from) * t;
}

[[nodiscard]] inline Vec3 lerp(const Vec3 &from, const Vec3 &to, float t) {
  Vec3 out{};
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = lerp(from[i], to[i], t);
  }
  return out;
}

// A colour channel or other 0-255 value, rounded.
[[nodiscard]] inline uint8_t lerpByte(uint8_t from, uint8_t to, float t) {
  return static_cast<uint8_t>(
      std::lround(lerp(static_cast<float>(from), static_cast<float>(to), t)));
}

// A signed 8-bit level, rounded.
[[nodiscard]] inline int8_t lerpSignedByte(int8_t from, int8_t to, float t) {
  return static_cast<int8_t>(
      std::lround(lerp(static_cast<float>(from), static_cast<float>(to), t)));
}

// A signed 16-bit level, rounded.
[[nodiscard]] inline int16_t lerpShort(int16_t from, int16_t to, float t) {
  return static_cast<int16_t>(
      std::lround(lerp(static_cast<float>(from), static_cast<float>(to), t)));
}

// A binary angle (0x10000 a turn) the short way round.
[[nodiscard]] inline int16_t lerpAngle(int16_t from, int16_t to, float t) {
  const auto delta = static_cast<int16_t>(static_cast<uint16_t>(to) - static_cast<uint16_t>(from));
  return static_cast<int16_t>(
      static_cast<uint16_t>(from) +
      static_cast<uint16_t>(static_cast<int32_t>(static_cast<float>(delta) * t)));
}

// An 8-bit turn (0x100 a turn) the short way round, rounded.
[[nodiscard]] inline uint8_t lerpTurn8(uint8_t from, uint8_t to, float t) {
  const auto delta = static_cast<int8_t>(static_cast<uint8_t>(to - from));
  return static_cast<uint8_t>(from + std::lround(static_cast<float>(delta) * t));
}

[[nodiscard]] inline Vec3s lerpAngles(const Vec3s &from, const Vec3s &to, float t) {
  Vec3s out{};
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = lerpAngle(from[i], to[i], t);
  }
  return out;
}

// An eye orbiting its at: the at straight, the eye's offset from it turned the short way with its
// length blended, so a camera turned between two ticks stays on its orbit instead of cutting the
// chord toward the at.
[[nodiscard]] inline Vec3 blendOrbit(const Vec3 &fromAt, const Vec3 &fromEye, const Vec3 &toAt,
                                     const Vec3 &toEye, float t) {
  const Vec3 at = lerp(fromAt, toAt, t);
  Vec3 a{};
  Vec3 b{};
  for (std::size_t i = 0; i < a.size(); ++i) {
    a[i] = fromEye[i] - fromAt[i];
    b[i] = toEye[i] - toAt[i];
  }
  const float lengthA = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  const float lengthB = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
  if (lengthA <= 0.0F || lengthB <= 0.0F) {
    return lerp(fromEye, toEye, t);
  }
  const float dot =
      std::clamp((a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) / (lengthA * lengthB), -1.0F, 1.0F);
  const float theta = std::acos(dot);
  // Nearly the same way, or opposite ways with no short way round: straight.
  if (theta < 1e-4F || theta > 3.1415F) {
    return lerp(fromEye, toEye, t);
  }
  const float sinTheta = std::sin(theta);
  const float wa = std::sin((1.0F - t) * theta) / (sinTheta * lengthA);
  const float wb = std::sin(t * theta) / (sinTheta * lengthB);
  const float length = lerp(lengthA, lengthB, t);
  Vec3 out{};
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = at[i] + (wa * a[i] + wb * b[i]) * length;
  }
  return out;
}

[[nodiscard]] inline Vec3 sub(const Vec3 &a, const Vec3 &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

[[nodiscard]] inline Vec3 add(const Vec3 &a, const Vec3 &b) {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

// Turned by `yaw` about the upright axis, from ahead (+z) to +x.
[[nodiscard]] inline Vec3 yawed(const Vec3 &v, float yaw) {
  const float cosine = std::cos(yaw);
  const float sine = std::sin(yaw);
  return {cosine * v[0] + sine * v[2], v[1], cosine * v[2] - sine * v[0]};
}

// Turned by `pitch` about the x axis, from ahead (+z) down.
[[nodiscard]] inline Vec3 pitched(const Vec3 &v, float pitch) {
  const float cosine = std::cos(pitch);
  const float sine = std::sin(pitch);
  return {v[0], cosine * v[1] - sine * v[2], sine * v[1] + cosine * v[2]};
}

// An eye, what it looks at and the way up in its picture.
struct Look {
  Vec3 eye{};
  Vec3 at{};
  Vec3 up{};
};

// Where an actor stood at two ticks.
struct Moved {
  Vec3 from{};
  Vec3 to{};
};

// The look of a head on a turning `body`: the body goes straight and turns by the look's yaw about
// its own upright axis, and its upper part tips by the look's pitch about a joint of its own, so
// the eye runs on an arc that all the body draws runs on too. A straight or orbiting eye would
// leave the arc between the ticks, and what the body holds before the eye would jump on every
// in-between; an up blended straight would tilt the picture where the look turns both ways at once.
[[nodiscard]] inline Look blendCarried(const Look &from, const Look &to, const Moved &body,
                                       float t) {
  struct Turn {
    float yaw;
    float pitch;
    float reach;
    Vec3 eye; // from where the body stands, without the yaw
    Vec3 up;  // without the yaw and the pitch
  };
  const auto turnOf = [](const Look &look, const Vec3 &stand) {
    const Vec3 way = sub(look.at, look.eye);
    const float yaw = std::atan2(way[0], way[2]);
    const float pitch = std::atan2(-way[1], std::hypot(way[0], way[2]));
    return Turn{.yaw = yaw,
                .pitch = pitch,
                .reach = std::hypot(way[0], way[1], way[2]),
                .eye = yawed(sub(look.eye, stand), -yaw),
                .up = pitched(yawed(look.up, -yaw), -pitch)};
  };
  constexpr float kTurn = 6.2831853F;
  const Turn a = turnOf(from, body.from);
  const Turn b = turnOf(to, body.to);
  const float yaw = a.yaw + std::remainder(b.yaw - a.yaw, kTurn) * t;
  const float tip = b.pitch - a.pitch;
  const float pitch = a.pitch + tip * t;
  // The way along the arc the pitch turns the eye on: the chord's own, shorter and turned back.
  const float half = std::sin(tip / 2.0F);
  const float share = std::fabs(half) < 1e-5F ? t : std::sin(tip * t / 2.0F) / half;
  const Vec3 chord = pitched(sub(b.eye, a.eye), (t - 1.0F) * tip / 2.0F);
  const Vec3 eye{lerp(a.eye[0], b.eye[0], t), a.eye[1] + share * chord[1],
                 a.eye[2] + share * chord[2]};
  Look out;
  out.eye = add(lerp(body.from, body.to, t), yawed(eye, yaw));
  out.at = add(out.eye, yawed(pitched({0.0F, 0.0F, lerp(a.reach, b.reach, t)}, pitch), yaw));
  out.up = yawed(pitched(lerp(a.up, b.up, t), pitch), yaw);
  return out;
}

// A 3x4 matrix, rows of rotation with the translation last: the game's MTX34.
using Mtx34 = std::array<float, 12>;

// The rotation slerped the short way and the translation straight; the rotation comes back
// orthonormal.
[[nodiscard]] inline Mtx34 blendRigid(const Mtx34 &from, const Mtx34 &to, float t) {
  using Quat = std::array<float, 4>; // x, y, z, w
  const auto toQuat = [](const Mtx34 &m) {
    const float r00 = m[0], r01 = m[1], r02 = m[2];
    const float r10 = m[4], r11 = m[5], r12 = m[6];
    const float r20 = m[8], r21 = m[9], r22 = m[10];
    Quat q{};
    const float trace = r00 + r11 + r22;
    if (trace > 0.0F) {
      const float s = std::sqrt(trace + 1.0F) * 2.0F;
      q = {(r21 - r12) / s, (r02 - r20) / s, (r10 - r01) / s, 0.25F * s};
    } else if (r00 > r11 && r00 > r22) {
      const float s = std::sqrt(1.0F + r00 - r11 - r22) * 2.0F;
      q = {0.25F * s, (r01 + r10) / s, (r02 + r20) / s, (r21 - r12) / s};
    } else if (r11 > r22) {
      const float s = std::sqrt(1.0F + r11 - r00 - r22) * 2.0F;
      q = {(r01 + r10) / s, 0.25F * s, (r12 + r21) / s, (r02 - r20) / s};
    } else {
      const float s = std::sqrt(1.0F + r22 - r00 - r11) * 2.0F;
      q = {(r02 + r20) / s, (r12 + r21) / s, 0.25F * s, (r10 - r01) / s};
    }
    return q;
  };
  const Quat a = toQuat(from);
  Quat b = toQuat(to);
  float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
  if (dot < 0.0F) {
    for (float &c : b) {
      c = -c;
    }
    dot = -dot;
  }
  Quat q{};
  if (dot > 0.9995F) {
    for (std::size_t i = 0; i < q.size(); ++i) {
      q[i] = lerp(a[i], b[i], t);
    }
  } else {
    const float theta = std::acos(dot);
    const float sinTheta = std::sin(theta);
    const float wa = std::sin((1.0F - t) * theta) / sinTheta;
    const float wb = std::sin(t * theta) / sinTheta;
    for (std::size_t i = 0; i < q.size(); ++i) {
      q[i] = wa * a[i] + wb * b[i];
    }
  }
  const float norm = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  for (float &c : q) {
    c /= norm;
  }
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  return Mtx34{
      1.0F - 2.0F * (y * y + z * z), 2.0F * (x * y - z * w),        2.0F * (x * z + y * w),
      lerp(from[3], to[3], t),       2.0F * (x * y + z * w),        1.0F - 2.0F * (x * x + z * z),
      2.0F * (y * z - x * w),        lerp(from[7], to[7], t),       2.0F * (x * z - y * w),
      2.0F * (y * z + x * w),        1.0F - 2.0F * (x * x + y * y), lerp(from[11], to[11], t)};
}

} // namespace z3d::app
