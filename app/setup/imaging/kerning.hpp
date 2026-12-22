// The kerning of an OpenType font's GPOS table, which FreeType does not read.
#pragma once

#include "base/bytes.hpp"

#include <cstdint>
#include <vector>

namespace z3d::setup {

class Kerning {
public:
  Kerning() = default;
  // `gpos` must outlive this; an empty table kerns nothing.
  explicit Kerning(View gpos);

  // What the pen moves less (or more) after `first` when `second` follows, in the font's units. Of
  // the font as designed: a variable font's changes to it with the weight are left out.
  [[nodiscard]] int between(uint32_t first, uint32_t second) const;

private:
  View table_;
  // Each lookup's pair subtables, the first that has the pair counting.
  std::vector<std::vector<size_t>> lookups_;
};

} // namespace z3d::setup
