find_package(ZLIB REQUIRED)
find_package(LibLZMA REQUIRED)
add_library(z3d_setup_formats STATIC
  archive.cpp bps.cpp cityhash.cpp ctr.cpp ctxb.cpp digest.cpp etc1.cpp gar.cpp gmsg.cpp gzf.cpp
  ips.cpp lzs.cpp markup.cpp mod_download.cpp pica_texture.cpp qbf.cpp qm.cpp sevenzip.cpp source_check.cpp tar.cpp
  texture_pack.cpp texture_table.cpp unpacked_file.cpp xz.cpp zar.cpp zip_names.cpp)
target_link_libraries(z3d_setup_formats PUBLIC z3d_setup_base
  PRIVATE lucent::online lucent::zip ZLIB::ZLIB LibLZMA::LibLZMA)
