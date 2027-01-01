#include "core_settings.hpp"

#include "pad_input.hpp"
#include "game_screens.hpp"

#include "audio_core/input_details.h"
#include "audio_core/sink_details.h"
#include "common/file_util.h"
#include "common/settings.h"
#include "core/3ds.h"
#include "core/hle/service/service.h"

#include <lucent/text.h>

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace z3d::app {
namespace {

std::string userPath(const std::filesystem::path &userDir) {
  std::string path = lucent::text::utf8(userDir / "Azahar");
  if (!path.ends_with('/')) {
    path += '/';
  }
  return path;
}

// Frames the interactive loop paces to, as a percentage of the 3DS's own rate.
constexpr double kRealTime = 100.0;

} // namespace

void setRealTimePacing(bool realTime) {
  Settings::values.frame_limit = realTime ? kRealTime : 0.0;
}

void setPlaySpeed(double speed) {
  if (Settings::values.frame_limit.GetValue() > 0.0) {
    Settings::values.frame_limit = kRealTime * speed;
  }
}

void liftPacing(bool lifted) {
  Settings::temporary_frame_limit = 0.0;
  Settings::is_temporary_frame_limit = lifted;
}

void applyCoreSettings(const AppConfig &config) {
  FileUtil::SetUserPath(userPath(config.userDir));
  if (config.launched) {
    // A launcher's backups leave out its data folder's cache/.
    const std::filesystem::path shaders = config.userDir / "cache" / "shaders";
    std::filesystem::create_directories(shaders);
    FileUtil::UpdateUserPath(FileUtil::UserPath::ShaderDir, lucent::text::utf8(shaders));
  }
  auto &values = Settings::values;
  values.graphics_api = Settings::GraphicsAPI::Vulkan;
  values.dump_textures = config.dumpTextures;
  values.frame_limit = config.unpaced ? 0.0 : kRealTime;
  values.use_vsync = !config.unpaced;
  // The console's card took its time over every file, most of a change of area's.
  values.instant_files = true;
  // A tool run outpaces asynchronous texture loading; each frame waits for its textures instead.
  values.async_custom_loading = !config.unpaced;
  values.output_type = config.silent ? AudioCore::SinkType::Null : AudioCore::SinkType::Auto;
  values.input_type = config.silent ? AudioCore::InputType::Null : AudioCore::InputType::Auto;
#ifdef __ANDROID__
  // A phone falls behind the game's time now and then (issue 0113), and a sound that is not
  // stretched breaks off each time.
  values.enable_audio_stretching = true;
#else
  values.enable_audio_stretching = false;
#endif
  values.current_input_profile = PadInput::profile();
  // Every system module is HLE; the core looks each one up by name.
  for (const auto &module : Service::service_module_map) {
    values.lle_modules[module.name] = false;
  }
}

void applyGameSettings(const GameSetup &game) {
  // The rasterizer cache rebuilds its surfaces on the next frame when this changes.
  Settings::values.resolution_factor = game.resolution;
  // A hidden window takes its shape from this: the top screen's, at the render scale. A shown one
  // is placed again at its own size when it boots.
  const uint32_t scale = std::max(game.resolution, 1U);
  placeScreens({{Core::kScreenTopWidth * scale, Core::kScreenTopHeight * scale}, {}},
               kCentredTouch);
  Settings::values.custom_textures = game.customTextures;
  Settings::values.custom_texture_pack = game.texturePack;
  Settings::values.romfs_layers = game.romfsLayers;
}

} // namespace z3d::app
