#include "run_mark.hpp"

#include "app_update.hpp"
#include "bug_report_screen.hpp"
#include "crash_note.hpp"

#include <SDL3/SDL_platform.h>
#include <lucent/bug_report.h>
#include <lucent/log.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <system_error>

namespace z3d::app {
namespace {

namespace bug = lucent::bug_report;

constexpr const char *kMarkFile = "running.txt";
constexpr std::string_view kStarted = "running\n";
// The app's log starts over at this size, keeping the part before.
constexpr std::uint64_t kLogBytes = 4U << 20U;

struct Log {
  const char *file;
  const char *last;
  const char *label;
};
constexpr Log kAppLog{"z3d.log", "z3d.last.log", "The app's log of that run"};
constexpr Log kCoreLog{"z3d_core.log", "z3d_core.last.log", "The core's log of that run"};
constexpr std::array kLogs{kAppLog, kCoreLog};

std::atomic<bool> marked = false;
std::atomic<bool> noted = false;

std::filesystem::path logsOf(const std::filesystem::path &userDir) {
  return userDir / "Azahar" / "log";
}

} // namespace

RunMark::RunMark(const std::filesystem::path &userDir) {
  const std::filesystem::path logs = logsOf(userDir);
  std::error_code ignored;
  std::filesystem::create_directories(logs, ignored);
  const std::optional<std::string> last = crash_note::open(userDir / kMarkFile);
  if (!last) {
    return;
  }
  for (const Log &log : kLogs) {
    std::filesystem::rename(logs / log.file, logs / log.last, ignored);
  }
  lucent::set_log_outputs({.file = (logs / kAppLog.file).string(), .max_bytes = kLogBytes});
  if (!last->empty()) {
    std::string_view words = *last;
    if (words.starts_with(kStarted)) {
      words.remove_prefix(kStarted.size());
    }
    keepReport(words.empty() ? "It was ended from outside, with no word of its own."
                             : std::string(words),
               userDir);
  }
  noted = false;
  marked = true;
  front(true);
  crash_note::watch();
}

RunMark::~RunMark() {
  if (marked.exchange(false)) {
    if (!noted) {
      crash_note::clear();
      lucent::info("run", "ended in order");
    }
    crash_note::close();
  }
}

void RunMark::note(std::string_view words) noexcept {
  if (marked) {
    noted = true;
    lucent::error("run", "{}", words);
    crash_note::write(words);
    crash_note::write("\n");
  }
}

void RunMark::front(bool inFront) noexcept {
  if (marked && !noted) {
    crash_note::clear();
    if (inFront) {
      crash_note::write(kStarted);
    }
  }
}

void RunMark::keepReport(const std::string &words, const std::filesystem::path &userDir) {
  lucent::warn("run", "the last run ended unexpectedly: {}", words);
  std::string error;
  auto draft = bug::Draft::open(userDir / BugReportScreen::kFolder, "z3d",
                                std::chrono::system_clock::now(), error);
  if (!draft) {
    lucent::warn("run", "no report of it: {}", error);
    return;
  }
  for (const Log &log : kLogs) {
    const auto path = draft->path_for(log.last, error);
    std::error_code missing;
    if (path && std::filesystem::copy_file(logsOf(userDir) / log.last, *path, missing) &&
        !draft->attach(log.last, bug::AttachmentRole::Context, log.label, error)) {
      lucent::warn("run", "{}", error);
    }
  }
  draft->add_fact("version of the start after it", AppUpdate::version());
  draft->add_fact("platform", SDL_GetPlatform());
  if (const auto folder = draft->commit({"The app ended unexpectedly", words, {}}, error)) {
    report_ = *folder;
    lucent::info("run", "its report: {}", report_.string());
  } else {
    lucent::warn("run", "no report of it: {}", error);
  }
}

} // namespace z3d::app
