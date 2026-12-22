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
  zsi.cpp
)
target_link_libraries(z3d_setup_models PUBLIC z3d_setup_formats z3d_setup_imaging)
