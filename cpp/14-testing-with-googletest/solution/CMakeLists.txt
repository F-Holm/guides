cmake_minimum_required(VERSION 3.25)
project(shorty LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(SANITIZE)
  # Global, so that GoogleTest is instrumented too.
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_library(shorty_core STATIC src/base62.cpp src/url.cpp src/shortener.cpp)
target_include_directories(shorty_core PUBLIC include)

add_executable(shorty src/shorty.cpp)
target_link_libraries(shorty PRIVATE shorty_core)

foreach(t shorty_core shorty)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
endforeach()

option(SHORTY_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
if(SHORTY_BUILD_TESTS)
  include(FetchContent)
  # An installed GoogleTest (find_package(GTest)) is used if available;
  # otherwise the pinned, hash-checked release is downloaded and built.
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    SYSTEM  # its headers are included as system headers: their warnings are not ours
    FIND_PACKAGE_ARGS NAMES GTest)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)  # Windows/MSVC: use the same runtime as the tests
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  add_executable(unit_tests tests/test_base62.cpp tests/test_url.cpp tests/test_shortener.cpp)
  target_link_libraries(unit_tests PRIVATE shorty_core GTest::gmock_main)
  target_compile_options(unit_tests PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)

  include(GoogleTest)
  # Runs `unit_tests --gtest_list_tests` after building, and registers every
  # test case as a separate CTest test: `ctest -R Base62` works.
  gtest_discover_tests(unit_tests)
  add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:shorty>)
endif()
