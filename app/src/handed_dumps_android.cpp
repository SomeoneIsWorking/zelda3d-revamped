#include "handed_dumps_android.hpp"

#include "base/refused.hpp"

#include <android_port/handed_files.h>
#include <lucent/log.h>
#include <lucent/text.h>

namespace z3d::app {

std::string takeHandedDumps(setup::PlayerFiles &player, const std::filesystem::path &user) {
  const android_port::HandedFiles handed(user);
  if (!handed.waiting()) {
    return {};
  }
  const std::filesystem::path dumps = user / "dumps";
  std::string reason;
  for (const auto &[title, file] : setup::dumpsIn(player.kit(), handed.folder())) {
    const std::string name = lucent::text::utf8(file.filename());
    if (!handed.take(name, dumps / file.filename(), reason)) {
      break;
    }
    lucent::info("z3d", "handed over: {} is {}", name, title);
  }
  if (reason.empty()) {
    try {
      // Also finds what a start cut short had moved already.
      player.takeRoms(dumps);
    } catch (const setup::Refused &) {
      reason = "The files sent from the computer hold no dump of either game (.3ds or .cci)";
    }
  }
  if (!reason.empty()) {
    lucent::warn("z3d", "handed over: refused: {}", reason);
    handed.refuse(reason);
    return reason;
  }
  if (!handed.done()) {
    lucent::warn("z3d", "handed over: {} could not be removed",
                 lucent::text::utf8(handed.folder()));
  }
  return {};
}

} // namespace z3d::app
