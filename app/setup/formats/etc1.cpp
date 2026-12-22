#include "formats/etc1.hpp"

#include "base/work.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace z3d::setup::etc1 {
namespace {

constexpr std::array<std::array<int, 2>, 8> kModifiers{
    {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}}};
// Where each half's colour and table are in the word.
constexpr std::array<std::array<uint32_t, 3>, 2> kColours{{{60, 52, 44}, {56, 48, 40}}};
constexpr std::array<uint32_t, 2> kTables{37, 34};
constexpr uint32_t kFlip = 32;
constexpr uint32_t kDifferential = 33;

using Colour = std::array<int, 3>;

int bits(uint64_t word, uint32_t shift, uint32_t mask) {
  return static_cast<int>((word >> shift) & mask);
}

// The half of its block that texel x * 4 + y is in.
size_t half(int texel, bool flip) {
  return (flip ? texel % 4 : texel / 4) >= 2 ? 1 : 0;
}

void check(Size size) {
  if (size.width <= 0 || size.height <= 0 || size.width % 8 != 0 || size.height % 8 != 0) {
    throw std::invalid_argument("an ETC1 texture of " + std::to_string(size.width) + "x" +
                                std::to_string(size.height));
  }
}

// Calls work(corner, block) with each block's left top texel, in the order the blocks are held.
template <typename Work> void eachBlock(Size size, const Work &work) {
  const int across = size.width / 8;
  forEach(static_cast<size_t>(size.height / 8), [&](size_t row) {
    size_t block = row * static_cast<size_t>(across) * 4;
    for (int tile = 0; tile < across; ++tile) {
      for (int quarter = 0; quarter < 4; ++quarter) {
        work(Place{tile * 8 + quarter % 2 * 4, static_cast<int>(row) * 8 + quarter / 2 * 4},
             block++);
      }
    }
  });
}

// A channel of 5 bits as one of 8, its high bits repeated below it.
int widened(uint32_t five) {
  return static_cast<int>((five << 3U) | (five >> 2U));
}

std::array<Colour, 2> colours(uint64_t word) {
  std::array<Colour, 2> out{};
  for (size_t c = 0; c < 3; ++c) {
    if (bits(word, kDifferential, 1) == 0) {
      out[0][c] = bits(word, kColours[0][c], 0xF) * 17;
      out[1][c] = bits(word, kColours[1][c], 0xF) * 17;
      continue;
    }
    const int first = bits(word, kColours[0][c] - 1, 0x1F);
    const int delta = bits(word, kColours[1][c], 7);
    const int second = first + (delta >= 4 ? delta - 8 : delta);
    out[0][c] = widened(static_cast<uint32_t>(first));
    out[1][c] = widened(static_cast<uint32_t>(second) & 0x1FU);
  }
  return out;
}

struct Half {
  uint64_t word = 0;
  int64_t error = 0;
};

// One half of a block: its mean in 4 bits a channel and the table that fits it best.
Half encodedHalf(const std::array<Colour, 16> &texels, size_t which, bool flip) {
  std::array<int, 8> members{};
  size_t count = 0;
  Colour sum{};
  for (int texel = 0; texel < 16; ++texel) {
    if (half(texel, flip) == which) {
      members[count++] = texel;
      for (size_t c = 0; c < 3; ++c) {
        sum[c] += texels[static_cast<size_t>(texel)][c];
      }
    }
  }
  Half out;
  Colour base{};
  for (size_t c = 0; c < 3; ++c) {
    const auto level = std::clamp(static_cast<int>(std::nearbyint(sum[c] / 8.0 / 17.0)), 0, 15);
    out.word |= static_cast<uint64_t>(level) << kColours[which][c];
    base[c] = level * 17;
  }
  uint64_t best = 0;
  out.error = std::numeric_limits<int64_t>::max();
  for (size_t table = 0; table < kModifiers.size(); ++table) {
    const auto [small, large] = kModifiers[table];
    // In the order a tie goes to; bit 0 of the index is the word's low bit, bit 1 its high one.
    const std::array<int, 4> options{small, large, -small, -large};
    std::array<Colour, 4> shown{};
    for (size_t option = 0; option < 4; ++option) {
      for (size_t c = 0; c < 3; ++c) {
        shown[option][c] = std::clamp(base[c] + options[option], 0, 255);
      }
    }
    int64_t total = 0;
    uint64_t chosen = static_cast<uint64_t>(table) << kTables[which];
    for (const int member : members) {
      const Colour &texel = texels[static_cast<size_t>(member)];
      int least = std::numeric_limits<int>::max();
      uint64_t option = 0;
      for (size_t candidate = 0; candidate < 4; ++candidate) {
        int error = 0;
        for (size_t c = 0; c < 3; ++c) {
          const int off = shown[candidate][c] - texel[c];
          error += off * off;
        }
        if (error < least) {
          least = error;
          option = candidate;
        }
      }
      total += least;
      const auto place = static_cast<uint32_t>(member);
      chosen |= ((option & 1U) << place) | ((option >> 1U) << (place + 16U));
    }
    if (total < out.error) {
      out.error = total;
      best = chosen;
    }
  }
  out.word |= best;
  return out;
}

// In individual mode, split the way that fits better.
uint64_t encodedWord(const std::array<Colour, 16> &texels) {
  Half best;
  for (const bool flip : {false, true}) {
    const Half first = encodedHalf(texels, 0, flip);
    const Half second = encodedHalf(texels, 1, flip);
    const int64_t error = first.error + second.error;
    if (!flip || error < best.error) {
      best = {first.word | second.word | (uint64_t{flip} << kFlip), error};
    }
  }
  return best.word;
}

} // namespace

Image decode(View data, Size size, bool alpha) {
  check(size);
  const size_t stride = alpha ? 16 : 8;
  const auto blocks = static_cast<size_t>(size.width) * static_cast<size_t>(size.height) / 16;
  const View held = slice(data, 0, blocks * stride);
  Image image(size, 4);
  eachBlock(size, [&](Place corner, size_t block) {
    const size_t at = block * stride;
    const uint64_t alphas = alpha ? read<uint64_t>(held, at) : ~uint64_t{0};
    const auto word = read<uint64_t>(held, at + stride - 8);
    const bool flip = bits(word, kFlip, 1) != 0;
    const auto base = colours(word);
    for (int texel = 0; texel < 16; ++texel) {
      const auto index = static_cast<uint32_t>(texel);
      const size_t which = half(texel, flip);
      const auto table = static_cast<size_t>(bits(word, kTables[which], 7));
      const int size1 = kModifiers[table][static_cast<size_t>(bits(word, index, 1))];
      const int modifier = bits(word, index + 16, 1) != 0 ? -size1 : size1;
      uint8_t *out = image.at(corner.x + texel / 4, corner.y + texel % 4);
      for (size_t c = 0; c < 3; ++c) {
        out[c] = static_cast<uint8_t>(std::clamp(base[which][c] + modifier, 0, 255));
      }
      out[3] = static_cast<uint8_t>(bits(alphas, index * 4, 0xF) * 17);
    }
  });
  return image;
}

Bytes encode(const Image &image, bool alpha) {
  check(image.size);
  if (image.channels != 4) {
    throw std::invalid_argument("ETC1 is encoded from RGBA");
  }
  const size_t stride = alpha ? 16 : 8;
  Bytes out(image.pixels.size() / 4 / 16 * stride);
  eachBlock(image.size, [&](Place corner, size_t block) {
    std::array<Colour, 16> texels{};
    uint64_t alphas = 0;
    for (int texel = 0; texel < 16; ++texel) {
      const uint8_t *from = image.at(corner.x + texel / 4, corner.y + texel % 4);
      texels[static_cast<size_t>(texel)] = {from[0], from[1], from[2]};
      alphas |= static_cast<uint64_t>((from[3] + 8) / 17) << (static_cast<uint32_t>(texel) * 4U);
    }
    const size_t at = block * stride;
    if (alpha) {
      write(out, at, alphas);
    }
    write(out, at + stride - 8, encodedWord(texels));
  });
  return out;
}

} // namespace z3d::setup::etc1
