#include "vegetation/moss.hpp"

#include "vegetation/painting.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <stdexcept>
#include <utility>

namespace z3d::setup::vegetation {
namespace {

// Alpha the game's alpha test keeps.
constexpr uint8_t kOpaque = 128;
// Rows of the texture whose opaque share is at least this are the moss.
constexpr double kMossRow = 0.5;
// A painted stem is followed down the texture's rows to the opaque run within this many texels of
// where it was, and kept when it hangs more than kShortest rows.
constexpr double kTraceReach = 3.0;
constexpr size_t kShortest = 4;
// A stem's top stands this far (world units) out of the card's plane, off the wall.
constexpr double kOffWall = 0.5;
constexpr double kNone = 1e-9;

using Corners = std::array<CardCorner, 3>;

struct PaintedPoint {
  double column = 0.0;
  double row = 0.0;
};
using PaintedStem = std::vector<PaintedPoint>;

// A row's opaque texels side by side.
struct Run {
  double centre = 0.0;
  double half = 0.0;
};

// What a moss texture paints.
class Moss {
public:
  explicit Moss(Image image) : image_(std::move(image)) {
    for (int row = image_.size.height - 1; row >= 0 && end_ == 0; --row) {
      if (opaque(row) >= kMossRow * image_.size.width) {
        end_ = row + 1;
      }
    }
  }

  // The row where the stems begin, below the lowest that is mostly moss.
  [[nodiscard]] int end() const {
    return end_;
  }

  // Each stem from the moss's last row down.
  [[nodiscard]] std::vector<PaintedStem> stems() const {
    std::vector<PaintedStem> out;
    if (end_ >= image_.size.height) {
      return out;
    }
    for (const Run &top : runs(end_)) {
      PaintedStem stem{{top.centre, static_cast<double>(end_)}};
      for (int row = end_ + 1; row < image_.size.height; ++row) {
        const double column = stem.back().column;
        const auto off = [&](const Run &run) {
          return std::fabs(run.centre - column);
        };
        std::vector<Run> near = runs(row);
        std::erase_if(near, [&](const Run &run) {
          return off(run) > kTraceReach + run.half;
        });
        if (near.empty()) {
          break;
        }
        // Leaves widen a row's run: the stem keeps near its line.
        const double centre = std::ranges::min_element(near, {}, off)->centre;
        stem.push_back({column + std::clamp(centre - column, -1.0, 1.0), static_cast<double>(row)});
      }
      if (stem.size() > kShortest) {
        out.push_back(std::move(stem));
      }
    }
    return out;
  }

private:
  [[nodiscard]] bool opaque(int column, int row) const {
    return image_.at(column, row)[3] >= kOpaque;
  }
  [[nodiscard]] int opaque(int row) const {
    int count = 0;
    for (int column = 0; column < image_.size.width; ++column) {
      count += opaque(column, row) ? 1 : 0;
    }
    return count;
  }
  [[nodiscard]] std::vector<Run> runs(int row) const {
    std::vector<Run> out;
    for (int column = 0; column < image_.size.width; ++column) {
      const int start = column;
      while (column < image_.size.width && opaque(column, row)) {
        ++column;
      }
      if (column > start) {
        out.push_back({(start + column) / 2.0, (column - start) / 2.0});
      }
    }
    return out;
  }

  Image image_;
  int end_ = 0;
};

// The moss texture a card wears.
Moss mossOf(const cmb::Model &model, size_t mesh) {
  return Moss(Painting(model, textureOf(model, mesh)).image);
}

// The moss cards the game cuts out by their alpha.
std::vector<size_t> mossCards(const cmb::Model &model, const std::regex &moss) {
  std::vector<size_t> out = cardsOf(model, [&](const std::string &name) {
    return std::regex_search(name, moss);
  });
  std::erase_if(out, [&](size_t mesh) {
    const Bytes material = model.materialEntry(model.meshes[mesh].material);
    return material[cmb::kMaterialAlphaTest] == 0 || material[cmb::kMaterialBlend] != 0 ||
           !cmb::includes(model.arrays(model.shapes.at(model.meshes[mesh].shape)),
                          {cmb::Slice::Position, cmb::Slice::Tex0});
  });
  return out;
}

std::pair<double, double> rowsOf(const Corners &corners) {
  return std::minmax({corners[0].texel[1], corners[1].texel[1], corners[2].texel[1]});
}

// The row the stems begin at in the repeat of the texture a triangle's top is in.
double cutRow(double top, double height, int end) {
  return std::floor(top / height + kNone) * height + end;
}

template <size_t N>
std::array<double, N> between(const std::array<double, N> &a, const std::array<double, N> &b,
                              double share) {
  std::array<double, N> out{};
  for (size_t part = 0; part < N; ++part) {
    out[part] = a[part] + (b[part] - a[part]) * share;
  }
  return out;
}

// The triangle's part above a row, as a fan of its corners.
std::vector<CardCorner> above(const Corners &corners, double row) {
  std::vector<CardCorner> out;
  for (size_t corner = 0; corner < 3; ++corner) {
    const CardCorner &a = corners[corner];
    const CardCorner &b = corners[(corner + 1) % 3];
    if (a.texel[1] <= row) {
      out.push_back(a);
    }
    if ((a.texel[1] - row) * (b.texel[1] - row) < 0) {
      const double share = (row - a.texel[1]) / (b.texel[1] - a.texel[1]);
      out.push_back({between(a.position, b.position, share),
                     unit(between(a.normal, b.normal, share)),
                     between(a.color, b.color, share),
                     {a.texel[0] + (b.texel[0] - a.texel[0]) * share, row}});
    }
  }
  return out;
}

void appendCorner(cmb::Columns &vertices, const CardCorner &corner, const Vec2 &size) {
  for (auto &[slice, column] : vertices) {
    switch (slice) {
    case cmb::Slice::Position:
      column.push(corner.position);
      break;
    case cmb::Slice::Normal:
      column.push(corner.normal);
      break;
    case cmb::Slice::Color:
      column.push(corner.color);
      break;
    default:
      column.push({corner.texel[0] / size[0], 1 - corner.texel[1] / size[1]});
    }
  }
}

// The card's vertices without its painted stems, three a triangle.
cmb::Columns cutCard(const cmb::Model &model, size_t mesh) {
  const Card card(model, mesh);
  const int end = mossOf(model, mesh).end();
  cmb::Columns out = cmb::columnsFor(cardSlices(model, model.shapes[model.meshes[mesh].shape]));
  for (const Group &group : card.groups) {
    const bool sprite = card.sprite(group);
    for (const size_t number : group) {
      const Corners corners = card.triangle(number);
      const auto [top, bottom] = rowsOf(corners);
      const double row = cutRow(top, card.size[1], end);
      const std::vector<CardCorner> kept = !sprite && bottom > row + kNone
                                               ? above(corners, row)
                                               : std::vector(corners.begin(), corners.end());
      for (size_t corner = 1; corner + 1 < kept.size(); ++corner) {
        appendCorner(out, kept[0], card.size);
        appendCorner(out, kept[corner], card.size);
        appendCorner(out, kept[corner + 1], card.size);
      }
    }
  }
  return out;
}

double span(double ax, double ay, double bx, double by) {
  return ax * by - bx * ay;
}

template <size_t N>
Vec3 blended(const Corners &corners, const std::array<double, N> CardCorner::*part,
             const Vec3 &weights) {
  Vec3 out{};
  for (size_t axis = 0; axis < 3; ++axis) {
    out[axis] = sum({weights[0] * (corners[0].*part)[axis], weights[1] * (corners[1].*part)[axis],
                     weights[2] * (corners[2].*part)[axis]});
  }
  return out;
}

// The columns a row crosses the triangle between; none when it does not.
std::optional<Vec2> crossed(const Corners &corners, double row) {
  std::vector<double> columns;
  for (size_t corner = 0; corner < 3; ++corner) {
    const Vec2 &a = corners[corner].texel;
    const Vec2 &b = corners[(corner + 1) % 3].texel;
    if ((a[1] - row) * (b[1] - row) < 0) {
      columns.push_back(a[0] + (b[0] - a[0]) * (row - a[1]) / (b[1] - a[1]));
    }
  }
  if (columns.size() != 2) {
    return std::nullopt;
  }
  return Vec2{std::min(columns[0], columns[1]), std::max(columns[0], columns[1])};
}

// The painted stems whose tops lie on the triangle's cut row.
void appendHung(std::vector<HangingStem> &out, const Corners &corners,
                const std::vector<PaintedStem> &painted, const Vec2 &size, int end) {
  const auto [top, bottom] = rowsOf(corners);
  const double row = cutRow(top, size[1], end);
  const Vec2 &a = corners[0].texel;
  const Vec2 u{corners[1].texel[0] - a[0], corners[1].texel[1] - a[1]};
  const Vec2 v{corners[2].texel[0] - a[0], corners[2].texel[1] - a[1]};
  const double texels = u[0] * v[1] - u[1] * v[0];
  if (std::fabs(texels) < kNone || top >= row || row >= bottom) {
    return;
  }
  const auto columns = crossed(corners, row);
  if (!columns) {
    return;
  }
  const auto [low, high] = *columns;
  const Vec3 first = sub(corners[1].position, corners[0].position);
  const Vec3 second = sub(corners[2].position, corners[0].position);
  // The world's change a texel to the right.
  Vec3 along{};
  for (size_t axis = 0; axis < 3; ++axis) {
    along[axis] = (v[1] * first[axis] - u[1] * second[axis]) / texels;
  }
  const double units = length(along);
  const Vec3 side = unit(along);
  const Vec3 face = unit(cross(first, second));
  const Vec3 level{face[0], 0.0, face[2]};
  const Vec3 outward = dot(level, level) > 1e-6 ? unit(level) : Vec3{};

  for (double tile = std::floor(low / size[0]); tile <= std::floor(high / size[0]); ++tile) {
    for (const PaintedStem &stem : painted) {
      const double column = tile * size[0] + stem[0].column;
      if (column < low || column >= high) {
        continue;
      }
      const double w1 = span(column - a[0], row - a[1], v[0], v[1]) / texels;
      const double w2 = span(u[0], u[1], column - a[0], row - a[1]) / texels;
      const Vec3 weights{1 - w1 - w2, w1, w2};
      const Vec3 hung =
          add(blended(corners, &CardCorner::position, weights), scale(outward, kOffWall));
      HangingStem &found = out.emplace_back();
      found.out = outward;
      found.color = blended(corners, &CardCorner::color, weights);
      for (const PaintedPoint &point : stem) {
        Vec3 &place = found.points.emplace_back(hung);
        for (size_t axis = 0; axis < 3; ++axis) {
          place[axis] += side[axis] * (point.column - stem[0].column) * units;
        }
        place[1] -= (point.row - stem[0].row) * units;
      }
    }
  }
}

} // namespace

std::optional<Bytes> cutMoss(const Bytes &room, const std::regex &moss) {
  const auto found = roomModel(room);
  if (!found || !found->alone) {
    return std::nullopt;
  }
  const std::vector<size_t> meshes = mossCards(found->model, moss);
  if (meshes.empty()) {
    return std::nullopt;
  }
  cmb::Model model = found->model;
  // From the last: a mesh left out moves those after it.
  for (const size_t mesh : meshes | std::views::reverse) {
    const cmb::Columns kept = cutCard(found->model, mesh);
    model = kept.at(cmb::Slice::Position).empty() ? cmb::Model::parse(model.withoutMesh(mesh))
                                                  : withTriangles(model, mesh, kept);
  }
  Bytes out = found->with(model);
  if (out.size() > room.size() + zsi::kRoomGrowth) {
    throw std::runtime_error("the cut moss grows its room past what the game can load");
  }
  return out;
}

std::vector<HangingStem> hangingStems(const Bytes &room, const std::regex &moss) {
  std::vector<HangingStem> out;
  const auto found = roomModel(room);
  if (!found || !found->alone) {
    return out;
  }
  for (const size_t mesh : mossCards(found->model, moss)) {
    const Card card(found->model, mesh);
    const Moss texture = mossOf(found->model, mesh);
    const std::vector<PaintedStem> painted = texture.stems();
    for (const Group &group : card.groups) {
      if (card.sprite(group)) {
        continue;
      }
      for (const size_t number : group) {
        appendHung(out, card.triangle(number), painted, card.size, texture.end());
      }
    }
  }
  return out;
}

} // namespace z3d::setup::vegetation
