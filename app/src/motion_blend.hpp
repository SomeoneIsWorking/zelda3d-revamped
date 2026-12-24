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

// An eye and what it looks at.
struct Look {
  Vec3 eye{};
  Vec3 at{};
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
// in-between.
[[nodiscard]] inline Look blendCarried(const Look &from, const Look &to, const Moved &body,
                                       float t) {
  struct Turn {
    float yaw;
    float pitch;
    float reach;
    // The eye before the body, not yet turned by the yaw.
    Vec3 eye;
  };
  const auto turnOf = [](const Look &look, const Vec3 &stand) {
    const Vec3 way{look.at[0] - look.eye[0], look.at[1] - look.eye[1], look.at[2] - look.eye[2]};
    const Vec3 off{look.eye[0] - stand[0], look.eye[1] - stand[1], look.eye[2] - stand[2]};
    const float yaw = std::atan2(way[0], way[2]);
    const float cosYaw = std::cos(yaw);
    const float sinYaw = std::sin(yaw);
    return Turn{
        .yaw = yaw,
        .pitch = std::atan2(-way[1], std::hypot(way[0], way[2])),
        .reach = std::hypot(way[0], way[1], way[2]),
        .eye = {cosYaw * off[0] - sinYaw * off[2], off[1], sinYaw * off[0] + cosYaw * off[2]}};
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
  const float back = (t - 1.0F) * tip / 2.0F;
  const float up = b.eye[1] - a.eye[1];
  const float ahead = b.eye[2] - a.eye[2];
  const Vec3 eye{lerp(a.eye[0], b.eye[0], t),
                 a.eye[1] + share * (std::cos(back) * up - std::sin(back) * ahead),
                 a.eye[2] + share * (std::sin(back) * up + std::cos(back) * ahead)};
  const Vec3 stand = lerp(body.from, body.to, t);
  const float cosYaw = std::cos(yaw);
  const float sinYaw = std::sin(yaw);
  const float reach = lerp(a.reach, b.reach, t);
  Look out;
  out.eye = {stand[0] + cosYaw * eye[0] + sinYaw * eye[2], stand[1] + eye[1],
             stand[2] - sinYaw * eye[0] + cosYaw * eye[2]};
  out.at = {out.eye[0] + reach * std::cos(pitch) * sinYaw, out.eye[1] - reach * std::sin(pitch),
            out.eye[2] + reach * std::cos(pitch) * cosYaw};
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
