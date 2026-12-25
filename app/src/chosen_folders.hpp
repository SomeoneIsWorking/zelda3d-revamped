// The folders the player hands over in Android's own folder picker (platform/android
// ChosenFolders.java). Android only: a desktop's player chooses in the system's folder window.
//
// A chosen folder's path is "content://chosen/<name>", the same in every run, and its files' paths
// lie under it. Only the setup's openPlayerFile and chosenFiles (base/player_storage.hpp) and the
// core open them, to read, each time through a new descriptor; nothing is copied.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace z3d::app {

class ChosenFolders {
public:
  // Lets the setup and the core open chosen folders' files; before either meets a path of one, and
  // on the thread SDL runs the app on, whose class loader knows our Java.
  static void open();
  // Opens the system's picker over the app, whose event pump waits until the player is back.
  // The folder chosen is known by `name` from then on, and another known by it no more.
  static void ask(const std::string &name);
  // Once ask() is answered: whether the player chose a folder. Nothing until then.
  [[nodiscard]] static std::optional<bool> takeAnswer();
  // The path of the folder known by `name`.
  [[nodiscard]] static std::filesystem::path folder(const std::string &name);
};

} // namespace z3d::app
