find_package(ZLIB REQUIRED)
if(NOT TARGET Freetype::Freetype)
  find_package(Freetype REQUIRED)
endif()

add_library(z3d_setup_imaging STATIC app_keys.cpp channels.cpp compose.cpp draw.cpp filters.cpp
  font.cpp game_files.cpp hud.cpp hud_icons.cpp kerning.cpp menu_art.cpp menu_atlas.cpp menu_text.cpp
  message_edits.cpp outlined_font.cpp pack_fixes.cpp png.cpp prompt_sheet.cpp prompts.cpp resize.cpp
  room_maps.cpp staff_notes.cpp
  text.cpp text_font.cpp)
target_link_libraries(z3d_setup_imaging PUBLIC z3d_setup_formats PRIVATE Freetype::Freetype
  ZLIB::ZLIB)
