#include "imaging/resize.hpp"

#include "imaging/channels.hpp"
#include "imaging/compose.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace z3d::setup {
namespace {

bool hasAlpha(const Image &image) {
  return image.channels == 2 || image.channels == 4;
}

double sinc(double x) {
  if (x == 0.0) {
    return 1.0;
  }
  x *= std::numbers::pi;
  return std::sin(x) / x;
}

// How far a filter reaches, in pixels of the smaller scale.
double reach(Filter filter) {
  switch (filter) {
  case Filter::Box:
    return 0.5;
  case Filter::Bilinear:
    return 1.0;
  case Filter::Bicubic:
    return 2.0;
  case Filter::Lanczos:
    return 3.0;
  case Filter::Nearest:
    break;
  }
  throw std::invalid_argument("a filter without weights");
}

double weigh(Filter filter, double x) {
  const double far = std::abs(x);
  switch (filter) {
  case Filter::Box:
    return x > -0.5 && x <= 0.5 ? 1.0 : 0.0;
  case Filter::Bilinear:
    return far < 1.0 ? 1.0 - far : 0.0;
  case Filter::Bicubic: {
    constexpr double kSlope = -0.5;
    if (far < 1.0) {
      return ((kSlope + 2.0) * far - (kSlope + 3.0)) * far * far + 1;
    }
    return far < 2.0 ? (((far - 5) * far + 8) * far - 4) * kSlope : 0.0;
  }
  case Filter::Lanczos:
    return -3.0 <= x && x < 3.0 ? sinc(x) * sinc(x / 3) : 0.0;
  case Filter::Nearest:
    break;
  }
  throw std::invalid_argument("a filter without weights");
}

// A stretch of a row or column.
struct Span {
  float from = 0;
  float to = 0;
};

// Weights in fixed point: the eight bits of a value and two for what overshoots leave the rest.
constexpr uint32_t kWeightBits = 32 - 8 - 2;
constexpr auto kWeightOne = static_cast<int32_t>(1U << kWeightBits);

// What each pixel of the result takes of the source: `count` weights from `first` on.
struct Weights {
  struct Taken {
    int first = 0;
    int count = 0;
  };
  std::vector<Taken> taken;
  std::vector<int32_t> weights;
  int stride = 0;
};

Weights weightsOf(int source, Span span, int result, Filter filter) {
  const double scale = static_cast<double>(span.to - span.from) / result;
  const double spread = std::max(scale, 1.0);
  const double support = reach(filter) * spread;
  Weights out;
  out.stride = static_cast<int>(std::ceil(support)) * 2 + 1;
  out.taken.resize(static_cast<size_t>(result));
  out.weights.resize(static_cast<size_t>(result) * static_cast<size_t>(out.stride));
  std::vector<double> exact(static_cast<size_t>(out.stride));
  const double inverse = 1.0 / spread;
  for (int index = 0; index < result; ++index) {
    const double center = span.from + (index + 0.5) * scale;
    // Cut to a whole number, as the reference does: not rounded where it is below 0.
    const double from = center - support + 0.5;
    const double to = center + support + 0.5;
    const int first = std::max(static_cast<int>(from), 0);
    const int count = std::min(static_cast<int>(to), source) - first;
    double sum = 0.0;
    for (int at = 0; at < count; ++at) {
      exact[static_cast<size_t>(at)] = weigh(filter, (at + first - center + 0.5) * inverse);
      sum += exact[static_cast<size_t>(at)];
    }
    int32_t *weights = out.weights.data() + static_cast<ptrdiff_t>(index) * out.stride;
    for (int at = 0; at < count; ++at) {
      const double weight =
          sum != 0.0 ? exact[static_cast<size_t>(at)] / sum : exact[static_cast<size_t>(at)];
      weights[at] = static_cast<int32_t>((weight < 0 ? -0.5 : 0.5) + weight * kWeightOne);
    }
    out.taken[static_cast<size_t>(index)] = {first, count};
  }
  return out;
}

uint8_t rounded(int32_t sum) {
  const uint32_t whole = static_cast<uint32_t>(std::max(sum, 0)) >> kWeightBits;
  return static_cast<uint8_t>(std::min(whole, 255U));
}

template <int Channels> Image acrossOf(const Image &image, const Weights &weights) {
  const int width = static_cast<int>(weights.taken.size());
  Image out({width, image.size.height}, Channels);
  for (int y = 0; y < image.size.height; ++y) {
    const uint8_t *row = image.at(0, y);
    uint8_t *to = out.at(0, y);
    for (int x = 0; x < width; ++x, to += Channels) {
      const auto [first, count] = weights.taken[static_cast<size_t>(x)];
      const int32_t *weight = weights.weights.data() + static_cast<ptrdiff_t>(x) * weights.stride;
      std::array<int32_t, Channels> sums{};
      sums.fill(kWeightOne / 2);
      const uint8_t *from = row + static_cast<ptrdiff_t>(first) * Channels;
      for (int at = 0; at < count; ++at, from += Channels) {
        for (size_t index = 0; index < Channels; ++index) {
          sums[index] += from[index] * weight[at];
        }
      }
      for (size_t index = 0; index < Channels; ++index) {
        to[index] = rounded(sums[index]);
      }
    }
  }
  return out;
}

Image across(const Image &image, const Weights &weights) {
  switch (image.channels) {
  case 1:
    return acrossOf<1>(image, weights);
  case 2:
    return acrossOf<2>(image, weights);
  case 3:
    return acrossOf<3>(image, weights);
  default:
    return acrossOf<4>(image, weights);
  }
}

Image down(const Image &image, const Weights &weights) {
  const int height = static_cast<int>(weights.taken.size());
  Image out({image.size.width, height}, image.channels);
  const auto values = static_cast<size_t>(image.size.width) * static_cast<size_t>(image.channels);
  std::vector<int32_t> sums(values);
  for (int y = 0; y < height; ++y) {
    const auto [first, count] = weights.taken[static_cast<size_t>(y)];
    const int32_t *weight = weights.weights.data() + static_cast<ptrdiff_t>(y) * weights.stride;
    std::fill(sums.begin(), sums.end(), kWeightOne / 2);
    for (int at = 0; at < count; ++at) {
      const uint8_t *row = image.at(0, first + at);
      for (size_t index = 0; index < values; ++index) {
        sums[index] += row[index] * weight[at];
      }
    }
    uint8_t *to = out.at(0, y);
    for (size_t index = 0; index < values; ++index) {
      to[index] = rounded(sums[index]);
    }
  }
  return out;
}

Image nearest(const Image &image, Size size) {
  const auto places = [](int source, int result) {
    const double step = static_cast<double>(source) / result;
    std::vector<int> out;
    // Added up rather than multiplied: the sum's rounding picks the pixel.
    double at = step * 0.5;
    for (int index = 0; index < result; ++index, at += step) {
      out.push_back(static_cast<int>(at));
    }
    return out;
  };
  const std::vector<int> columns = places(image.size.width, size.width);
  const std::vector<int> rows = places(image.size.height, size.height);
  Image out(size, image.channels);
  for (int y = 0; y < size.height; ++y) {
    for (int x = 0; x < size.width; ++x) {
      const int column = columns[static_cast<size_t>(x)];
      const int row = rows[static_cast<size_t>(y)];
      if (column < image.size.width && row < image.size.height) {
        std::copy_n(image.at(column, row), image.channels, out.at(x, y));
      }
    }
  }
  return out;
}

// The source's `columns` and `rows` filtered to `size`, each channel on its own.
Image resampled(const Image &image, Size size, Filter filter, Span columns, Span rows) {
  const Size from = image.size;
  const bool sameWidth =
      size.width == from.width && columns.from == 0 && columns.to == static_cast<float>(size.width);
  const bool sameHeight =
      size.height == from.height && rows.from == 0 && rows.to == static_cast<float>(size.height);
  const auto acrossTo = [&](const Image &source) {
    return sameWidth ? source : across(source, weightsOf(from.width, columns, size.width, filter));
  };
  const auto downTo = [&](const Image &source) {
    return sameHeight ? source : down(source, weightsOf(from.height, rows, size.height, filter));
  };
  // Both orders round alike but not the same.
  const int shorter = from.height - size.height;
  const bool downFirst = shorter > 0 && shorter > (from.width - size.width) * 2;
  return downFirst ? acrossTo(downTo(image)) : downTo(acrossTo(image));
}

void requireSizes(const Image &image, Size size) {
  if (size.width < 1 || size.height < 1 || image.size.width < 1 || image.size.height < 1) {
    throw std::invalid_argument("an image resized from or to nothing");
  }
}

// `box` of the image, each `columns` by `rows` of it to their mean, those at its far edges fewer.
Image reducedApart(const Image &image, int columns, int rows, Box box) {
  const Size from = box.size();
  Image out({(from.width - 1) / columns + 1, (from.height - 1) / rows + 1}, image.channels);
  for (int y = 0; y < out.size.height; ++y) {
    const int top = box.top + y * rows;
    const int bottom = std::min(top + rows, box.bottom);
    for (int x = 0; x < out.size.width; ++x) {
      const int left = box.left + x * columns;
      const int right = std::min(left + columns, box.right);
      const auto count = static_cast<uint32_t>((right - left) * (bottom - top));
      // The division as a multiplication in fixed point, through the reference's float.
      const auto multiplier = static_cast<uint32_t>(0x1p32F / static_cast<float>(256U * count));
      for (int index = 0; index < image.channels; ++index) {
        uint32_t sum = count / 2;
        for (int row = top; row < bottom; ++row) {
          const uint8_t *value = image.at(left, row) + index;
          for (int column = left; column < right; ++column, value += image.channels) {
            sum += *value;
          }
        }
        out.at(x, y)[index] = static_cast<uint8_t>((sum * multiplier) >> 24U);
      }
    }
  }
  return out;
}

// Reduced by whole factors to about twice the size, then filtered: thumbnail's two steps.
Image thumbnailApart(const Image &image, Size size, Filter filter) {
  constexpr double kGap = 2.0;
  const auto factor = [&](int from, int to) {
    return std::max(static_cast<int>(static_cast<double>(from) / to / kGap), 1);
  };
  const int columns = factor(image.size.width, size.width);
  const int rows = factor(image.size.height, size.height);
  const Span width{0, static_cast<float>(image.size.width)};
  const Span height{0, static_cast<float>(image.size.height)};
  if (columns == 1 && rows == 1) {
    return resampled(image, size, filter, width, height);
  }
  const Image reduced =
      reducedApart(image, columns, rows, {0, 0, image.size.width, image.size.height});
  return resampled(reduced, size, filter,
                   {0, static_cast<float>(static_cast<double>(image.size.width) / columns)},
                   {0, static_cast<float>(static_cast<double>(image.size.height) / rows)});
}

// The curve through four values a step apart, `d` of the way from the second to the third.
double cubic(const std::array<double, 4> &values, double d) {
  const auto [v1, v2, v3, v4] = values;
  const double p1 = v2;
  const double p2 = -v1 + v3;
  const double p3 = 2 * (v1 - v2) + v3 - v4;
  const double p4 = -v1 + v2 - v3 + v4;
  return p1 + d * (p2 + d * (p3 + d * p4));
}

// The image at (x, y), its pixels' centres at halves; false outside it.
bool sampled(const Image &image, double x, double y, uint8_t *to) {
  const auto [width, height] = image.size;
  if (x < 0.0 || x >= width || y < 0.0 || y >= height) {
    return false;
  }
  x -= 0.5;
  y -= 0.5;
  const int left = static_cast<int>(std::floor(x));
  const int top = static_cast<int>(std::floor(y));
  const double dx = x - left;
  const double dy = y - top;
  std::array<int, 4> columns{};
  for (int at = 0; at < 4; ++at) {
    columns[static_cast<size_t>(at)] = std::clamp(left - 1 + at, 0, width - 1);
  }
  for (int index = 0; index < image.channels; ++index) {
    std::array<double, 4> rows{};
    for (int at = 0; at < 4; ++at) {
      const int row = top - 1 + at;
      if (at > 0 && (row < 0 || row >= height)) {
        rows[static_cast<size_t>(at)] = rows[static_cast<size_t>(at - 1)];
        continue;
      }
      const auto value = [&](size_t column) {
        return static_cast<double>(
            *(image.at(columns[column], std::clamp(row, 0, height - 1)) + index));
      };
      rows[static_cast<size_t>(at)] = cubic({value(0), value(1), value(2), value(3)}, dx);
    }
    to[index] = static_cast<uint8_t>(std::clamp(cubic(rows, dy), 0.0, 255.0));
  }
  return true;
}

} // namespace

Image resizeApart(const Image &image, Size size, Filter filter) {
  if (size == image.size) {
    return image;
  }
  requireSizes(image, size);
  if (filter == Filter::Nearest) {
    return nearest(image, size);
  }
  return resampled(image, size, filter, {0, static_cast<float>(image.size.width)},
                   {0, static_cast<float>(image.size.height)});
}

Image resize(const Image &image, Size size, Filter filter) {
  if (size == image.size || filter == Filter::Nearest || !hasAlpha(image)) {
    return resizeApart(image, size, filter);
  }
  return unmultiplied(resizeApart(premultiplied(image), size, filter));
}

Image reduce(const Image &image, int factor) {
  if (factor == 1) {
    return image;
  }
  const Box whole{0, 0, image.size.width, image.size.height};
  return hasAlpha(image) ? unmultiplied(reducedApart(premultiplied(image), factor, factor, whole))
                         : reducedApart(image, factor, factor, whole);
}

Image thumbnail(const Image &image, Size limit, Filter filter) {
  if (limit.width >= image.size.width && limit.height >= image.size.height) {
    return image;
  }
  const double aspect = static_cast<double>(image.size.width) / image.size.height;
  // The whole number beside `side` whose shape is nearest the image's, the lower of two alike.
  const auto nearer = [](double side, const auto &miss) {
    const int low = static_cast<int>(std::floor(side));
    const int high = static_cast<int>(std::ceil(side));
    return std::max(miss(high) < miss(low) ? high : low, 1);
  };
  Size size = limit;
  if (static_cast<double>(limit.width) / limit.height >= aspect) {
    size.width = nearer(limit.height * aspect, [&](int side) {
      return std::abs(aspect - static_cast<double>(side) / limit.height);
    });
  } else {
    size.height = nearer(limit.width / aspect, [&](int side) {
      return side == 0 ? 0.0 : std::abs(aspect - static_cast<double>(limit.width) / side);
    });
  }
  if (size == image.size) {
    return image;
  }
  return hasAlpha(image) ? unmultiplied(thumbnailApart(premultiplied(image), size, filter))
                         : thumbnailApart(image, size, filter);
}

Image meshApart(const Image &image, std::span<const MeshCell> cells) {
  Image out(image.size, image.channels);
  for (const auto &[target, quad] : cells) {
    const double across = 1.0 / (target.right - target.left);
    const double along = 1.0 / (target.bottom - target.top);
    const auto terms = [&](size_t axis) {
      const double first = quad[axis];
      const double low = quad[2 + axis];
      const double far = quad[4 + axis];
      const double high = quad[6 + axis];
      return std::array{first, (high - first) * across, (low - first) * along,
                        (far - low - high + first) * across * along};
    };
    const std::array<double, 4> xs = terms(0);
    const std::array<double, 4> ys = terms(1);
    const Box to{std::max(target.left, 0), std::max(target.top, 0),
                 std::min(target.right, image.size.width),
                 std::min(target.bottom, image.size.height)};
    for (int y = to.top; y < to.bottom; ++y) {
      for (int x = to.left; x < to.right; ++x) {
        const double column = x - to.left + 0.5;
        const double row = y - to.top + 0.5;
        const auto placed = [&](const std::array<double, 4> &a) {
          return a[0] + a[1] * column + a[2] * row + a[3] * column * row;
        };
        if (!sampled(image, placed(xs), placed(ys), out.at(x, y))) {
          std::fill_n(out.at(x, y), image.channels, uint8_t{0});
        }
      }
    }
  }
  return out;
}

Image turned(const Image &image, int quarters) {
  const int turns = ((quarters % 4) + 4) % 4;
  const auto [width, height] = image.size;
  Image out(turns % 2 == 0 ? image.size : Size{height, width}, image.channels);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::array<Place, 4> places{
          {{x, y}, {height - 1 - y, x}, {width - 1 - x, height - 1 - y}, {y, width - 1 - x}}};
      const Place to = places[static_cast<size_t>(turns)];
      std::copy_n(image.at(x, y), image.channels, out.at(to.x, to.y));
    }
  }
  return out;
}

Image upsideDown(const Image &image) {
  Image out(image.size, image.channels);
  const size_t row = static_cast<size_t>(image.size.width) * static_cast<size_t>(image.channels);
  for (int y = 0; y < image.size.height; ++y) {
    std::copy_n(image.at(0, image.size.height - 1 - y), row, out.at(0, y));
  }
  return out;
}

} // namespace z3d::setup
