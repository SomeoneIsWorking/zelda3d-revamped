// How a run ended, for the next one to say. While the app runs in front a mark is on the disk; an
// orderly end empties it, and so does Android's taking the app to the background, where the system
// may end it unasked. A crash writes what it was into the mark (crash_note.hpp), and a run that was
// killed leaves it as it is. A start that finds one keeps a report with the last run's logs beside
// the player's own (bug_report_screen.hpp).
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace z3d::app {

class RunMark {
public:
  // Puts the last run's logs aside, names the app's own log's file and sets this run's mark. Before
  // the core opens its log. One at a time: the mark is the process's. A second app on the same user
  // folder leaves the first one's mark and logs alone.
  explicit RunMark(const std::filesystem::path &userDir);
  ~RunMark();
  RunMark(const RunMark &) = delete;
  RunMark &operator=(const RunMark &) = delete;
  RunMark(RunMark &&) = delete;
  RunMark &operator=(RunMark &&) = delete;

  // The last run's report, or empty where it ended in order.
  [[nodiscard]] const std::filesystem::path &report() const {
    return report_;
  }

  // From any thread, and nothing without a mark. The words of an end that is not in order: the mark
  // stays however the app leaves.
  static void note(std::string_view words) noexcept;
  // The app is in front, or is not.
  static void front(bool inFront) noexcept;

private:
  void keepReport(const std::string &words, const std::filesystem::path &userDir);

  std::filesystem::path report_;
};

} // namespace z3d::app
