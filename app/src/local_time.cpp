#include "local_time.hpp"

#include <array>

namespace z3d::app {

std::string localTime(std::time_t time, const char *format) {
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &time);
#else
  localtime_r(&time, &local);
#endif
  std::array<char, 32> out{};
  const size_t written = std::strftime(out.data(), out.size(), format, &local);
  return {out.data(), written};
}

} // namespace z3d::app
