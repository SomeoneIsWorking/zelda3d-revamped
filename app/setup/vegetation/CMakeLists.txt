add_library(z3d_setup_vegetation STATIC instances.cpp leaves.cpp growth.cpp)
target_link_libraries(z3d_setup_vegetation PUBLIC z3d_setup_base)
