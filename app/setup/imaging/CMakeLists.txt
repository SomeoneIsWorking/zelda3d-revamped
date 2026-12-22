if(NOT TARGET SDL3_image::SDL3_image)
  find_package(SDL3 REQUIRED CONFIG)
  find_package(SDL3_image REQUIRED CONFIG)
endif()
if(NOT TARGET Freetype::Freetype)
  find_package(Freetype REQUIRED)
endif()

add_library(z3d_setup_imaging STATIC channels.cpp compose.cpp draw.cpp filters.cpp font.cpp
  kerning.cpp menu_text.cpp message_edits.cpp outlined_font.cpp pack_fixes.cpp png.cpp resize.cpp text.cpp
  text_font.cpp)
target_link_libraries(z3d_setup_imaging PUBLIC z3d_setup_formats PRIVATE SDL3_image::SDL3_image SDL3::SDL3
  Freetype::Freetype)
