#include "imaging/channels.hpp"

#include "imaging/arithmetic.hpp"

#include <cstdlib>
#include <stdexcept>

namespace z3d::setup {
namespace {

// A pixel at a time from `image` to one of `channels`: change(from, to).
template <typename Change> Image converted(const Image &image, int channels, const Change &change) {
  Image out(image.size, channels);
  const uint8_t *from = image.pixels.data();
  for (size_t at = 0; at < out.pixels.size(); at += static_cast<size_t>(channels)) {
    change(from, out.pixels.data() + at);
    from += image.channels;
  }
  return out;
}

template <typename Change> Image paired(const Image &a, const Image &b, const Change &change) {
  if (a.size != b.size || a.channels != b.channels) {
    throw std::invalid_argument("two images of different sizes or channels");
  }
  Image out(a.size, a.channels);
  for (size_t at = 0; at < out.pixels.size(); ++at) {
    out.pixels[at] = static_cast<uint8_t>(change(int{a.pixels[at]}, int{b.pixels[at]}));
  }
  return out;
}

bool hasAlpha(const Image &image) {
  return image.channels == 2 || image.channels == 4;
}

} // namespace

Image channel(const Image &image, int index) {
  if (index < 0 || index >= image.channels) {
    throw std::invalid_argument("an image without that channel");
  }
  return converted(image, 1, [&](const uint8_t *from, uint8_t *to) {
    *to = from[index];
  });
}

Image alphaOf(const Image &image) {
  if (!hasAlpha(image)) {
    throw std::invalid_argument("an image without alpha");
  }
  return channel(image, image.channels - 1);
}

Image merged(std::initializer_list<const Image *> channels) {
  Image out((*channels.begin())->size, static_cast<int>(channels.size()));
  size_t index = 0;
  for (const Image *one : channels) {
    if (one->channels != 1 || one->size != out.size) {
      throw std::invalid_argument("channels of different sizes");
    }
    for (size_t at = 0; at < one->pixels.size(); ++at) {
      out.pixels[at * channels.size() + index] = one->pixels[at];
    }
    ++index;
  }
  return out;
}

Image withAlpha(const Image &image, const Image &alpha) {
  if (alpha.channels != 1 || alpha.size != image.size) {
    throw std::invalid_argument("an alpha of another size");
  }
  Image out = toRgba(image);
  for (size_t at = 0; at < alpha.pixels.size(); ++at) {
    out.pixels[at * 4 + 3] = alpha.pixels[at];
  }
  return out;
}

Image toGrey(const Image &image) {
  if (image.channels < 3) {
    return channel(image, 0);
  }
  return converted(image, 1, [](const uint8_t *from, uint8_t *to) {
    *to = static_cast<uint8_t>((from[0] * 19595U + from[1] * 38470U + from[2] * 7471U + 0x8000U) >>
                               16U);
  });
}

Image toRgb(const Image &image) {
  const int last = image.channels < 3 ? 0 : 2;
  return converted(image, 3, [&](const uint8_t *from, uint8_t *to) {
    to[0] = from[0];
    to[1] = from[last / 2];
    to[2] = from[last];
  });
}

Image toRgba(const Image &image) {
  if (image.channels == 4) {
    return image;
  }
  const int last = image.channels < 3 ? 0 : 2;
  return converted(image, 4, [&](const uint8_t *from, uint8_t *to) {
    to[0] = from[0];
    to[1] = from[last / 2];
    to[2] = from[last];
    to[3] = image.channels == 2 ? from[1] : 255;
  });
}

Image toHsv(const Image &image) {
  return converted(toRgb(image), 3, [](const uint8_t *from, uint8_t *to) {
    const uint8_t most = std::max({from[0], from[1], from[2]});
    const uint8_t least = std::min({from[0], from[1], from[2]});
    to[2] = most;
    if (most == least) {
      return;
    }
    // In the reference's mix of float and double, which decides the last digit.
    const auto range = static_cast<float>(most - least);
    const float red = static_cast<float>(most - from[0]) / range;
    const float green = static_cast<float>(most - from[1]) / range;
    const float blue = static_cast<float>(most - from[2]) / range;
    float hue = 0;
    if (from[0] == most) {
      hue = blue - green;
    } else if (from[1] == most) {
      hue = static_cast<float>(2.0 + red - blue);
    } else {
      hue = static_cast<float>(4.0 + green - red);
    }
    hue = static_cast<float>(std::fmod(hue / 6.0 + 1.0, 1.0));
    to[0] = static_cast<uint8_t>(std::clamp(static_cast<int>(hue * 255.0), 0, 255));
    to[1] = static_cast<uint8_t>(
        std::clamp(static_cast<int>(range / static_cast<float>(most) * 255.0), 0, 255));
  });
}

Image premultiplied(const Image &image) {
  if (!hasAlpha(image)) {
    throw std::invalid_argument("an image without alpha");
  }
  const int alpha = image.channels - 1;
  return converted(image, image.channels, [&](const uint8_t *from, uint8_t *to) {
    for (int index = 0; index < alpha; ++index) {
      to[index] = times255(from[index], from[alpha]);
    }
    to[alpha] = from[alpha];
  });
}

Image unmultiplied(const Image &image) {
  if (!hasAlpha(image)) {
    throw std::invalid_argument("an image without alpha");
  }
  const int alpha = image.channels - 1;
  return converted(image, image.channels, [&](const uint8_t *from, uint8_t *to) {
    const int share = from[alpha];
    for (int index = 0; index < alpha; ++index) {
      to[index] = share == 0 || share == 255
                      ? from[index]
                      : static_cast<uint8_t>(std::min(255 * from[index] / share, 255));
    }
    to[alpha] = from[alpha];
  });
}

Image multiply(const Image &a, const Image &b) {
  return paired(a, b, [](int first, int second) {
    return first * second / 255;
  });
}

Image subtract(const Image &a, const Image &b) {
  return paired(a, b, [](int first, int second) {
    return std::max(first - second, 0);
  });
}

Image difference(const Image &a, const Image &b) {
  return paired(a, b, [](int first, int second) {
    return std::abs(first - second);
  });
}

Image lighter(const Image &a, const Image &b) {
  return paired(a, b, [](int first, int second) {
    return std::max(first, second);
  });
}

Image inverted(const Image &image) {
  return mapped(image, [](int value) {
    return 255 - value;
  });
}

Image offset(const Image &image, int dx, int dy) {
  const auto [width, height] = image.size;
  Image out(image.size, image.channels);
  if (width == 0 || height == 0) {
    return out;
  }
  const int right = ((dx % width) + width) % width;
  const int down = ((dy % height) + height) % height;
  const auto wrapped = static_cast<ptrdiff_t>(right) * image.channels;
  const auto row = static_cast<ptrdiff_t>(width) * image.channels;
  for (int y = 0; y < height; ++y) {
    const uint8_t *from = image.at(0, (y - down + height) % height);
    std::copy(from + row - wrapped, from + row, out.at(0, y));
    std::copy(from, from + row - wrapped, out.at(0, y) + wrapped);
  }
  return out;
}

std::optional<Box> inkBox(const Image &image) {
  const int first = hasAlpha(image) ? image.channels - 1 : 0;
  Box box{image.size.width, image.size.height, 0, 0};
  for (int y = 0; y < image.size.height; ++y) {
    for (int x = 0; x < image.size.width; ++x) {
      const uint8_t *pixel = image.at(x, y);
      if (std::any_of(pixel + first, pixel + image.channels, [](uint8_t value) {
            return value != 0;
          })) {
        box = {std::min(box.left, x), std::min(box.top, y), std::max(box.right, x + 1), y + 1};
      }
    }
  }
  return box.right == 0 ? std::nullopt : std::optional(box);
}

std::vector<double> means(const Image &image) {
  const auto channels = static_cast<size_t>(image.channels);
  std::vector<uint64_t> sums(channels);
  for (size_t at = 0; at < image.pixels.size(); ++at) {
    sums[at % channels] += image.pixels[at];
  }
  const size_t count = image.pixels.size() / channels;
  std::vector<double> out;
  out.reserve(channels);
  for (const uint64_t sum : sums) {
    out.push_back(static_cast<double>(sum) / static_cast<double>(count));
  }
  return out;
}

} // namespace z3d::setup
