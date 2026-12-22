#include "formats/pica_texture.hpp"

#include "formats/cityhash.hpp"
#include "formats/etc1.hpp"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace z3d::setup::pica {
namespace {

struct Format {
  uint32_t gl;
  // Azahar's VideoCore::PixelFormat, as pack file names spell it.
  int number;
  size_t texelBits;
};
constexpr std::array<Format, 5> kFormats{
    {{kRgba4, 4, 16}, {kIa4, 9, 8}, {kA4, 11, 4}, {kEtc1, 12, 4}, {kEtc1A4, 13, 8}}};

const Format *find(uint32_t gl) {
  const auto *const found =
      std::find_if(kFormats.begin(), kFormats.end(), [&](const Format &format) {
        return format.gl == gl;
      });
  return found == kFormats.end() ? nullptr : found;
}

[[noreturn]] void unknown(uint32_t format, const char *what) {
  std::array<char, 64> text{};
  std::snprintf(text.data(), text.size(), "texture format 0x%08X is not %s", format, what);
  throw std::runtime_error(text.data());
}

const Format &known(uint32_t gl) {
  const Format *const format = find(gl);
  if (format == nullptr) {
    unknown(gl, "known");
  }
  return *format;
}

// A texel's place in a texture held in 8x8 tiles, each in Morton order.
size_t place(int x, int y, int width) {
  const auto spread = [](int side) {
    const auto bits = static_cast<uint32_t>(side);
    return (bits & 1U) | ((bits & 2U) << 1U) | ((bits & 4U) << 2U);
  };
  const int tile = y / 8 * (width / 8) + x / 8;
  return static_cast<size_t>(tile) * 64 + (spread(x) | (spread(y) << 1U));
}

void check(Size size) {
  if (size.width <= 0 || size.height <= 0 || size.width % 8 != 0 || size.height % 8 != 0) {
    throw std::invalid_argument("a tiled texture of " + std::to_string(size.width) + "x" +
                                std::to_string(size.height));
  }
}

// Calls work(texel, place) with each texel and its place in the tiles.
template <typename Work> void eachTexel(Size size, const Work &work) {
  check(size);
  for (int y = 0; y < size.height; ++y) {
    for (int x = 0; x < size.width; ++x) {
      work(Place{x, y}, place(x, y, size.width));
    }
  }
}

void want(const Image &image, int channels) {
  if (image.channels != channels) {
    throw std::invalid_argument("a texture of " + std::to_string(channels) + " channels from " +
                                std::to_string(image.channels));
  }
}

uint32_t level(uint8_t value) {
  return (value + 8U) / 17U;
}

} // namespace

bool packed(uint32_t format) {
  return find(format) != nullptr;
}

size_t levelSize(Size size, uint32_t format) {
  return static_cast<size_t>(size.width) * static_cast<size_t>(size.height) *
         known(format).texelBits / 8;
}

Image decode(View data, Size size, uint32_t format) {
  if (format == kRgb565) {
    check(size);
    const View texels =
        slice(data, 0, static_cast<size_t>(size.width) * static_cast<size_t>(size.height) * 2);
    Image image(size, 4, 255);
    eachTexel(size, [&](Place texel, size_t from) {
      const uint32_t word = read<uint16_t>(texels, from * 2);
      uint8_t *const out = image.at(texel.x, texel.y);
      out[0] = static_cast<uint8_t>((word >> 11U) * 255U / 31U);
      out[1] = static_cast<uint8_t>((word >> 5U & 63U) * 255U / 63U);
      out[2] = static_cast<uint8_t>((word & 31U) * 255U / 31U);
    });
    return image;
  }
  if (format == kEtc1 || format == kEtc1A4) {
    return etc1::decode(data, size, format == kEtc1A4);
  }
  if (format != kA4 && format != kIa4 && format != kRgba4) {
    unknown(format, "decoded");
  }
  check(size);
  const View held = slice(data, 0, levelSize(size, format));
  Image image(size, 4);
  eachTexel(size, [&](Place texel, size_t from) {
    uint8_t *const out = image.at(texel.x, texel.y);
    if (format == kA4) {
      out[3] = static_cast<uint8_t>(((uint32_t{held[from / 2]} >> (from % 2 * 4)) & 15U) * 17U);
      return;
    }
    if (format == kIa4) {
      std::fill_n(out, 3, static_cast<uint8_t>((held[from] >> 4U) * 17U));
      out[3] = static_cast<uint8_t>((held[from] & 15U) * 17U);
      return;
    }
    const uint32_t word = read<uint16_t>(held, from * 2);
    for (uint32_t channel = 0; channel < 4; ++channel) {
      out[channel] = static_cast<uint8_t>(((word >> (12U - channel * 4U)) & 15U) * 17U);
    }
  });
  return image;
}

Bytes encodeA4(const Image &alpha) {
  want(alpha, 1);
  Bytes out(levelSize(alpha.size, kA4));
  eachTexel(alpha.size, [&](Place texel, size_t to) {
    out[to / 2] =
        static_cast<uint8_t>(out[to / 2] | (level(*alpha.at(texel.x, texel.y)) << (to % 2 * 4)));
  });
  return out;
}

Bytes encodeIa4(const Image &image) {
  want(image, 2);
  Bytes out(levelSize(image.size, kIa4));
  eachTexel(image.size, [&](Place texel, size_t to) {
    const uint8_t *const from = image.at(texel.x, texel.y);
    out[to] = static_cast<uint8_t>((level(from[0]) << 4U) | level(from[1]));
  });
  return out;
}

Bytes encodeRgba4(const Image &image) {
  want(image, 4);
  Bytes out(levelSize(image.size, kRgba4));
  eachTexel(image.size, [&](Place texel, size_t to) {
    const uint8_t *const from = image.at(texel.x, texel.y);
    write(out, to * 2,
          static_cast<uint16_t>((level(from[0]) << 12U) | (level(from[1]) << 8U) |
                                (level(from[2]) << 4U) | level(from[3])));
  });
  return out;
}

uint64_t decodedHash(const Image &image, uint32_t format) {
  want(image, 4);
  (void)known(format);
  Bytes rows;
  rows.reserve(image.pixels.size());
  for (int y = image.size.height - 1; y >= 0; --y) {
    const uint8_t *const row = image.at(0, y);
    const uint8_t *const end = row + static_cast<ptrdiff_t>(image.size.width) * 4;
    if (format != kRgba4) {
      rows.insert(rows.end(), row, end);
      continue;
    }
    for (const uint8_t *texel = row; texel != end; texel += 4) {
      append(rows, static_cast<uint16_t>((texel[0] / 17U << 12U) | (texel[1] / 17U << 8U) |
                                         (texel[2] / 17U << 4U) | texel[3] / 17U));
    }
  }
  return cityHash64(rows);
}

std::string packName(const Image &image, View data, uint32_t format, bool newHash) {
  const uint64_t hash = newHash ? cityHash64(data) : decodedHash(image, format);
  std::array<char, 80> text{};
  std::snprintf(text.data(), text.size(), "tex1_%dx%d_%016llX_%d_mip0.png", image.size.width,
                image.size.height, static_cast<unsigned long long>(hash), known(format).number);
  return text.data();
}

} // namespace z3d::setup::pica
