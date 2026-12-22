add_library(z3d_setup_vegetation STATIC
  cards.cpp chains.cpp chests.cpp growth.cpp hidden_cards.cpp hung_stems.cpp instances.cpp ivy.cpp
  ivy_art.cpp leaves.cpp moss.cpp painting.cpp)
target_link_libraries(z3d_setup_vegetation PUBLIC z3d_setup_models z3d_setup_imaging)
