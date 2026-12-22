find_package(ZLIB REQUIRED)
add_library(z3d_setup_formats STATIC
  bps.cpp cityhash.cpp ctr.cpp ctxb.cpp digest.cpp etc1.cpp gar.cpp gmsg.cpp gzf.cpp ips.cpp lzs.cpp
  markup.cpp pica_texture.cpp qbf.cpp qm.cpp texture_pack.cpp texture_table.cpp zar.cpp)
target_link_libraries(z3d_setup_formats PUBLIC z3d_setup_base PRIVATE ZLIB::ZLIB)
