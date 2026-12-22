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
  src/main.cpp
  src/app_config.cpp
  src/core_settings.cpp
  src/core_log.cpp
  src/game_library.cpp
  src/game_options.cpp
  src/options_menu.cpp
  src/keyboard_screen.cpp
  src/debug_tools.cpp
  src/bug_report_screen.cpp
  src/rml_host.cpp
  ${Z3D_RMLUI_BACKENDS}/RmlUi_Renderer_SDL.cpp
  ${Z3D_RMLUI_BACKENDS}/RmlUi_Platform_SDL.cpp
  src/title_item.cpp
  src/title_picker.cpp
  src/menu_canvas.cpp
  src/prompt_art.cpp
  src/folder_setup.cpp
  src/folder_browser.cpp
  src/package_files.cpp
  src/set_install.cpp
  src/game_window.cpp
  src/window_mode.cpp
  src/pad_input.cpp
  src/test_pad.cpp
  src/lawn_host.cpp
  src/vine_host.cpp
  src/link_fields.cpp
  src/slot_link.cpp
  src/mouse_aim.cpp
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
  src/hud.cpp
  src/hud_atlas.cpp
  src/mod_swap.cpp
  src/player.cpp)
target_sources(z3d PRIVATE $<IF:$<BOOL:${WIN32}>,src/term_signal_windows.cpp,src/term_signal_posix.cpp>)
if(ANDROID)
  target_sources(z3d PRIVATE src/chosen_folders_android.cpp)
endif()
target_link_libraries(z3d PRIVATE AzaharCore::azahar_core z3d_setup_install lucent SDL3::SDL3 SDL3_ttf::SDL3_ttf SDL3_image::SDL3_image setup_ui::setup_ui bug_report::bug_report)
target_include_directories(z3d PRIVATE "${Z3D_RMLUI_BACKENDS}")
target_compile_definitions(z3d PRIVATE RMLUI_SDL_VERSION_MAJOR=3)
target_compile_options(z3d PRIVATE -Wall -Wextra -Werror)
if(WIN32)
  # The game's window with no console; SDL_main.h gives it WinMain.
  set_target_properties(z3d PROPERTIES WIN32_EXECUTABLE ON)
endif()
