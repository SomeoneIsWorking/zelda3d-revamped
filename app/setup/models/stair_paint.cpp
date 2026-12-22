#include "models/stair_paint.hpp"

#include "formats/cityhash.hpp"
#include "formats/pica_texture.hpp"
#include "imaging/channels.hpp"
#include "imaging/compose.hpp"
#include "imaging/png.hpp"
#include "models/polygons.hpp"
#include "models/stair_ramps.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <set>
#include <vector>
#include <limits>

namespace z3d::setup::stairs {
namespace {

using cmb::Slice;

constexpr int kBins = 64;
// A curb column's step-period strength is below this share of the strong columns', and a curb is
// at most this share of the texture wide.
constexpr double kCurbStrength = 0.4;
constexpr double kMostCurb = 0.25;
// A painted riser is at least this share of a step: a sharper edge nearer the crease is the
// crease's own shadow line (z2_danpei's dkh_step_01 paints one under a riser less dark than it).
constexpr double kLeastRiser = 1.0 / 16;
// Flights that wear less than this much of a texture's width share it with other art.
constexpr double kShared = 0.8;
// A curb there is at least this much of the texture's width; less is the worn columns' own edge.
constexpr double kCurb = 0.02;
// A flight whose sides run further off its climb than this is not a rectangle.
constexpr double kAskew = 0.3;

// How strongly `values`, one a row, repeat `times` over their length.
class Wave {
public:
  Wave(int times, int length) : turns_(static_cast<size_t>(length)) {
    for (int row = 0; row < length; ++row) {
      const double angle = -2 * std::numbers::pi * times * row / length;
      turns_[static_cast<size_t>(row)] = {std::cos(angle), std::sin(angle)};
    }
  }
  template <typename Value> [[nodiscard]] double strength(const Value &value) const {
    Sum real;
    Sum imaginary;
    for (size_t row = 0; row < turns_.size(); ++row) {
      const double at = value(row);
      real.add(at * turns_[row][0]);
      imaginary.add(at * turns_[row][1]);
    }
    return std::hypot(real.value(), imaginary.value());
  }

private:
  std::vector<Vec2> turns_;
};

int wholeOf(double value) {
  return static_cast<int>(roundEven(value));
}

// The u range with painted steps: edge columns where the step period is weak are curbs.
Vec2 curbs(const Image &grey, int steps) {
  const auto [width, height] = grey.size;
  const Wave wave(steps, height);
  std::vector<double> strength;
  for (int x = 0; x < width; ++x) {
    int64_t total = 0;
    for (int y = 0; y < height; ++y) {
      total += *grey.at(x, y);
    }
    const double mean = static_cast<double>(total) / height;
    strength.push_back(wave.strength([&](size_t y) {
      return *grey.at(x, static_cast<int>(y)) - mean;
    }));
  }
  std::vector<double> sorted = strength;
  std::ranges::sort(sorted);
  const double strong = sorted.at(static_cast<size_t>(width * 3 / 4)) * kCurbStrength;
  int first = 0;
  while (first < width && strength[static_cast<size_t>(first)] < strong) {
    ++first;
  }
  int last = width;
  while (last > first && strength[static_cast<size_t>(last - 1)] < strong) {
    --last;
  }
  first = first <= width * kMostCurb ? first : 0;
  last = width - last <= width * kMostCurb ? last : width;
  return {static_cast<double>(first) / width, static_cast<double>(last) / width};
}

// The hue (0 to 1) and saturation of a colour of 0 to 1 a channel.
Vec2 hueAndSaturation(const Vec3 &colour) {
  const auto [r, g, b] = colour;
  const double most = std::max({r, g, b});
  const double range = most - std::min({r, g, b});
  if (range == 0.0) {
    return {0.0, 0.0};
  }
  const double red = (most - r) / range;
  const double green = (most - g) / range;
  const double blue = (most - b) / range;
  const double hue = r == most ? blue - green : g == most ? 2.0 + red - blue : 4.0 + green - red;
  return {modulo(hue / 6.0, 1.0), range / most};
}

// The painted steps: the strongest row period, its darkest row (the crease) and its sharp
// light-to-dark edge a riser above that (the nose, lit tread over shaded riser). Rows run downhill
// as v falls; uphill a step reads crease, riser, nose, tread.
Profile profileOf(const Image &image) {
  const Image grey = toGrey(image);
  const auto [width, height] = grey.size;
  std::vector<double> rows;
  Sum total;
  for (int y = 0; y < height; ++y) {
    int64_t row = 0;
    for (int x = 0; x < width; ++x) {
      row += *grey.at(x, y);
    }
    rows.push_back(static_cast<double>(row) / width);
    total.add(rows.back());
  }
  const double mean = total.value() / height;
  Profile out;
  double strongest = -1.0;
  for (int k = 2; k < height / 4; ++k) {
    const double strength = Wave(k, height).strength([&](size_t row) {
      return rows[row] - mean;
    });
    if (strength > strongest) {
      strongest = strength;
      out.stepsPerTile = k;
    }
  }
  if (out.stepsPerTile == 0) {
    throw std::runtime_error("a stair texture too low to paint steps");
  }
  const double period = static_cast<double>(height) / out.stepsPerTile;
  std::array<double, kBins> bins{};
  std::array<int, kBins> weight{};
  for (int row = 0; row < height; ++row) {
    const auto bin = static_cast<size_t>(modulo((row + 0.5) / period, 1.0) * kBins);
    bins[bin] += rows[static_cast<size_t>(row)];
    ++weight[bin];
  }
  // Rows can leave bins empty when a step is only a few rows tall; they take the previous bin.
  size_t start = 0;
  while (weight[start] == 0) {
    ++start;
  }
  std::array<double, kBins> folded{};
  double held = 0.0;
  for (size_t i = 0; i < kBins; ++i) {
    const size_t bin = (start + i) % kBins;
    held = weight[bin] != 0 ? bins[bin] / weight[bin] : held;
    folded[bin] = held;
  }
  const auto darkest = std::ranges::min_element(folded) - folded.begin();
  // Row phase to uphill step phase: t = -row / period.
  out.crease = modulo(-((static_cast<double>(darkest) + 0.5) / kBins), 1.0);
  double sharpest = -std::numeric_limits<double>::infinity();
  for (size_t bin = 0; bin < kBins; ++bin) {
    const double riser = modulo(-(static_cast<double>(bin + 1) / kBins) - out.crease, 1.0);
    const double edge = folded[bin] - folded[(bin + 1) % kBins];
    if (riser >= kLeastRiser && edge > sharpest) {
      sharpest = edge;
      out.riser = riser;
    }
  }
  const Vec2 steps = curbs(grey, out.stepsPerTile);
  out.first = steps[0];
  out.last = steps[1];
  const int left = wholeOf(out.first * width);
  const std::vector<double> colour =
      means(crop(toRgb(image), {left, 0, std::max(wholeOf(out.last * width), left + 1), height}));
  const Vec2 tone = hueAndSaturation({colour.at(0) / 255, colour.at(1) / 255, colour.at(2) / 255});
  out.hue = tone[0] * 360;
  out.saturation = tone[1];
  return out;
}

// How a model's sloped faces wear a stair texture.
struct Worn {
  // The columns they wear, as fractions of the tile.
  Vec2 columns{0.0, 1.0};
  // How far a side runs off the climb, at the most: the cosine between the way u grows and the way
  // uphill, both seen from above. 0 on a rectangular flight, more where one narrows or bends.
  double askew = 0.0;
};

Worn wornIn(const cmb::Model &model, size_t texture) {
  double low = 1.0;
  double high = 0.0;
  Worn out;
  const double flattest = std::cos(kLeastSlope);
  const double steepest = std::cos(kMostSlope);
  for (const size_t index : shapesWearing(model, texture)) {
    const cmb::Shape &shape = model.shapes.at(index);
    const auto uvs = model.vertices(shape, Slice::Tex0);
    if (!uvs) {
      continue;
    }
    const cmb::Column positions = model.vertices(shape, Slice::Position).value();
    for (const cmb::Triangle &corners : model.triangles(shape)) {
      const Vec3 at = positions.vec3(corners[0]);
      const Vec3 a = sub(positions.vec3(corners[1]), at);
      const Vec3 b = sub(positions.vec3(corners[2]), at);
      const Vec3 n = cross(a, b);
      const double size = length(n);
      if (size < kEpsilon || n[1] / size < steepest || n[1] / size > flattest) {
        continue;
      }
      const Vec3 u{(*uvs)[corners[0]][0], (*uvs)[corners[1]][0], (*uvs)[corners[2]][0]};
      const double tile = std::floor(std::ranges::min(u) + kKey);
      low = std::min(low, std::ranges::min(u) - tile);
      high = std::max(high, std::ranges::max(u) - tile);
      // The gradient of u seen from above, times the triangle's area there.
      const double gx = (u[1] - u[0]) * b[2] - (u[2] - u[0]) * a[2];
      const double gz = (u[2] - u[0]) * a[0] - (u[1] - u[0]) * b[0];
      const double across = hypot({gx, gz}) * hypot({n[0], n[2]});
      if (across > kEpsilon) {
        out.askew = std::max(out.askew, std::fabs(gx * n[0] + gz * n[2]) / across);
      }
    }
  }
  // Strips that run over the tile's side wear all of it.
  if (low < high && high <= 1 + kKey) {
    out.columns = {std::max(0.0, low), high};
  }
  return out;
}

// The steps with the curbs of a sheet its flights share with other art, whose own sides profileOf
// reads: a side where it found none has the one painted inside the worn `columns`.
void readSharedCurbs(Profile &steps, const Image &image, const Vec2 &columns) {
  if (columns[1] - columns[0] > kShared) {
    return;
  }
  const int width = image.size.width;
  const int left = wholeOf(columns[0] * width);
  const int right = wholeOf(columns[1] * width);
  const Vec2 found =
      curbs(crop(toGrey(image), {left, 0, right, image.size.height}), steps.stepsPerTile);
  const double first = left + found[0] * (right - left);
  const double last = left + found[1] * (right - left);
  const double inside = kCurb * width;
  if (steps.first == 0 && first > left + inside) {
    steps.first = first / width;
  }
  if (steps.last == 1 && last < right - inside) {
    steps.last = last / width;
  }
}

} // namespace

Paint Paints::of(const cmb::Model &model, size_t texture) {
  const Texture &named = model.textures.at(texture);
  const auto pixels = model.textureData(named);
  if (!pixels) {
    throw cmb::TexturesOutside(named.name + ": a stair texture outside its model");
  }
  const Size size{named.width, named.height};
  const View level = slice(*pixels, 0, pica::levelSize(size, named.format));
  Paint out = read_.get({cityHash64(level), size.width, size.height, named.format}, [&]() -> Paint {
    Image image = pica::decode(level, size, named.format);
    if (pack_ != nullptr) {
      if (const auto path = pack_->replacement(image, level, named.format)) {
        image = readPng(*path);
      }
    }
    const Profile profile = profileOf(image);
    return {std::make_shared<const Image>(std::move(image)), profile};
  });
  const Worn worn = wornIn(model, texture);
  readSharedCurbs(out.profile, *out.image, worn.columns);
  out.profile.askew = worn.askew > kAskew;
  return out;
}

} // namespace z3d::setup::stairs
