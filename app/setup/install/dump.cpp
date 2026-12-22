#include "install/dump.hpp"

#include "base/refused.hpp"
#include "formats/digest.hpp"

#include <lucent/text.h>

#include <utility>

namespace z3d::setup {

Dump readDump(const GameSet &set, const std::filesystem::path &file) {
  ctr::Ncch game = ctr::Ncch::open(file);
  Bytes code = game.titleId() == set.titleId ? game.code() : Bytes();
  if (code.empty() || sha256(code) != set.codeDigest) {
    throw Refused(lucent::text::utf8(file.filename()) +
                  " is not the dump this setup was made for\nIt needs " + set.dump);
  }
  return {std::move(game), std::move(code)};
}

} // namespace z3d::setup
