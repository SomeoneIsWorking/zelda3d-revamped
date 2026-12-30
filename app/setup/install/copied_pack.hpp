// A texture pack whose files the player copied into a game's textures folder, where the core and
// the setup keep theirs, and did not choose in the app.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace z3d::setup {

// Where a set has a copied pack, in its textures folder.
constexpr const char *kCopiedPlace = "pack/copied";

// Where the setup keeps the pack that was copied into a game's textures folder.
[[nodiscard]] std::filesystem::path copiedPackOf(const std::filesystem::path &user,
                                                 const std::string &titleId);
// Whether the set in `textures`, a game's textures folder, was made with another copied pack than
// there is now: files were copied beside it, or the kept ones (`kept`) were deleted. Quick: it
// looks at the folder's first level alone.
[[nodiscard]] bool copiedPackChanged(const std::filesystem::path &textures,
                                     const std::filesystem::path &kept);

// The files of `textures` that no setup placed, or that were written over one it placed. The setup
// makes them the player's pack: it keeps them in a folder of their own (`keep`, before the set is
// made) and takes them out of the textures folder (`takeOut`, once it is), so that a setup that
// ends early leaves them where they were.
class CopiedPack {
public:
  CopiedPack(std::filesystem::path textures, std::filesystem::path kept);

  // Puts the files into the kept folder, over any of the same name there.
  void keep();
  // The kept folder, when there is a pack in it, from now or from an earlier setup.
  [[nodiscard]] std::optional<std::filesystem::path> folder() const;
  void takeOut() const;

private:
  std::filesystem::path textures_;
  std::filesystem::path kept_;
  std::vector<std::filesystem::path> files_;
};

} // namespace z3d::setup
