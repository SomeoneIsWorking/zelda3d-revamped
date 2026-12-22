// CityHash64 (v1.1), the hash Azahar names custom textures by. After Azahar's
// src/common/cityhash.cpp (MIT, Copyright (c) 2011 Google, Inc.).
#pragma once

#include "base/bytes.hpp"

#include <cstdint>

namespace z3d::setup {

[[nodiscard]] uint64_t cityHash64(View data);

} // namespace z3d::setup
