# The set's maker: the player's mods built from their own dump and downloads (docs/plans/setup-in-app.md).
# It needs neither the core nor a window, so it also builds on its own, for its checks:
#   cmake -S app/setup -B build/setup -G Ninja && cmake --build build/setup
cmake_minimum_required(VERSION 3.24)
project(z3d_setup LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

if(NOT TARGET lucent)
  set(LUCENT_ROOT "$ENV{HOME}/repo/lucent" CACHE PATH "Shared Lucent checkout")
  # The players' archives are unpacked and a missing base mod is downloaded.
  set(LUCENT_BUILD_ZIP ON)
  set(LUCENT_BUILD_ONLINE ON)
  add_subdirectory("${LUCENT_ROOT}" "${CMAKE_BINARY_DIR}/lucent" EXCLUDE_FROM_ALL)
endif()
find_package(Threads REQUIRED)

# One library a part, each naming the parts it stands on: base < formats, imaging < models <
# vegetation < install.
foreach(part base formats imaging models vegetation install)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${part}/CMakeLists.txt")
    add_subdirectory(${part})
  endif()
endforeach()
