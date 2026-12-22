// GAR v2 archives (MM3D's layout bundles and actor files).
#pragma once

#include "base/bytes.hpp"

namespace z3d::setup::gar {

// Every file in the archive, by the name it was packed from.
[[nodiscard]] Files files(View data);

} // namespace z3d::setup::gar
