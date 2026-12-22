#include "install/dump.hpp"

#include "base/refused.hpp"
#include "formats/digest.hpp"

#include <lucent/text.h>

#include <string>
#include <utility>

namespace z3d::setup {

Dump readDump(const GameSet &set, const std::filesystem::path &file) {
  ctr::Ncch game = ctr::Ncch::open(file);
  const std::string name = lucent::text::utf8(file.filename());
  if (game.titleId() != set.titleId) {
    throw Refused(name + " is not the dump this setup was made for\nThe app needs " + set.dump);
  }
  Bytes code = game.code();
  if (sha256(code) != set.codeDigest) {
    throw Refused(name + " is another edition of the game, or a changed one\nThe app needs " + set.dump + "\n" +
                  set.refusedEdition + " is not supported");
  }
  return {std::move(game), std::move(code)};
}

} // namespace z3d::setup
