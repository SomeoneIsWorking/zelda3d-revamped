// The app's own new versions (shared self-update): the title picker says when one is out, and its
// options have a page that shows what is new in it and installs it (options_menu.hpp). Nothing is
// looked for, shown or installed while a game runs.
#pragma once

#include "stored_switch.hpp"

#include <self_update/self_update.h>

#include <string>

namespace z3d::app {

struct AppConfig;

class AppUpdate {
public:
  // This build's version, "1.2.3".
  static const char *version();
  // What this build is: a package, which may replace itself, or a developer's
  // (tools/z3dmods/package.py looks for the package's words in the program).
  static const char *build();

  // Looks for a new version now when the player leaves that on, at most once a day.
  explicit AppUpdate(const AppConfig &config);

  // Whether it looks by itself, kept in <user>/updates.json.
  [[nodiscard]] bool automatic() const {
    return automatic_.on();
  }
  void setAutomatic(bool automatic);

  // A line for the picker: a version is out, or the last one did not start. Empty otherwise.
  [[nodiscard]] std::string notice() const;

  // The page's first row and what A does on it (nothing while it works), and the text under the
  // rows.
  struct Shown {
    std::string line;
    std::string action;
    std::string text;
    // Why the version that is out cannot be installed from here.
    std::string refusal = {};
  };
  [[nodiscard]] Shown shown() const;

  // A on the row: looks, installs, or restarts. An update asked for here restarts by itself once
  // it is ready, as long as the page is open (`leave`).
  void act();
  void leave() {
    asked_ = false;
  }
  // Whether the app is to close now for the new version to take its place.
  [[nodiscard]] bool restarts();

private:
  StoredSwitch automatic_;
  self_update::Updater updater_;
  bool asked_ = false;
};

} // namespace z3d::app
