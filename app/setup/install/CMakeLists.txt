add_library(z3d_setup_install STATIC code_layer.cpp copied_pack.cpp debug_places.cpp dump.cpp game_files.cpp game_set.cpp placed_folder.cpp player_files.cpp player_mods.cpp set_rooms.cpp setup.cpp stepped_rooms.cpp)
target_link_libraries(z3d_setup_install PUBLIC z3d_setup_vegetation)
