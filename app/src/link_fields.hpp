// The guest addresses of the link block's fields (tools/z3dmods/slot_link.py), from the
// manifest's "link" table, for each owner that reads or writes the block.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace z3d::app {

class LinkFields {
public:
  // Nothing when there is no manifest or it has no "link"; throws when it is not JSON.
  [[nodiscard]] static std::optional<LinkFields> read(const std::filesystem::path &manifest);

  [[nodiscard]] bool has(std::string_view name) const;
  // Throws naming the manifest when the patch's block has no such field.
  [[nodiscard]] uint32_t at(std::string_view name) const;

private:
  std::filesystem::path manifest_;
  std::map<std::string, uint32_t, std::less<>> fields_;
};

} // namespace z3d::app
