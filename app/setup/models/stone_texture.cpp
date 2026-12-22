#include "models/stone_texture.hpp"

#include "formats/cityhash.hpp"
#include "formats/etc1.hpp"
#include "formats/pica_texture.hpp"
#include "imaging/channels.hpp"
#include "imaging/compose.hpp"
#include "imaging/png.hpp"
#include "imaging/resize.hpp"
#include "models/stair_ramps.hpp"
#include "models/stone_flight.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <vector>
#include <iterator>

namespace z3d::setup::stairs {
namespace {

using cmb::Slice;

// Stone texels kept clear of the curb columns, so filtering and mip levels do not mix them.
constexpr double kInset = 2;

struct Span {
  double low = 0.0;
  double high = 1.0;
  auto operator<=>(const Span &) const = default;
};
constexpr Span kWhole{0.0, 1.0};

// The span of three values moved into the tile it starts in; one over a whole tile is the tile.
Span inTile(const Vec3 &values) {
  const double tile = std::floor(std::ranges::min(values) + kStoneEpsilon);
  const Span out{std::ranges::min(values) - tile, std::ranges::max(values) - tile};
  return out.high - out.low >= 1 - kStoneEpsilon ? kWhole : out;
}

bool overlaps(const Span &span, const Span &other, double slack) {
  return std::ranges::any_of(std::array{-1, 0, 1}, [&](int shift) {
    return span.low + shift < other.high - slack && span.high + shift > other.low + slack;
  });
}

Span widest(std::vector<Span> spans, double slack) {
  std::ranges::sort(spans);
  std::vector<Span> merged;
  for (const Span &span : spans) {
    if (!merged.empty() && span.low <= merged.back().high + slack) {
      merged.back().high = std::max(merged.back().high, span.high);
    } else {
      merged.push_back(span);
    }
  }
  return *std::ranges::max_element(merged, {}, [](const Span &span) {
    return span.high - span.low;
  });
}

Span inset(const Span &span, double by) {
  return span.low <= 0 && span.high >= 1 ? kWhole : Span{span.low + by, span.high - by};
}

// Whether a triangle slopes as stairs do and faces down.
bool underside(const Corners &corners) {
  const double down = -unit(cross(sub(corners[1], corners[0]), sub(corners[2], corners[0])))[1];
  return std::cos(kMostSlope) <= down && down <= std::cos(kLeastSlope);
}

} // namespace

StoneRect stoneRect(const cmb::Model &source, size_t texture, const Profile &steps, double rise) {
  const Texture &named = source.textures.at(texture);
  struct Painted {
    Span u;
    Span v;
  };
  std::vector<Span> climbs;
  std::vector<Painted> painted;
  for (const size_t index : shapesWearing(source, texture)) {
    std::set<cmb::Triangle> stepped;
    for (const auto &[triangle, ramp] : shapeRamps(source, index, steps, rise)) {
      stepped.insert(triangle);
    }
    const cmb::Shape &shape = source.shapes[index];
    const cmb::Column uvs = source.vertices(shape, Slice::Tex0).value();
    const cmb::Column positions = source.vertices(shape, Slice::Position).value();
    for (const cmb::Triangle &triangle : source.triangles(shape)) {
      const auto [a, b, c] = triangle;
      const Span u = inTile({uvs[a][0], uvs[b][0], uvs[c][0]});
      if (stepped.contains(triangle)) {
        climbs.push_back(u);
      } else if (!underside({positions.vec3(a), positions.vec3(b), positions.vec3(c)})) {
        // A porch's sloped underside in the steps' paint wears the stone with them.
        painted.push_back({u, inTile({uvs[a][1], uvs[b][1], uvs[c][1]})});
      }
    }
  }
  if (climbs.empty()) {
    throw std::runtime_error(named.name + ": no flight paints it");
  }
  const double slackU = 1.0 / named.width;
  const double slackV = 1.0 / named.height;
  Span across = widest(std::move(climbs), slackU);
  across = inset({std::max(across.low, steps.first), std::min(across.high, steps.last)},
                 kInset / named.width);
  // A triangle over a whole tile of rows meets the stone in any band.
  std::vector<Span> taken;
  std::set<double> edges{0.0, 1.0};
  for (const auto &[u, v] : painted) {
    if (v != kWhole && overlaps(u, across, slackU)) {
      taken.push_back(v);
      edges.insert({v.low, v.high});
    }
  }
  std::vector<Span> free;
  for (auto low = edges.begin(), high = std::next(low); high != edges.end(); ++low, ++high) {
    const Span band{*low, *high};
    if (std::ranges::none_of(taken, [&](const Span &span) {
          return overlaps(span, band, slackV);
        })) {
      free.push_back(band);
    }
  }
  if (free.empty()) {
    throw std::runtime_error(named.name +
                             ": no rows free of the game's other paint in its step columns");
  }
  const Span rows = inset(widest(std::move(free), slackV), kInset / named.height);
  return {across.low, across.high, rows.low, rows.high};
}

StoneTextures::StoneTextures(const TexturePack *pack, const Image &stone)
    : pack_(pack), stone_(toRgb(stone)) {
}

Image StoneTextures::composite(const Image &image, const StoneRect &rect, Size size) const {
  Image out = resize(toRgba(image), size, Filter::Lanczos);
  const auto whole = [](double value) {
    return static_cast<int>(roundEven(value));
  };
  const int left = whole(rect.lowU * size.width);
  const int right = whole(rect.highU * size.width);
  // Rows run down as v falls.
  const int top = whole((1 - rect.highV) * size.height);
  const int bottom = whole((1 - rect.lowV) * size.height);
  if (right > left && bottom > top) {
    paste(out, toRgba(resize(stone_, {right - left, bottom - top}, Filter::Lanczos)), {left, top});
  }
  return out;
}

Bytes StoneTextures::levels(const Texture &texture, const StoneRect &rect, const Image &image) {
  const bool alpha = texture.format == pica::kEtc1A4;
  Size size{texture.width, texture.height};
  Bytes out;
  while (out.size() < texture.size) {
    extend(out, etc1::encode(composite(image, rect, size), alpha));
    size = {size.width / 2, size.height / 2};
  }
  if (out.size() != texture.size) {
    throw std::runtime_error(texture.name + ": " + std::to_string(out.size()) +
                             " bytes of levels for a texture of " + std::to_string(texture.size));
  }
  if (pack_ != nullptr) {
    const Size small{texture.width, texture.height};
    const Image large = composite(
        image, rect,
        {std::max(image.size.width, small.width), std::max(image.size.height, small.height)});
    const View first = slice(out, 0, pica::levelSize(small, texture.format));
    const std::string name =
        pack_->name(pica::decode(first, small, texture.format), first, texture.format);
    Bytes png = writePng(large);
    const std::scoped_lock lock(mutex_);
    packImages_.insert_or_assign(name, std::move(png));
  }
  return out;
}

Bytes StoneTextures::retextured(const Bytes &data, size_t texture, const StoneRect &rect,
                                const Image &image) {
  const cmb::Model model = cmb::Model::parse(data);
  const Texture &named = model.textures.at(texture);
  if (named.format != pica::kEtc1 && named.format != pica::kEtc1A4) {
    throw std::runtime_error(named.name + ": its format is not ETC1, which the stone is made in");
  }
  const Key key{named.name, named.width, named.height,     named.format,
                named.size, rect,        image.size.width, cityHash64(image.pixels)};
  return model.withPixels(texture, made_.get(key, [&] {
    return levels(named, rect, image);
  }));
}

} // namespace z3d::setup::stairs
