#include "imaging/pack_fixes.hpp"

#include "base/work.hpp"
#include "imaging/channels.hpp"
#include "imaging/compose.hpp"
#include "imaging/png.hpp"
#include "imaging/resize.hpp"
#include "imaging/tables.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include <iterator>

namespace z3d::setup {
namespace {

// A cell's corners are taken just inside it, so a band's hard edge belongs to one side.
constexpr double kInside = 1e-6;

struct Knot {
  double pack = 0;
  double game = 0;
};
using Knots = std::vector<Knot>;

Knots knotsOf(const json::Value &value) {
  Knots out;
  for (const json::Value &knot : json::array(value)) {
    const std::vector<double> pair = numbers(knot);
    out.push_back({pair.at(0), pair.at(1)});
  }
  if (out.size() < 2) {
    throw std::runtime_error("a pack fix wants two knots or more");
  }
  return out;
}

// The pack's coordinate the knots put at the game's `game`.
double packAt(const Knots &knots, double game) {
  const auto above = std::upper_bound(knots.begin() + 1, knots.end() - 1, game,
                                      [](double value, const Knot &knot) {
                                        return value < knot.game;
                                      });
  const Knot &a = *(above - 1);
  const Knot &b = *above;
  return a.pack + (game - a.game) * (b.pack - a.pack) / (b.game - a.game);
}

struct Band {
  double start = 0;
  double end = 0;
  double feather = 0;
  Knots rows;

  [[nodiscard]] double weight(double column) const {
    if (column < start || column > end) {
      return 0;
    }
    if (feather == 0) {
      return 1;
    }
    return std::min({1.0, (column - start) / feather, (end - column) / feather});
  }
};

// The pack's row (after the columns moved) the bands put at the game's `row` in `column`.
double rowAt(const std::vector<Band> &bands, double column, double row) {
  double source = row;
  for (const Band &band : bands) {
    source += band.weight(column) * (packAt(band.rows, row) - source);
  }
  return source;
}

// The art moved by the columns' and the bands' knots.
Image moved(const Image &image, const json::Value &entry, Size game, double scale) {
  const json::Value *listed = entry.find("columns");
  const double width = game.width;
  const Knots columns = listed == nullptr ? Knots{{0, 0}, {width, width}} : knotsOf(*listed);
  std::vector<Band> bands;
  for (const json::Value &band : entries(entry, "band")) {
    bands.push_back({.start = json::real(json::at(band, "from")),
                     .end = json::real(band, "to", width),
                     .feather = json::real(band, "feather", 0),
                     .rows = knotsOf(json::at(band, "rows"))});
  }
  std::set<double> xs{0, width};
  std::set<double> ys{0, static_cast<double>(game.height)};
  for (const Knot &knot : columns) {
    xs.insert(knot.game);
  }
  for (const Band &band : bands) {
    xs.insert({band.start, band.start + band.feather, band.end - band.feather, band.end});
    for (const Knot &knot : band.rows) {
      ys.insert(knot.game);
    }
  }
  std::erase_if(xs, [&](double x) {
    return x < 0 || x > width;
  });
  std::erase_if(ys, [&](double y) {
    return y < 0 || y > game.height;
  });
  std::vector<MeshCell> mesh;
  for (auto left = xs.begin(), right = std::next(left); right != xs.end(); ++left, ++right) {
    for (auto top = ys.begin(), bottom = std::next(top); bottom != ys.end(); ++top, ++bottom) {
      MeshCell cell{.target = {whole(*left * scale), whole(*top * scale), whole(*right * scale),
                               whole(*bottom * scale)},
                    .quad = {}};
      if (cell.target.size().width == 0 || cell.target.size().height == 0) {
        continue;
      }
      const double near = *left + kInside;
      const double far = *right - kInside;
      size_t at = 0;
      for (const auto &[column, row] : {std::pair(near, *top), std::pair(near, *bottom),
                                        std::pair(far, *bottom), std::pair(far, *top)}) {
        cell.quad[at++] = packAt(columns, column) * scale;
        cell.quad[at++] = rowAt(bands, column, row) * scale;
      }
      mesh.push_back(cell);
    }
  }
  return meshApart(image, mesh);
}

// Recoloured to `tone` at its mean, each texel as light against it as before.
Image toned(const Image &image, const std::vector<double> &tone) {
  const Image light = toGrey(image);
  const double mean = means(light).front();
  std::array<Image, 3> colour;
  for (size_t index = 0; index < colour.size(); ++index) {
    const double scale = tone.at(index) / (mean == 0 ? 1 : mean);
    colour[index] = mapped(light, [scale](int value) {
      return value * scale;
    });
  }
  const Image alpha = alphaOf(image);
  return merged({&colour[0], &colour[1], &colour[2], &alpha});
}

void copy(Image &image, const Image &unpainted, const json::Value &entry, double scale) {
  const Box target = scaledBox(json::at(entry, "to"), scale);
  Image piece = turned(crop(unpainted, scaledBox(json::at(entry, "from"), scale)),
                       static_cast<int>(json::integer(entry, "turn", 0)));
  piece = resizeApart(piece, target.size(), Filter::Lanczos);
  if (const json::Value *tone = entry.find("tone")) {
    piece = toned(piece, numbers(*tone));
  }
  if (const json::Value *share = entry.find("blend")) {
    piece = blend(crop(image, target), piece, json::real(*share));
  }
  paste(image, piece, {target.left, target.top});
}

// A join's two lines made the same art.
Image joined(const Image &image, const json::Value &join, Size game, double scale) {
  const json::Value *rows = join.find("rows");
  const bool across = rows != nullptr;
  const std::vector<double> lines = numbers(across ? *rows : json::at(join, "columns"));
  const int first = whole(lines.at(0) * scale);
  const int second = whole(lines.at(1) * scale);
  const int low = whole(json::real(join, "from", 0) * scale);
  const int high = whole(json::real(join, "to", across ? game.width : game.height) * scale);
  const int reach = whole(json::real(json::at(join, "width")) * scale);
  // Premultiplied, so a clear texel's colour does not tint the art it is faded with.
  const Image source = premultiplied(image);
  Image out = source;
  for (int offset = -reach; offset < reach; ++offset) {
    // Halfway at the lines, eased to nothing `reach` away.
    const double x = 1 - std::abs(offset + 0.5) / reach;
    const double share = 0.5 * x * x * (3 - 2 * x);
    const auto lineAt = [&](int line) {
      return across ? Box{low, line + offset, high, line + offset + 1}
                    : Box{line + offset, low, line + offset + 1, high};
    };
    const Box here = lineAt(first);
    const Box there = lineAt(second);
    const Image a = crop(source, here);
    const Image b = crop(source, there);
    paste(out, blend(a, b, share), {here.left, here.top});
    paste(out, blend(b, a, share), {there.left, there.top});
  }
  return unmultiplied(out);
}

Image fixed(const Image &image, const json::Value &entry, Size game) {
  const double scale = static_cast<double>(image.size.width) / game.width;
  Image out = moved(image, entry, game, scale);
  const Image unpainted = out;
  for (const json::Value &piece : entries(entry, "copy")) {
    copy(out, unpainted, piece, scale);
  }
  for (const json::Value &join : entries(entry, "join")) {
    out = joined(out, join, game, scale);
  }
  return out;
}

// The game's texture's size in its pack image's name, tex1_<width>x<height>_...
Size sizeIn(const std::string &name) {
  constexpr std::string_view kStart = "tex1_";
  const char *const end = name.data() + name.size();
  Size size;
  if (name.starts_with(kStart)) {
    const auto width = std::from_chars(name.data() + kStart.size(), end, size.width);
    if (width.ec == std::errc() && width.ptr != end && *width.ptr == 'x' &&
        std::from_chars(width.ptr + 1, end, size.height).ec == std::errc()) {
      return size;
    }
  }
  throw std::runtime_error(name + ": the name has no texture size");
}

json::Value tableOf(const Kit &kit, std::string_view table) {
  // The set names the table as we write it; the kit's is JSON.
  const auto file = (std::filesystem::path("sets") / table).replace_extension(".json");
  return kit.table(file.generic_string());
}

} // namespace

std::vector<std::string> leftOutImages(const Kit &kit, std::string_view table) {
  const json::Value document = tableOf(kit, table);
  std::vector<std::string> names;
  for (const json::Value &file : entries(document, "left_out")) {
    names.push_back(std::filesystem::path(json::string(file)).filename().string());
  }
  return names;
}

Files fixedImages(const Kit &kit, std::string_view table, const std::filesystem::path &pack) {
  const json::Value document = tableOf(kit, table);
  const json::Array &images = json::array(json::at(document, "image"));
  const auto made = each(images, [&](const json::Value &entry) {
    const std::filesystem::path path = pack / json::string(json::at(entry, "file"));
    const std::string name = path.filename().string();
    return std::pair(name, writePng(fixed(readPng(path), entry, sizeIn(name))));
  });
  return {made.begin(), made.end()};
}

} // namespace z3d::setup
