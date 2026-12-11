cmake_minimum_required(VERSION 3.24)
project(jsonstat VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# One CMakeLists.txt for every way of getting the dependencies:
#   - with vcpkg or Conan, their toolchain makes find_package() succeed;
#   - otherwise FetchContent downloads the pinned, hash-checked archives and
#     builds them as part of this project.
# FIND_PACKAGE_ARGS = "try find_package(<name> <args>) first". Set
# -DFETCHCONTENT_TRY_FIND_PACKAGE_MODE=NEVER to always download.
include(FetchContent)
FetchContent_Declare(fmt
  URL https://github.com/fmtlib/fmt/releases/download/12.2.1/fmt-12.2.1.zip
  URL_HASH SHA256=870a49acec5bcdab236aeea834ebd7f0b8548a7d8cea33c996b6873a37f2d50c
  FIND_PACKAGE_ARGS 12 CONFIG)
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
  FIND_PACKAGE_ARGS 3.12 CONFIG)
FetchContent_Declare(CLI11
  URL https://github.com/CLIUtils/CLI11/archive/refs/tags/v2.7.2.tar.gz
  URL_HASH SHA256=46eef3101da70852ec7af026e09d485ccee81813331c8c6052d39344443b83da
  FIND_PACKAGE_ARGS 2.7 CONFIG)
set(CLI11_PRECOMPILED OFF CACHE BOOL "" FORCE)   # options for the fetched projects, set before
set(CLI11_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CLI11_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CLI11_BUILD_DOCS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(fmt nlohmann_json CLI11)

foreach(dep fmt nlohmann_json CLI11)
  if(${dep}_DIR)
    message(STATUS "${dep}: found package in ${${dep}_DIR}")
  else()
    string(TOLOWER ${dep} lower)
    message(STATUS "${dep}: built from source in ${${lower}_SOURCE_DIR}")
  endif()
endforeach()

add_library(stats STATIC src/stats.cpp)
target_include_directories(stats PUBLIC src)
target_compile_features(stats PUBLIC cxx_std_23)
target_link_libraries(stats PUBLIC nlohmann_json::nlohmann_json)

add_executable(jsonstat src/main.cpp)
target_link_libraries(jsonstat PRIVATE stats fmt::fmt CLI11::CLI11)

add_executable(test_stats tests/test_stats.cpp)
target_link_libraries(test_stats PRIVATE stats)

foreach(t stats jsonstat test_stats)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME unit COMMAND test_stats)
add_test(NAME cli COMMAND ${PROJECT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:jsonstat>)
