// The player's one folder, of their dumps, texture packs and mods, and where their saves are kept:
// each chosen in the system's folder window, or where it has none in setup-ui's own list, over the
// screen that asks (title_picker.hpp). The folder is kept with the player's files
// (setup::PlayerFiles).
#pragma once

#include "app_config.hpp"

#include "install/player_files.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace z3d::app {

class GameWindow;
class MenuCanvas;

class FolderSetup {
public:
  FolderSetup(GameWindow &window, const AppConfig &config, setup::PlayerFiles &player)
      : window_(window), config_(config), player_(player) {
  }

  enum class Answer : uint8_t {
    // The player gave up, or the app's window closes.
    Kept,
    Taken,
    // why() says it.
    Refused,
    // The app ends and starts again, its data moved between the two.
    Moving,
  };
  // Draws a frame of the screen that asks, with what is being done or nothing.
  using Behind = std::function<void(const std::string &doing)>;

  // The games folder. `wanted` is the game whose dump is looked for: one that has it is taken
  // beside the folder there is. Without, the folder changes, and the sets are made again from it.
  [[nodiscard]] Answer askGames(const MenuCanvas &canvas, const setup::GameName *wanted,
                                const Behind &behind);
  // Where the saves and settings go.
  [[nodiscard]] Answer askData(const MenuCanvas &canvas, const Behind &behind);
  [[nodiscard]] const std::string &why() const {
    return why_;
  }

  // The folders in use, a line each.
  [[nodiscard]] std::string shown() const;
  // Where the player's data is; nothing when it is not theirs to choose.
  [[nodiscard]] std::optional<std::string> data() const;
  // Each game's edition that plays, with the CRC32 of its dump.
  [[nodiscard]] std::vector<std::pair<std::string, std::string>> knownDumps() const;

private:
  [[nodiscard]] std::optional<std::filesystem::path> choose(const MenuCanvas &canvas,
                                                            const std::string &heading,
                                                            const std::filesystem::path &start,
                                                            const Behind &behind);
  // On setup-ui's own list.
  [[nodiscard]] std::optional<std::filesystem::path>
  list(const MenuCanvas &canvas, const std::string &heading, const std::filesystem::path &start);
  // The dumps in it, looked for on a thread of its own; none when the app's window closes.
  [[nodiscard]] std::optional<setup::Dumps> look(const std::filesystem::path &folder,
                                                 const Behind &behind);

  GameWindow &window_;
  const AppConfig &config_;
  setup::PlayerFiles &player_;
  std::string why_;
  // The folder chosen last, where the next choice starts.
  std::filesystem::path last_;
};

} // namespace z3d::app
