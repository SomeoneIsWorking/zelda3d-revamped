#include "imaging/kerning.hpp"

#include <bit>
#include <optional>
#include <set>

namespace z3d::setup {
namespace {

// The table's numbers have their high byte first.
uint16_t word(View table, size_t at) {
  return static_cast<uint16_t>((uint32_t{read<uint8_t>(table, at)} << 8U) |
                               read<uint8_t>(table, at + 1));
}

uint32_t tag(View table, size_t at) {
  return (uint32_t{word(table, at)} << 16U) | word(table, at + 2);
}

constexpr uint32_t kKern = 0x6B65726E; // "kern"
constexpr uint16_t kPairs = 2;
constexpr uint16_t kExtension = 9;
// Value records: which of eight numbers they hold, the pen's move across being the third.
constexpr uint16_t kAdvance = 0x0004;
constexpr uint16_t kBeforeAdvance = kAdvance - 1;

size_t valueSize(uint16_t format) {
  return static_cast<size_t>(std::popcount(format)) * 2;
}

int advanceOf(View table, size_t at, uint16_t format) {
  if ((format & kAdvance) == 0) {
    return 0;
  }
  return static_cast<int16_t>(word(table, at + valueSize(format & kBeforeAdvance)));
}

// The ranges of three words, start and end and a value, that classes and coverages share.
std::optional<std::pair<uint16_t, uint16_t>> inRanges(uint32_t glyph, View table, size_t at) {
  const uint16_t count = word(table, at);
  for (uint16_t index = 0; index < count; ++index) {
    const size_t range = at + 2 + size_t{index} * 6;
    if (glyph >= word(table, range) && glyph <= word(table, range + 2)) {
      return std::pair{word(table, range), word(table, range + 4)};
    }
  }
  return std::nullopt;
}

std::optional<uint32_t> covered(View table, size_t at, uint32_t glyph) {
  if (word(table, at) == 1) {
    const uint16_t count = word(table, at + 2);
    for (uint16_t index = 0; index < count; ++index) {
      if (word(table, at + 4 + size_t{index} * 2) == glyph) {
        return index;
      }
    }
    return std::nullopt;
  }
  const auto range = inRanges(glyph, table, at + 2);
  return range ? std::optional(range->second + glyph - range->first) : std::nullopt;
}

uint16_t classOf(View table, size_t at, uint32_t glyph) {
  if (word(table, at) == 1) {
    const uint16_t first = word(table, at + 2);
    return glyph >= first && glyph < uint32_t{first} + word(table, at + 4)
               ? word(table, at + 6 + size_t{glyph - first} * 2)
               : uint16_t{0};
  }
  const auto range = inRanges(glyph, table, at + 2);
  return range ? range->second : uint16_t{0};
}

// What one pair subtable gives the pair; none when it has no word of it.
std::optional<int> pairIn(View table, size_t at, uint32_t first, uint32_t second) {
  const auto place = covered(table, at + word(table, at + 2), first);
  if (!place) {
    return std::nullopt;
  }
  const uint16_t format = word(table, at + 4);
  const size_t record = valueSize(format) + valueSize(word(table, at + 6));
  if (word(table, at) == 1) {
    const size_t pairs = at + word(table, at + 10 + size_t{*place} * 2);
    const uint16_t count = word(table, pairs);
    for (uint16_t index = 0; index < count; ++index) {
      const size_t pair = pairs + 2 + index * (2 + record);
      if (word(table, pair) == second) {
        return advanceOf(table, pair + 2, format);
      }
    }
    return std::nullopt;
  }
  const size_t row = classOf(table, at + word(table, at + 8), first);
  const size_t column = classOf(table, at + word(table, at + 10), second);
  return advanceOf(table, at + 16 + (row * word(table, at + 14) + column) * record, format);
}

} // namespace

Kerning::Kerning(View gpos) : table_(gpos) {
  if (gpos.empty()) {
    return;
  }
  const size_t features = word(gpos, 6);
  const size_t lookups = word(gpos, 8);
  std::set<uint16_t> kerns;
  for (uint16_t index = 0; index < word(gpos, features); ++index) {
    const size_t entry = features + 2 + size_t{index} * 6;
    if (tag(gpos, entry) != kKern) {
      continue;
    }
    const size_t feature = features + word(gpos, entry + 4);
    for (uint16_t used = 0; used < word(gpos, feature + 2); ++used) {
      kerns.insert(word(gpos, feature + 4 + size_t{used} * 2));
    }
  }
  for (const uint16_t index : kerns) {
    const size_t lookup = lookups + word(gpos, lookups + 2 + size_t{index} * 2);
    std::vector<size_t> pairs;
    for (uint16_t part = 0; part < word(gpos, lookup + 4); ++part) {
      size_t at = lookup + word(gpos, lookup + 6 + size_t{part} * 2);
      uint16_t kind = word(gpos, lookup);
      if (kind == kExtension) {
        kind = word(gpos, at + 2);
        at += tag(gpos, at + 4);
      }
      if (kind == kPairs) {
        pairs.push_back(at);
      }
    }
    lookups_.push_back(std::move(pairs));
  }
}

int Kerning::between(uint32_t first, uint32_t second) const {
  int sum = 0;
  for (const std::vector<size_t> &pairs : lookups_) {
    for (const size_t at : pairs) {
      if (const auto move = pairIn(table_, at, first, second)) {
        sum += *move;
        break;
      }
    }
  }
  return sum;
}

} // namespace z3d::setup
