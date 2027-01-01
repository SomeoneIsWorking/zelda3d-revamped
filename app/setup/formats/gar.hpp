// GAR v2 archives (MM3D's layout bundles and actor files).
#pragma once

#include "base/bytes.hpp"

#include <string_view>

namespace z3d::setup::gar {

// Every file in the archive, by the name it was packed from.
[[nodiscard]] Files files(View data);

// Where a file's bytes are in the archive; throws for none of that name.
struct Place {
  size_t offset;
  size_t size;
};
[[nodiscard]] Place placeOf(View data, std::string_view name);

} // namespace z3d::setup::gar
