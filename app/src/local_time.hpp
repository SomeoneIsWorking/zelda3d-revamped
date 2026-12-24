// A moment in the player's own time zone, as the menus write it.
#pragma once

#include <ctime>
#include <string>

namespace z3d::app {

// `format` is strftime's.
[[nodiscard]] std::string localTime(std::time_t time, const char *format);

} // namespace z3d::app
