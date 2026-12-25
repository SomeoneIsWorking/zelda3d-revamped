add_library(z3d_setup_base STATIC file.cpp heap.cpp json.cpp kit.cpp player_storage.cpp player_tree.cpp python_random.cpp work.cpp)
target_sources(z3d_setup_base PRIVATE $<IF:$<BOOL:${ANDROID}>,chosen_storage.cpp,chosen_storage_none.cpp>)
target_include_directories(z3d_setup_base PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(z3d_setup_base PUBLIC lucent Threads::Threads)
target_compile_options(z3d_setup_base PUBLIC -Wall -Wextra -Werror)
# The models' numbers are doubles as the reference computed them: no fused or reordered steps.
target_compile_options(z3d_setup_base PUBLIC -ffp-contract=off)
