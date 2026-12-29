// Texture pack images whose art is off the game's layout of the texture, moved back onto it.
//
// A pack image replaces a game texture by name, and the game samples it at the game's own
// coordinates: art the pack drew elsewhere shows on the wrong faces. A set's texture entry names a
// table (`fixes`, under sets/pack-fixes/) of such images, each by its path in the pack (`file`),
// with knots in the game's texels, `[pack, game]`: the pack's column (`columns`) or row (a `band`'s
// `rows`) at the first lies at the second. Between knots the pack's art is stretched straight. A
// band moves the rows of the game's columns `from` to `to` (default: the right edge); a later band
// lies over the earlier ones there, blended into them across its `feather` texels at each side. The
// columns are moved before the rows. A `copy` then paints a box of the moved image (`from`, `[left,
// top, right, bottom]` in the game's texels, read before any copy) over another (`to`), turned a
// quarter clockwise `turn` times first, recoloured to `tone` (`[r, g, b]`, its mean) if given, and
// laid over it at `blend` (default 1): for faces whose art the pack drew as something else. Last, a
// `join` makes two rows (`rows`, `[a, b]`, between the columns `from` and `to`) or two columns
// (`columns`, between the rows `from` and `to`) of the game's texels, where the game's faces meet a
// part of the texture away from each other, the same art: within `width` texels each side of the
// two lines each texel is crossfaded towards the texel as far from the other line, halfway at the
// lines, so a face ending at one continues into the face starting at the other. The game texture's
// size is the file name's (`tex1_<w>x<h>_...`). Each image is rebuilt from the pack's own file on
// every install, keeping its alpha; colour and alpha are resampled apart, since the pack's alpha is
// low (under 10 on the chest's wood) and premultiplied colour would keep a tenth of its levels. The
// set leaves the pack's copy out (Azahar keeps one texture per hash). The table's `left_out` names
// images of the pack the set does without, so the game's own art shows.
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup {

// Each image of `table` (a file of sets/) rebuilt from the pack in `pack`, by its file name.
[[nodiscard]] Files fixedImages(const Kit &kit, std::string_view table,
                                const std::filesystem::path &pack);

// The file names of the pack's images `table` leaves out.
[[nodiscard]] std::vector<std::string> leftOutImages(const Kit &kit, std::string_view table);

} // namespace z3d::setup
