add_library(z3d_setup_models STATIC
  bgcheck.cpp
  cmb.cpp
  cmb_chunks.cpp
  cmb_mesh.cpp
  cmb_shape.cpp
  grass.cpp
  ground_blend.cpp
  ground_floors.cpp
  ground_texture.cpp
  ground_uv.cpp
  lawn.cpp
  polygons.cpp
  seams.cpp
  stair_collision.cpp
  stair_fold.cpp
  stair_paint.cpp
  stair_ramps.cpp
  stairs.cpp
  stone_flight.cpp
  stone_steps.cpp
  stone_texture.cpp
  zsi.cpp
)
target_include_directories(z3d_setup_models PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../../patch)
target_link_libraries(z3d_setup_models PUBLIC z3d_setup_formats z3d_setup_imaging)
