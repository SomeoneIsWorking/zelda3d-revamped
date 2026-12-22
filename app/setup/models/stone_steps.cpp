#include "models/stone_steps.hpp"

#include "models/stone_flight.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <iterator>
#include <optional>

namespace z3d::setup::stairs {
namespace {

using cmb::Slice;

// Paint saturation up to this reads as grey masonry.
constexpr double kGrey = 0.40;
// Hues (degrees) of beige stone paint; Kakariko's steps are 40. Redder is wood, sand or earth,
// greener is grass.
constexpr double kBeigeFrom = 38.0;
constexpr double kBeigeTo = 60.0;

// A corner of a stone face: its position, how far across it is in tiles, and its v.
struct StoneCorner {
  Vec3 position{};
  double s = 0.0;
  double v = 0.0;
};
using StonePiece = std::vector<StoneCorner>;

// A convex piece cut where s crosses `at`: below and above.
std::pair<StonePiece, StonePiece> cutAt(const StonePiece &corners, double at) {
  StonePiece low;
  StonePiece high;
  for (size_t i = 0; i < corners.size(); ++i) {
    const StoneCorner &a = corners[i];
    const StoneCorner &b = corners[(i + 1) % corners.size()];
    if (a.s <= at + kStoneEpsilon) {
      low.push_back(a);
    }
    if (a.s >= at - kStoneEpsilon) {
      high.push_back(a);
    }
    if ((a.s - at) * (b.s - at) < 0) {
      const double f = (at - a.s) / (b.s - a.s);
      const StoneCorner cut{lerp(a.position, b.position, f), at, a.v + (b.v - a.v) * f};
      low.push_back(cut);
      high.push_back(cut);
    }
  }
  return {std::move(low), std::move(high)};
}

// A face cut at every whole tile across, each piece's s within its tile. `stone` are the corners'
// places in the stone.
std::vector<StonePiece> tiles(const Polygon &corners, const std::vector<Vec2> &stone) {
  StonePiece rest;
  rest.reserve(corners.size());
  for (size_t i = 0; i < corners.size(); ++i) {
    rest.push_back({corners[i], stone[i][0], stone[i][1]});
  }
  const auto [least, most] = std::ranges::minmax_element(rest, {}, &StoneCorner::s);
  const double last = std::ceil(most->s - kStoneEpsilon);
  std::vector<StonePiece> out;
  const double first = std::floor(least->s + kStoneEpsilon) + 1;
  for (int step = 0; first + step < last; ++step) {
    auto [below, above] = cutAt(rest, first + step);
    if (below.size() >= 3) {
      out.push_back(std::move(below));
    }
    rest = std::move(above);
  }
  if (rest.size() >= 3) {
    out.push_back(std::move(rest));
  }
  for (StonePiece &piece : out) {
    const double tile = std::floor(std::ranges::min(piece, {}, &StoneCorner::s).s + kStoneEpsilon);
    for (StoneCorner &corner : piece) {
      corner.s -= tile;
    }
  }
  return out;
}

// The triangle wound counter-clockwise seen from `facing`.
Face wound(const Face &face, const Vec3 &facing) {
  const auto &[a, b, c] = face;
  const Vec3 normal = cross(sub(b.position, a.position), sub(c.position, a.position));
  return dot(normal, facing) < 0 ? Face{a, c, b} : face;
}

// The ramp's own texture coordinates at a curb corner; one above the ramp continues its v up.
Vec2 curbUv(const Ramp &ramp, const Vec3 &point) {
  Vec2 out = ramp.uv(point[0], point[2]);
  const auto d = along(ramp.positions, {ramp.uvs[0][1], ramp.uvs[1][1], ramp.uvs[2][1]});
  if (d && std::fabs((*d)[1]) > kStoneEpsilon) {
    out[1] += (point[1] - ramp.height(point[0], point[2])) / (*d)[1];
  }
  return out;
}

// A flat polygon cut to what the footing covers, a convex outline seen from above.
Polygon clipped(const Polygon &polygon, const Footing &footing) {
  const Polygon &outline = footing.over;
  const double sign = turn(outline) > 0 ? 1 : -1;
  Polygon out = polygon;
  for (size_t i = 0; i < outline.size() && !out.empty(); ++i) {
    const Vec3 &a = outline[i];
    const Vec3 &b = outline[(i + 1) % outline.size()];
    std::vector<double> inward;
    for (const Vec3 &p : out) {
      inward.push_back(sign * ((b[0] - a[0]) * (p[2] - a[2]) - (b[2] - a[2]) * (p[0] - a[0])));
    }
    Polygon kept;
    for (size_t j = 0; j < out.size(); ++j) {
      const size_t k = (j + 1) % out.size();
      if (inward[j] >= -kStoneEpsilon) {
        kept.push_back(out[j]);
      }
      if ((inward[j] > kStoneEpsilon && inward[k] < -kStoneEpsilon) ||
          (inward[j] < -kStoneEpsilon && inward[k] > kStoneEpsilon)) {
        kept.push_back(lerp(out[j], out[k], inward[j] / (inward[j] - inward[k])));
      }
    }
    out = std::move(kept);
  }
  return out;
}

// What the corners of a flight's faces have besides their places: the first ramp corner's values,
// with the ramps' mean colour shaded.
class Wear {
public:
  Wear(const Shape &shape, const std::vector<std::pair<cmb::Triangle, Ramp>> &ramps,
       const Flight &flight)
      : template_(shape.packed.at(ramps[flight.members()[0]].first[0])), uv_(shape.uvSlot()),
        colour_(shape.slot(Slice::Color)) {
    if (!colour_) {
      return;
    }
    for (size_t channel = 0; channel < base_.size(); ++channel) {
      Sum total;
      for (const size_t member : flight.members()) {
        for (const uint32_t index : ramps[member].first) {
          total.add(shape.packed.at(index).values[*colour_ + channel]);
        }
      }
      base_[channel] = total.value() / static_cast<double>(flight.members().size() * 3);
    }
  }
  [[nodiscard]] Extra at(const Vec2 &uv, double shade) const {
    Extra out = template_;
    out.values[uv_] = uv[0];
    out.values[uv_ + 1] = uv[1];
    if (colour_) {
      for (size_t channel = 0; channel < base_.size(); ++channel) {
        out.values[*colour_ + channel] = channel < 3 ? base_[channel] * shade : base_[channel];
      }
    }
    return out;
  }

private:
  Extra template_;
  size_t uv_;
  std::optional<size_t> colour_;
  std::array<double, 4> base_{};
};

void addFace(std::vector<Face> &out, const StoneFace &face, const Flight &flight,
             const StoneRect &rect, const Wear &wear) {
  const auto addPolygon = [&](const std::vector<Corner> &polygon) {
    for (const Face &triangle : fan(polygon)) {
      out.push_back(wound(triangle, face.facing));
    }
  };
  std::vector<Corner> polygon;
  if (face.stone) {
    for (const StonePiece &piece : tiles(face.corners, *face.stone)) {
      polygon.clear();
      for (const StoneCorner &corner : piece) {
        polygon.push_back({corner.position, wear.at(rect.at(corner.s, corner.v), face.shade)});
      }
      addPolygon(polygon);
    }
    return;
  }
  Sum x;
  Sum z;
  for (const Vec3 &corner : face.corners) {
    x.add(corner[0]);
    z.add(corner[2]);
  }
  const auto count = static_cast<double>(face.corners.size());
  const Ramp &ramp = flight.nearest(x.value() / count, z.value() / count);
  for (const Vec3 &corner : face.corners) {
    polygon.push_back({corner, wear.at(curbUv(ramp, corner), face.shade)});
  }
  addPolygon(polygon);
}

} // namespace

bool readsAsStone(const Profile &steps) {
  return !steps.askew &&
         (steps.saturation <= kGrey || (kBeigeFrom <= steps.hue && steps.hue <= kBeigeTo));
}

bool Stone::clearsUnder(const Ramp &ramp) const {
  return !readsAsStone(ramp.profile);
}

std::optional<std::vector<Face>> Stone::faces(const Shape &shape) const {
  if (!readsAsStone(shape.steps)) {
    return painted_.faces(shape);
  }
  const std::vector<std::pair<cmb::Triangle, Ramp>> found =
      shapeRamps(shape.model, shape.index, shape.steps, rise());
  if (found.empty()) {
    return std::nullopt;
  }
  const size_t uv = shape.uvSlot();
  const StoneRect rect = stoneRect(shape.source, shape.texture, shape.steps, rise());
  std::set<cmb::Triangle> stepped;
  // The curbs wear the game's paint at the ramp's own coordinates, not the resized ones.
  std::vector<Ramp> ramps;
  for (const auto &[triangle, resizedRamp] : found) {
    stepped.insert(triangle);
    Ramp &ramp = ramps.emplace_back(resizedRamp);
    for (size_t i = 0; i < 3; ++i) {
      const Extra &extra = shape.packed.at(triangle[i]);
      ramp.uvs[i] = {extra.values[uv], extra.values[uv + 1]};
    }
  }
  std::vector<Face> out;
  for (const cmb::Triangle &triangle : shape.triangles) {
    if (!stepped.contains(triangle)) {
      Face &face = out.emplace_back();
      for (size_t i = 0; i < 3; ++i) {
        face[i] = {shape.positions.at(triangle[i]), shape.packed.at(triangle[i])};
      }
    }
  }
  for (const Flight &flight : flightsOf(ramps, rise())) {
    const Wear wear(shape, found, flight);
    for (const StoneFace &face : flight.faces()) {
      addFace(out, face, flight, rect, wear);
    }
  }
  return out;
}

Bytes Stone::retextured(Bytes data, const cmb::Model &source, size_t texture,
                        const Paint &paint) const {
  if (!readsAsStone(paint.profile)) {
    return data;
  }
  return textures_->retextured(data, texture, stoneRect(source, texture, paint.profile, rise()),
                               *paint.image);
}

std::vector<Tread> Stone::floor(const std::vector<Footing> &footings,
                                const std::vector<Ramp> &drawn) const {
  using Named = std::pair<std::pair<std::string, size_t>, Corners>;
  std::vector<Ramp> stone;
  std::ranges::copy_if(drawn, std::back_inserter(stone), [](const Ramp &ramp) {
    return readsAsStone(ramp.profile);
  });
  // Each stone ramp's flight, by its solid faces.
  std::vector<std::vector<Polygon>> solid;
  std::map<Named, size_t> flightOf;
  for (const Flight &flight : flightsOf(stone, rise())) {
    for (const Ramp &ramp : flight.ramps()) {
      flightOf[{ramp.shape, ramp.positions}] = solid.size();
    }
    std::vector<Polygon> &faces = solid.emplace_back();
    for (StoneFace &face : flight.faces()) {
      if (face.solid) {
        faces.push_back(std::move(face.corners));
      }
    }
  }
  std::vector<Tread> out;
  std::vector<Footing> folded;
  std::set<std::set<zsi::Corner>> seen;
  for (const Footing &footing : footings) {
    if (!readsAsStone(footing.ramp->profile)) {
      folded.push_back(footing);
      continue;
    }
    const auto flight = flightOf.find({footing.ramp->shape, footing.ramp->positions});
    if (flight == flightOf.end()) {
      continue;
    }
    for (const Polygon &face : solid[flight->second]) {
      for (const Corners &triangle : fan(clipped(face, footing))) {
        std::set<zsi::Corner> whole;
        for (const Vec3 &corner : triangle) {
          whole.insert({static_cast<int>(roundEven(corner[0])),
                        static_cast<int>(roundEven(corner[1])),
                        static_cast<int>(roundEven(corner[2]))});
        }
        if (whole.size() == 3 && seen.insert(std::move(whole)).second) {
          out.push_back({footing.source, triangle});
        }
      }
    }
  }
  std::ranges::move(painted_.floor(folded, drawn), std::back_inserter(out));
  return out;
}

} // namespace z3d::setup::stairs
