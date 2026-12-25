#include "app_update.hpp"

#include "app_config.hpp"

#include <cmath>
#include <filesystem>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

using self_update::Status;
using self_update::Step;

constexpr const char *kReleases = "github.com/SomeoneIsWorking/zelda3d-revamped/releases";
constexpr const char *kLook = "Check now";

constexpr const char *kPackage =
#ifdef _WIN32
    "zelda3d-revamped-windows-x86_64.zip";
#elif defined(__APPLE__)
    "zelda3d-revamped-macos-arm64.zip";
#else
    "zelda3d-revamped-x86_64.AppImage";
#endif

// The program's name inside a ZIP.
constexpr const char *kProgram =
#ifdef _WIN32
    "zelda3d-revamped.exe";
#else
    "zelda3d-revamped";
#endif

self_update::Options optionsFrom(const AppConfig &config) {
  self_update::Options options;
  options.product = "zelda3d-revamped";
  options.repository = "SomeoneIsWorking/zelda3d-revamped";
  options.version = AppUpdate::version();
  options.asset = kPackage;
  options.keys = {Z3D_UPDATE_KEYS};
  options.program = kProgram;
  options.state_dir = config.userDir;
#ifdef Z3D_RELEASE_BUILD
  options.release_build = true;
#endif
  if (!config.updateApi.empty()) {
    options.api = config.updateApi;
  }
  std::filesystem::create_directories(config.userDir);
  return options;
}

std::string outLine(const Status &status) {
  return "Version " + status.newest + " is out";
}

std::string returnedLine(const Status &status) {
  return "Version " + status.returned_from + " did not start, so " + AppUpdate::version() +
         " is back";
}

// The list the notes begin with, which is what is new; all of notes that begin otherwise.
std::string news(const Status &status) {
  std::string_view rest = status.notes;
  while (rest.starts_with("- ")) {
    const size_t end = rest.find('\n');
    rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
  }
  const size_t listed = status.notes.size() - rest.size();
  return listed > 0 ? status.notes.substr(0, listed) : status.notes;
}

} // namespace

const char *AppUpdate::version() {
  return Z3D_VERSION;
}

const char *AppUpdate::build() {
#ifdef Z3D_RELEASE_BUILD
  return "z3d release package";
#else
  return "developer build";
#endif
}

AppUpdate::AppUpdate(const AppConfig &config)
    : automatic_(config.userDir / "updates.json", {.name = "automatic"}),
      updater_(optionsFrom(config)) {
  if (automatic()) {
    updater_.check_quietly();
  }
}

void AppUpdate::setAutomatic(bool automatic) {
  automatic_.set(automatic);
}

std::string AppUpdate::notice() const {
  const Status status = updater_.status();
  if (!status.returned_from.empty()) {
    return returnedLine(status);
  }
  switch (status.step) {
  case Step::Available:
  case Step::Downloading:
  case Step::Preparing:
  case Step::Ready:
    return outLine(status) + ": Options, System, Updates";
  case Step::Idle:
  case Step::Checking:
  case Step::Current:
  case Step::Failed:
    break;
  }
  return {};
}

AppUpdate::Shown AppUpdate::shown() const {
  const Status status = updater_.status();
  const std::string own = std::string("This is version ") + version();
  switch (status.step) {
  case Step::Idle:
    return {own, kLook, status.returned_from.empty() ? std::string() : returnedLine(status)};
  case Step::Checking:
    return {"Looking for a new version", {}, {}};
  case Step::Current:
    return {own + ", the newest", kLook, {}};
  case Step::Available:
    if (!status.installable) {
      return {outLine(status),
              {},
              "It cannot be installed from here: " + status.not_installable + ". It is at " +
                  kReleases + "\n" + news(status),
              status.not_installable};
    }
    return {outLine(status), "Update", news(status)};
  case Step::Downloading:
    return {"Downloading " + status.newest + ": " +
                std::to_string(std::lround(status.fraction * 100.0)) + "%",
            {},
            news(status)};
  case Step::Preparing:
    return {"Trying out " + status.newest, {}, news(status)};
  case Step::Ready:
    return {"Version " + status.newest + " is ready", "Restart", news(status)};
  case Step::Failed:
    return {status.newest.empty() ? "The check failed" : "The update failed",
            status.newest.empty() ? kLook : "Try again", status.error};
  }
  return {};
}

void AppUpdate::act() {
  const Status status = updater_.status();
  switch (status.step) {
  case Step::Idle:
  case Step::Current:
    updater_.check_now();
    return;
  case Step::Available:
    if (status.installable) {
      asked_ = true;
      updater_.update();
    }
    return;
  case Step::Failed:
    if (status.newest.empty()) {
      updater_.check_now();
    } else {
      asked_ = true;
      updater_.update();
    }
    return;
  case Step::Ready:
    asked_ = true;
    return;
  case Step::Checking:
  case Step::Downloading:
  case Step::Preparing:
    return;
  }
}

bool AppUpdate::restarts() {
  if (!asked_ || updater_.status().step != Step::Ready) {
    return false;
  }
  updater_.restart_when_closed();
  return true;
}

} // namespace z3d::app
