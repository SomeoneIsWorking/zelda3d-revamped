// The player's data folder made ready before anything in it is opened: moved to where they chose
// last, and asked about when its drive is not there. System message boxes, as no window is up yet.
#pragma once

#include <filesystem>
#include <optional>

#include <setup_ui/data_place.h>

namespace z3d::app {

// The folder to use; nothing when the player would rather close the app.
[[nodiscard]] std::optional<std::filesystem::path> playersData(const setup_ui::DataPlace &place);

} // namespace z3d::app
