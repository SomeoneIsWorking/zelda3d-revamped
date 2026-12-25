#include "handed_dumps_android.hpp"

#include "base/refused.hpp"

#include <lucent/log.h>
#include <lucent/text.h>

#include <system_error>

namespace z3d::app {
namespace {

constexpr const char *kNoDump =
    "The files sent from the computer hold no dump of either game (.3ds or .cci)";

} // namespace

HandedDumps::HandedDumps(setup::PlayerFiles &player, const std::filesystem::path &user)
    : player_(player), dumps_(user / "dumps"), handed_(user) {
}

std::string HandedDumps::take() {
  if (!handed_.waiting() || (!player_.dumps().empty() && player_.roms() != dumps_)) {
    return {};
  }
  const auto found = setup::dumpsIn(player_.kit(), handed_.folder(), {});
  std::error_code unread;
  // An empty folder is one whose files an earlier start has taken.
  std::string reason =
      found.empty() && !std::filesystem::is_empty(handed_.folder(), unread) ? kNoDump : "";
  for (const auto &[title, file] : found) {
    if (!reason.empty() || player_.dumps().contains(title)) {
      continue;
    }
    const std::string name = lucent::text::utf8(file.filename());
    if (handed_.take(name, dumps_ / file.filename(), reason)) {
      lucent::info("z3d", "handed over: {} is {}", name, title);
    }
  }
  if (reason.empty()) {
    try {
      player_.takeRoms(dumps_);
    } catch (const setup::Refused &) {
      reason = kNoDump;
    }
  }
  taken_ = reason.empty();
  if (!taken_) {
    answer(reason);
  }
  return reason;
}

void HandedDumps::answer(const std::string &failure) {
  taken_ = false;
  if (!failure.empty()) {
    lucent::warn("z3d", "handed over: refused: {}", failure);
    handed_.refuse(failure);
  } else if (handed_.done()) {
    lucent::info("z3d", "handed over: done");
  } else {
    lucent::warn("z3d", "handed over: {} could not be removed",
                 lucent::text::utf8(handed_.folder()));
  }
}

} // namespace z3d::app
