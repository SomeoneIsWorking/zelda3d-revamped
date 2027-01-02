cmake_minimum_required(VERSION 3.24)
project(z3d LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The SomeoneIsWorking/azahar core, installed once per revision (tools/z3dmods/app.py).
find_package(AzaharCore CONFIG REQUIRED)
set(LUCENT_ROOT "$ENV{HOME}/repo/lucent" CACHE PATH "Shared Lucent checkout")
# The setup unpacks the players' archives and downloads a missing base mod.
set(LUCENT_BUILD_ZIP ON)
set(LUCENT_BUILD_ONLINE ON)
add_subdirectory("${LUCENT_ROOT}" "${CMAKE_BINARY_DIR}/lucent" EXCLUDE_FROM_ALL)
# Windows links SDL3 in, so the app imports only DLLs Windows ships.
if(WIN32)
  set(Z3D_SDL3_LINKAGE SDL3-static)
else()
  set(Z3D_SDL3_LINKAGE SDL3-shared)
endif()
find_package(SDL3 REQUIRED CONFIG COMPONENTS ${Z3D_SDL3_LINKAGE})
find_package(SDL3_ttf REQUIRED CONFIG)
if(ANDROID)
  # libwebp's own package, which names the libraries a static libwebp needs; SDL3_image's finder does not.
  find_package(WebP REQUIRED CONFIG)
endif()
find_package(SDL3_image REQUIRED CONFIG)
# The set's maker: the player's mods built from their own files, after SDL3_image.
add_subdirectory(setup)
# The shared first-run screen (RmlUi from the checkout beside it), after SDL3.
set(SETUP_UI_ROOT "$ENV{HOME}/repo/shared/setup-ui" CACHE PATH "Shared setup-ui checkout")
add_subdirectory("${SETUP_UI_ROOT}" "${CMAKE_BINARY_DIR}/setup-ui" EXCLUDE_FROM_ALL)
# The shared bug report form, on the same RmlUi and Lucent.
set(BUG_REPORT_ROOT "$ENV{HOME}/repo/shared/bug-report" CACHE PATH "Shared bug-report checkout")
add_subdirectory("${BUG_REPORT_ROOT}" "${CMAKE_BINARY_DIR}/bug-report" EXCLUDE_FROM_ALL)
# The app's own new versions (src/app_update.hpp), on the same Lucent.
set(SELF_UPDATE_ROOT "$ENV{HOME}/repo/shared/self-update" CACHE PATH "Shared self-update checkout")
add_subdirectory("${SELF_UPDATE_ROOT}" "${CMAKE_BINARY_DIR}/self-update" EXCLUDE_FROM_ALL)
# RecompLauncher's achievements (src/recomp_launcher.hpp).
set(RECOMP_ACHIEVEMENTS_ROOT "$ENV{HOME}/repo/RecompAchievements" CACHE PATH "RecompAchievements checkout")
add_subdirectory("${RECOMP_ACHIEVEMENTS_ROOT}/sdk" "${CMAKE_BINARY_DIR}/recomp-achievements" EXCLUDE_FROM_ALL)
# The file a game that was closed in the background goes on from (src/suspended_game.hpp), packed with the core's own
# Zstandard sources: the core keeps its copy to itself, and a second version would clash in a static one.
set(Z3D_ZSTD_SOURCE "$ENV{HOME}/repo/3ds/azahar/externals/zstd" CACHE PATH "Zstandard's sources")
set(ZSTD_BUILD_PROGRAMS OFF)
set(ZSTD_BUILD_SHARED OFF)
set(ZSTD_BUILD_TESTS OFF)
set(ZSTD_LEGACY_SUPPORT OFF)
add_subdirectory("${Z3D_ZSTD_SOURCE}/build/cmake" "${CMAKE_BINARY_DIR}/zstd" EXCLUDE_FROM_ALL)
add_library(z3d_zstd INTERFACE)
target_include_directories(z3d_zstd SYSTEM INTERFACE "${Z3D_ZSTD_SOURCE}/lib")
target_link_libraries(z3d_zstd INTERFACE libzstd_static)
add_library(zstd::libzstd ALIAS z3d_zstd)
set(GAME_SUSPEND_ROOT "$ENV{HOME}/repo/shared/game-suspend" CACHE PATH "Shared game-suspend checkout")
add_subdirectory("${GAME_SUSPEND_ROOT}" "${CMAKE_BINARY_DIR}/game-suspend" EXCLUDE_FROM_ALL)
# pyproject.toml has the version, unless a test names one.
set(Z3D_VERSION "" CACHE STRING "The version this build says it is; pyproject.toml's when empty")
if(NOT Z3D_VERSION)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../pyproject.toml")
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../pyproject.toml" Z3D_VERSION_LINE REGEX "^version = " LIMIT_COUNT 1)
  string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" Z3D_VERSION "${Z3D_VERSION_LINE}")
endif()
# The working key and the spare one; a test signs with one of its own (z3dmods package --test-key).
set(Z3D_UPDATE_KEYS
  "RWS9IahuJdQqEJiAVfZfeBJ288p/2Kl+WLvYAkmyciH7UmO0+1jgGh+k"
  "RWRUMmTkVqeU/RO1kexGEzp9Y6kOMaMnF3NPM4CuSrw4d+wXVCQYAXEk"
  CACHE STRING "Public minisign keys whose signature a new version may carry")
option(Z3D_RELEASE_BUILD "This is a package, which may replace itself" OFF)
# RmlUi's own SDL_Renderer and SDL platform backends, from the RmlUi checkout setup-ui builds.
get_target_property(Z3D_RMLUI_SOURCE RmlUi::Core SOURCE_DIR)
set(Z3D_RMLUI_BACKENDS "${Z3D_RMLUI_SOURCE}/../../Backends")

# Android's activity loads the app as libmain.so (platform/android).
if(ANDROID)
  add_library(z3d SHARED)
  set_target_properties(z3d PROPERTIES OUTPUT_NAME main)
else()
  add_executable(z3d)
endif()
target_sources(z3d PRIVATE
  src/achievement_book.cpp
  src/achievements.cpp
  src/recomp_launcher.cpp
  src/main.cpp
  src/app_config.cpp
  src/app_update.cpp
  src/stored_switch.cpp
  src/language.cpp
  src/button_icons.cpp
  src/core_settings.cpp
  src/core_log.cpp
  src/run_mark.cpp
  src/asked_name.cpp
  src/offered_name.cpp
  src/game_library.cpp
  src/game_options.cpp
  src/options_menu.cpp
  src/name_keyboard.cpp
  src/ocarina_screen.cpp
  src/typed_name.cpp
  src/typed_text.cpp
  src/debug_tools.cpp
  src/kept_play.cpp
  src/suspended_game.cpp
  src/bug_report_screen.cpp
  src/rml_host.cpp
  ${Z3D_RMLUI_BACKENDS}/RmlUi_Renderer_SDL.cpp
  ${Z3D_RMLUI_BACKENDS}/RmlUi_Platform_SDL.cpp
  src/title_item.cpp
  src/title_picker.cpp
  src/touch_controls.cpp
  src/touch_places.cpp
  src/menu_canvas.cpp
  src/local_time.cpp
  src/prompt_art.cpp
  src/folder_setup.cpp
  src/package_files.cpp
  src/players_data.cpp
  src/restart.cpp
  src/saves_copy.cpp
  src/set_install.cpp
  src/game_window.cpp
  src/window_mode.cpp
  src/pad_input.cpp
  src/test_pad.cpp
  src/debug_channel.cpp
  src/lawn_host.cpp
  src/vine_host.cpp
  src/area_load.cpp
  src/fast_forward.cpp
  src/link_fields.cpp
  src/slot_link.cpp
  src/mouse_aim.cpp
  src/stick_aim.cpp
  src/gyro_aim.cpp
  src/gyro_turn.cpp
  src/pitch_tracker.cpp
  src/note_finder.cpp
  src/song_ear.cpp
  src/ocarina_listener.cpp
  src/emulator.cpp
  src/frame_recorder.cpp
  src/actor_track.cpp
  src/camera_track.cpp
  src/effect_pool_track.cpp
  src/fade_track.cpp
  src/held_lock.cpp
  src/light_track.cpp
  src/material_track.cpp
  src/skeleton_track.cpp
  src/soft_sprite_track.cpp
  src/frame_interpolation.cpp
  src/replay_leak_check.cpp
  src/gx_cmdlist.cpp
  src/frame.cpp
  src/repl.cpp
  src/game_screens.cpp
  src/screen_view.cpp
  src/guest_value.cpp
  src/hud.cpp
  src/hud_atlas.cpp
  src/mod_swap.cpp
  src/player.cpp)
target_sources(z3d PRIVATE $<IF:$<BOOL:${WIN32}>,src/term_signal_windows.cpp,src/term_signal_posix.cpp>
    $<IF:$<BOOL:${WIN32}>,src/crash_note_windows.cpp,src/crash_note_posix.cpp>
    $<IF:$<BOOL:${WIN32}>,src/display_loss_windows.cpp,src/display_loss_posix.cpp>)
if(ANDROID)
  target_sources(z3d PRIVATE src/chosen_folders_android.cpp src/handed_dumps_android.cpp
    src/suspended_game_android.cpp src/speed_request_android.cpp)
  # The app's half of a set-up from the computer.
  set(ANDROID_PORT_ROOT "$ENV{HOME}/repo/shared/android-port" CACHE PATH "Shared android-port checkout")
  target_include_directories(z3d SYSTEM PRIVATE "${ANDROID_PORT_ROOT}/android_port/native")
  # ANativeWindow.
  target_link_libraries(z3d PRIVATE android ${CMAKE_DL_LIBS})
else()
  target_sources(z3d PRIVATE src/speed_request_none.cpp)
endif()
target_link_libraries(z3d PRIVATE AzaharCore::azahar_core z3d_setup_install lucent SDL3::SDL3 SDL3_ttf::SDL3_ttf SDL3_image::SDL3_image setup_ui::setup_ui bug_report::bug_report self_update::self_update rl_achievements game_suspend::game_suspend)
target_include_directories(z3d PRIVATE "${Z3D_RMLUI_BACKENDS}")
target_compile_definitions(z3d PRIVATE RMLUI_SDL_VERSION_MAJOR=3)
list(TRANSFORM Z3D_UPDATE_KEYS REPLACE "(.+)" "\"\\1\"" OUTPUT_VARIABLE Z3D_KEY_WORDS)
list(JOIN Z3D_KEY_WORDS "," Z3D_KEY_WORDS)
set_source_files_properties(src/app_update.cpp src/main.cpp PROPERTIES COMPILE_DEFINITIONS
  "Z3D_VERSION=\"${Z3D_VERSION}\";Z3D_UPDATE_KEYS=${Z3D_KEY_WORDS};$<$<BOOL:${Z3D_RELEASE_BUILD}>:Z3D_RELEASE_BUILD>")
target_compile_options(z3d PRIVATE -Wall -Wextra -Werror)
if(WIN32)
  # The game's window with no console; SDL_main.h gives it WinMain.
  set_target_properties(z3d PROPERTIES WIN32_EXECUTABLE ON)
  # File names in UTF-8, or a user folder with a letter outside the system's code page cannot be
  # opened. The Windows toolchain file has the function.
  enable_language(RC)
  target_platform_utf8_manifest(z3d)
endif()
