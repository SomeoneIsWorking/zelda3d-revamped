// LzS, the LZSS wrapper around MM3D's compressed files: a 16-byte header ("LzS\x01", the unpacked
// size at 0x08), then Okumura's LZSS with a 4096-byte window and matches of 3 to 18 bytes. After
// noclip.website's src/Common/Compression/LZSS.ts (MIT, Jasper St. Pierre and contributors).
#pragma once

#include "base/bytes.hpp"

namespace z3d::setup::lzs {

// The file's contents; a file that is not LzS is returned as it is.
[[nodiscard]] Bytes unpacked(View data);

} // namespace z3d::setup::lzs
