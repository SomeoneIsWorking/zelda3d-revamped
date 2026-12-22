// BPS patches (beat's format), each for one exact source file.
#pragma once

#include "base/bytes.hpp"

namespace z3d::setup::bps {

// The source patched; throws when the patch is damaged or made for another source.
[[nodiscard]] Bytes apply(View patch, View source);

} // namespace z3d::setup::bps
