// What the floors' textures look like: whether one is ground, and its colour.
#include "models/ground_uv.hpp"

#include "formats/cityhash.hpp"
#include "formats/pica_texture.hpp"
#include "imaging/channels.hpp"
#include "models/memo.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <tuple>
#include <optional>

namespace z3d::setup::ground {
namespace {

// A texture repeats seamlessly when its opposite edges differ by less than this share of what
// neighbouring lines inside it do (Kokiri Forest's grass: about 0.3; a bordered carpet: over 1).
constexpr double kSeamless = 0.6;
// A texture looks alike across each axis when its sixteen bands' mean brightness spreads by less
// than this share of its texels' (ground: at most 0.41; a road strip, dirt between grass: 0.70).
constexpr double kUniform = 0.55;
constexpr int kBands = 16;
// Share of texels at most half covered that marks a decal (flowers, vines) rather than a floor.
constexpr double kDecal = 0.01;

struct Seen {
  bool repeats = false;
  Vec3 mean{};
};

double spreadOf(const std::vector<double> &values) {
  const double mean =
      std::accumulate(values.begin(), values.end(), 0.0) / static_cast<double>(values.size());
  double squares = 0.0;
  for (const double value : values) {
    squares += (value - mean) * (value - mean);
  }
  return std::sqrt(squares / static_cast<double>(values.size()));
}

// Whether an image looks alike from left to right and meets itself there; `across` the other way.
bool runsOn(const Image &rgb, const Image &grey, double spread, bool across) {
  const int wide = across ? grey.size.height : grey.size.width;
  const int tall = across ? grey.size.width : grey.size.height;
  const auto at = [&](const Image &image, int x, int y) {
    return across ? image.at(y, x) : image.at(x, y);
  };
  std::vector<double> means;
  const int band = std::max(1, wide / kBands);
  for (int from = 0; from < wide; from += band) {
    int64_t total = 0;
    for (int x = from; x < std::min(from + band, wide); ++x) {
      for (int y = 0; y < tall; ++y) {
        total += *at(grey, x, y);
      }
    }
    means.push_back(static_cast<double>(total) / (static_cast<double>(band) * tall));
  }
  if (spreadOf(means) >= kUniform * spread) {
    return false;
  }
  const auto apart = [&](int a, int b) {
    std::array<int64_t, 3> difference{};
    for (int y = 0; y < tall; ++y) {
      for (size_t channel = 0; channel < 3; ++channel) {
        difference[channel] += std::abs(at(rgb, a, y)[channel] - at(rgb, b, y)[channel]);
      }
    }
    Sum total;
    for (const int64_t channel : difference) {
      total.add(static_cast<double>(channel) / tall);
    }
    return total.value() / 3;
  };
  std::vector<double> inside;
  for (int x = 1; x < wide - 2; x += std::max(1, wide / 32)) {
    inside.push_back(apart(x, x + 1));
  }
  return apart(wide - 1, 0) < kSeamless * std::max(median(std::move(inside)), 1.0);
}

bool repeatsWithoutSeam(const Image &image) {
  const size_t count = image.pixels.size() / 4;
  size_t clear = 0;
  for (size_t i = 0; i < count; ++i) {
    clear += image.pixels[i * 4 + 3] < 128 ? 1 : 0;
  }
  if (static_cast<double>(clear) / static_cast<double>(count) > kDecal) {
    return false;
  }
  const Image rgb = toRgb(image);
  const Image grey = toGrey(rgb);
  int64_t total = 0;
  int64_t squares = 0;
  for (const int64_t value : grey.pixels) {
    total += value;
    squares += value * value;
  }
  const auto texels = static_cast<double>(count);
  const double spread = std::max(
      std::sqrt((static_cast<double>(squares) - static_cast<double>(total * total) / texels) /
                texels),
      1.0);
  return runsOn(rgb, grey, spread, false) && runsOn(rgb, grey, spread, true);
}

const Seen *seen(const cmb::Model &model, const Texture &texture) {
  static Memo<std::tuple<uint64_t, int, int, uint32_t>, Seen> memo;
  const auto pixels = model.textureData(texture);
  if (!pixels || (texture.format != pica::kEtc1 && texture.format != pica::kEtc1A4 &&
                  texture.format != pica::kRgba4)) {
    return nullptr;
  }
  const Size size{texture.width, texture.height};
  const View level = slice(*pixels, 0, pica::levelSize(size, texture.format));
  return &memo.get({cityHash64(level), size.width, size.height, texture.format}, [&] {
    const Image image = pica::decode(level, size, texture.format);
    const std::vector<double> mean = means(toRgb(image));
    return Seen{repeatsWithoutSeam(image), {mean.at(0) / 255, mean.at(1) / 255, mean.at(2) / 255}};
  });
}

} // namespace

bool repeats(const cmb::Model &model, const Texture &texture) {
  const Seen *found = seen(model, texture);
  return found != nullptr && found->repeats;
}

std::optional<Vec3> meanColour(const cmb::Model &model, const Texture &texture) {
  const Seen *found = seen(model, texture);
  return found != nullptr ? std::optional(found->mean) : std::nullopt;
}

} // namespace z3d::setup::ground
