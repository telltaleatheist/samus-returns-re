cmake_minimum_required(VERSION 3.21)
project(msr_native LANGUAGES C CXX)
# docs/build.md says how to build and run this.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# The flags that decide what arithmetic computes, in every target below, the submodules' included.
if(MSVC)
  add_compile_options(/fp:precise /utf-8)
else()
  file(STRINGS shared/game_flags.txt game_flags REGEX "^-")
  add_compile_options(${game_flags})
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/game_flags.txt)
endif()

# --- What we build on ---
find_package(SDL3 CONFIG REQUIRED)

# The setup kit (a submodule): its 3DS dump reader. Only the parts a target of ours links are built.
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/extern/re-kit/CMakeLists.txt")
  message(FATAL_ERROR "extern/re-kit is empty: run git submodule update --init")
endif()
add_subdirectory(extern/re-kit EXCLUDE_FROM_ALL)

# The shared 3DS modules belong here: a submodule in extern/, added like the kit, before our own targets.

# --- Our own code: stricter than what the submodules are held to ---
# Errors: a float turned into an integer or a double into a float without saying so (the 3DS's conversions differ from
# the PC's), and a pointer cast to an integer too small for it.
if(MSVC)
  add_compile_options(/W4 /we4244 /we4305 /we4302 /we4311)
else()
  add_compile_options(-Wall -Wextra -Werror=float-conversion)   # C++ itself refuses the pointer cast here
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-Werror=implicit-float-conversion)       # clang's name for a double into a float
  endif()
endif()

# The game's code, decompiled by hand.
add_library(msr_game STATIC
  src/crt/c_string.cpp
  src/game/base/string_id.cpp)
target_include_directories(msr_game PUBLIC src)

add_library(msr_platform STATIC
  src/platform/fs/folders.cpp
  src/platform/fs/game_code.cpp
  src/platform/fs/sha1.cpp
  src/platform/settings/settings.cpp
  src/platform/text/strings.cpp)
target_include_directories(msr_platform PUBLIC src)
target_link_libraries(msr_platform PUBLIC SDL3::SDL3 PRIVATE rekit_3ds)

# The game's own data files, read from memory (docs/packs.md).
add_library(msr_data STATIC src/game/data/pack_files.cpp)
target_include_directories(msr_data PUBLIC src)
target_link_libraries(msr_data PUBLIC msr_game)

add_executable(msr_native src/app/main.cpp)
target_link_libraries(msr_native PRIVATE msr_platform)

# Test programs, built by the ledger when it needs them (docs/testing.md).
add_executable(sha1_test EXCLUDE_FROM_ALL tests/fs/sha1_test.cpp)
target_link_libraries(sha1_test PRIVATE msr_platform)

# What the program reads from beside itself.
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/strings.csv"
  COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_SOURCE_DIR}/shared/strings.csv" "${CMAKE_BINARY_DIR}/strings.csv"
  DEPENDS shared/strings.csv)
add_custom_target(msr_strings ALL DEPENDS "${CMAKE_BINARY_DIR}/strings.csv")
add_dependencies(msr_native msr_strings)
if(WIN32)   # SDL3.dll beside the program; nothing to copy when SDL3 is linked in
  add_custom_command(TARGET msr_native POST_BUILD
    COMMAND "$<$<BOOL:$<TARGET_RUNTIME_DLLS:msr_native>>:${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:msr_native>;$<TARGET_FILE_DIR:msr_native>>"
    COMMAND_EXPAND_LISTS)
endif()
