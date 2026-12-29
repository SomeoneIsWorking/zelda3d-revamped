// The letters on the ocarina's two pages (ocarina_letters.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

// With the ocarina's buttons (ocarina_pages.cpp buildOcarinaButtons), from the same sheet.
void buildOcarinaLetters(void *promptSheet);
// The play page's own letters taken off, once its quads are in their places (initOcarinaQuads).
void hideOcarinaLetters(uintptr_t batch);

} // namespace z3dmods::oot3d
