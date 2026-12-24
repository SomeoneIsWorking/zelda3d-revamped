#include "vegetation/hidden_cards.hpp"

#include "formats/pica_texture.hpp"
#include "imaging/channels.hpp"
#include "imaging/draw.hpp"
#include "imaging/png.hpp"
#include "imaging/resize.hpp"
#include "vegetation/painting.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <vector>

namespace z3d::setup::vegetation {
namespace {

// Left, top, right and bottom in texels.
using Texels = std::array<double, 4>;

int whole(double value) {
  return static_cast<int>(roundEven(value));
}

// `value` in one repeat of the texture.
int wrapped(int value, int size) {
  const int rest = value % size;
  return rest < 0 ? rest + size : rest;
}

// What a card wears of its texture, in one repeat of it.
struct Worn {
  std::set<int> columns;
  std::set<int> rows;
  // Of its sprites, the floor's plants.
  std::vector<Box> sprites;

  void take(const Worn &more) {
    columns.insert(more.columns.begin(), more.columns.end());
    rows.insert(more.rows.begin(), more.rows.end());
    sprites.insert(sprites.end(), more.sprites.begin(), more.sprites.end());
  }
};

// The texels the triangles reach.
Texels extent(const Card &card, std::span<const size_t> numbers) {
  constexpr double kFar = std::numeric_limits<double>::infinity();
  Texels out{kFar, kFar, -kFar, -kFar};
  for (const size_t number : numbers) {
    for (const CardCorner &corner : card.triangle(number)) {
      for (size_t axis = 0; axis < 2; ++axis) {
        out[axis] = std::min(out[axis], corner.texel[axis]);
        out[axis + 2] = std::max(out[axis + 2], corner.texel[axis]);
      }
    }
  }
  return out;
}

struct Reach {
  double low = 0;
  double high = 0;
};

// The whole texels `reach` touches, each in the first repeat of `size`.
void addWorn(std::set<int> &out, Reach reach, int size) {
  constexpr double kEdge = 1e-6;
  const int first = static_cast<int>(std::floor(reach.low + kEdge));
  const int end = std::min(static_cast<int>(std::ceil(reach.high - kEdge)), first + size);
  for (int at = first; at < end; ++at) {
    out.insert(wrapped(at, size));
  }
}

Worn wornBy(const Card &card, Size size) {
  Worn out;
  for (const Group &group : card.groups) {
    if (card.sprite(group)) {
      const auto [left, top, right, bottom] = extent(card, group);
      Box box;
      box.left = wrapped(static_cast<int>(std::floor(left)), size.width);
      box.top = wrapped(static_cast<int>(std::floor(top)), size.height);
      box.right = box.left + static_cast<int>(std::ceil(right - left));
      box.bottom = box.top + static_cast<int>(std::ceil(bottom - top));
      out.sprites.push_back(box);
      continue;
    }
    for (const size_t number : group) {
      const auto [left, top, right, bottom] = extent(card, std::span(&number, 1));
      addWorn(out.columns, {left, right}, size.width);
      addWorn(out.rows, {top, bottom}, size.height);
    }
  }
  return out;
}

// Its painted vines cleared to nothing, the sprites kept.
Image cleared(Image image, const Worn &worn) {
  for (const int row : worn.rows) {
    for (const int column : worn.columns) {
      const bool plant = std::ranges::any_of(worn.sprites, [&](const Box &box) {
        return box.left <= column && column < box.right && box.top <= row && row < box.bottom;
      });
      if (!plant) {
        std::fill_n(image.at(column, row), image.channels, uint8_t{0});
      }
    }
  }
  return image;
}

// The name the core asks for the texture's replacement by: by its pixels without a pack.
std::string replacementName(const Painting &painting, const TexturePack *pack) {
  return pica::packName(painting.image, painting.data, painting.texture.format,
                        pack != nullptr && pack->newHash());
}

// The pack's painting of the texture, or the game's.
Image paintedBy(const Painting &painting, const TexturePack *pack) {
  auto theirs = pack != nullptr ? painting.replacement(*pack) : std::nullopt;
  return theirs ? *std::move(theirs) : painting.image;
}

Files clearedCards(const Files &rooms, const VineNames &names, const TexturePack *pack) {
  struct Found {
    Image image;
    Worn worn;
  };
  std::map<std::string, Found> found;
  forCards(
      rooms,
      [&](const std::string &name) {
        return std::regex_search(name, names.climbing);
      },
      [&](const cmb::Model &model, size_t mesh, const Texture &texture) {
        Painting painting(model, texture);
        const std::string name = replacementName(painting, pack);
        const Worn worn = wornBy(Card(model, mesh), painting.size());
        found.try_emplace(name, Found{std::move(painting.image), {}}).first->second.worn.take(worn);
      });
  Files out;
  for (const auto &[name, card] : found) {
    out[name] = writePng(cleared(card.image, card.worn));
  }
  return out;
}

// The boxes of the texture a patch's walls wear, each in one repeat of it.
std::vector<Texels> wallBoxes(const Card &card) {
  // Faces steeper than this are floors or ceilings, not the climbable wall.
  constexpr double kSteep = 0.7;
  constexpr double kNoFace = 1e-12;
  std::vector<Texels> out;
  for (size_t number = 0; number < card.triangles.size(); ++number) {
    const auto [a, b, c] = card.triangle(number);
    const Vec3 normal = cross(sub(b.position, a.position), sub(c.position, a.position));
    if (dot(normal, normal) < kNoFace || std::fabs(unit(normal)[1]) > kSteep) {
      continue;
    }
    Texels box = extent(card, std::span(&number, 1));
    for (size_t axis = 0; axis < 2; ++axis) {
      const double repeat = std::floor(box[axis] / card.size[axis]) * card.size[axis];
      box[axis] -= repeat;
      box[axis + 2] -= repeat;
    }
    out.push_back(box);
  }
  return out;
}

// Pixels of a painting to a texel of its texture.
Vec2 finenessOf(const Image &image, Size size) {
  return {static_cast<double>(image.size.width) / size.width,
          static_cast<double>(image.size.height) / size.height};
}

Box pixelBox(const Texels &box, const Vec2 &fineness) {
  return {whole(box[0] * fineness[0]), whole(box[1] * fineness[1]), whole(box[2] * fineness[0]),
          whole(box[3] * fineness[1])};
}

// The boxes of a painting of a texture of `size`, one under the other.
Image stacked(const Image &image, Size size, const std::vector<Texels> &boxes) {
  std::vector<Image> parts;
  Size extent;
  for (const Texels &box : boxes) {
    parts.push_back(crop(image, pixelBox(box, finenessOf(image, size))));
    extent.width = std::max(extent.width, parts.back().size.width);
    extent.height += parts.back().size.height;
  }
  Image out(extent, image.channels);
  int top = 0;
  for (const Image &part : parts) {
    paste(out, part, {0, top});
    top += part.size.height;
  }
  return out;
}

// The opaque card's painting, of a texture of `size`, with the patch it paints inside `boxes` given
// way to `wall`, stretched over the boxes' extent. The room lights the patch for its painting, so
// the wall is scaled to the painting's mean light there: the ivy then stands on the same rock as
// the walls beside it, as lit.
Image walledPatch(const Image &painting, Size size, const std::vector<Texels> &boxes,
                  const Image &wall) {
  const Vec2 fineness = finenessOf(painting, size);
  Texels all = boxes.front();
  Image inside(painting.size, 1);
  for (const Texels &box : boxes) {
    all = {std::min(all[0], box[0]), std::min(all[1], box[1]), std::max(all[2], box[2]),
           std::max(all[3], box[3])};
    drawRectangle(inside,
                  {box[0] * fineness[0], box[1] * fineness[1], box[2] * fineness[0] - 1,
                   box[3] * fineness[1] - 1},
                  {.fill = Colour{255}, .outline = std::nullopt});
  }
  const Box extent = pixelBox(all, fineness);
  Image plain = resize(toRgb(wall), extent.size(), Filter::Lanczos);
  const double light =
      means(crop(toGrey(painting), extent))[0] / std::max(1.0, means(toGrey(plain))[0]);
  plain = mapped(std::move(plain), [&](int value) {
    return value * light;
  });
  const Image under = toRgb(painting);
  Image over = under;
  paste(over, plain, {extent.left, extent.top});
  return withAlpha(composite(over, under, inside), alphaOf(painting));
}

// The painting of the texture named, of the first card that wears it.
std::optional<Painting> paintingNamed(const Files &rooms, const std::string &name) {
  std::optional<Painting> out;
  forCards(
      rooms,
      [&](const std::string &worn) {
        return !out && worn == name;
      },
      [&](const cmb::Model &model, size_t, const Texture &texture) {
        if (!out) {
          out.emplace(model, texture);
        }
      });
  return out;
}

} // namespace

Files hiddenCards(const Files &rooms, const VineNames &names, const TexturePack *pack) {
  Files out = clearedCards(rooms, names, pack);
  struct Patch {
    Painting painting;
    std::vector<Texels> boxes;
  };
  std::map<std::string, Patch> patches;
  forCards(
      rooms,
      [&](const std::string &name) {
        return names.patch(name);
      },
      [&](const cmb::Model &model, size_t mesh, const Texture &texture) {
        auto place = patches.find(texture.name);
        if (place == patches.end()) {
          place = patches.emplace(texture.name, Patch{Painting(model, texture), {}}).first;
        }
        for (const Texels &box : wallBoxes(Card(model, mesh))) {
          place->second.boxes.push_back(box);
        }
      });
  for (const auto &[name, patch] : patches) {
    if (patch.boxes.empty()) {
      continue;
    }
    const auto named = names.walls.find(name);
    if (named == names.walls.end()) {
      throw std::runtime_error(name + ": a climbable patch with no plain wall named");
    }
    const auto wall = paintingNamed(rooms, named->second.texture);
    if (!wall) {
      throw std::runtime_error(name + ": its plain wall " + named->second.texture +
                               " is in none of its rooms");
    }
    Image plain = paintedBy(*wall, pack);
    if (!named->second.boxes.empty()) {
      plain = stacked(plain, wall->size(), named->second.boxes);
    }
    out[replacementName(patch.painting, pack)] = writePng(
        walledPatch(paintedBy(patch.painting, pack), patch.painting.size(), patch.boxes, plain));
  }
  return out;
}

} // namespace z3d::setup::vegetation
