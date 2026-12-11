cmake_minimum_required(VERSION 3.20)
project(semver LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(COVERAGE "Instrument for gcov coverage" OFF)

add_compile_options(-Wall -Wextra -Wpedantic)
if(SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
  add_link_options(-fsanitize=address,undefined)
endif()
if(COVERAGE)
  add_compile_options(--coverage -O0)
  add_link_options(--coverage)
endif()

add_library(semver_lib STATIC src/semver.c)
set_target_properties(semver_lib PROPERTIES OUTPUT_NAME semver)
target_include_directories(semver_lib PUBLIC include)

add_executable(semver src/main.c)
target_link_libraries(semver PRIVATE semver_lib)

# --- tests ------------------------------------------------------------------------
include(CTest) # defines BUILD_TESTING (ON by default) and calls enable_testing()

if(BUILD_TESTING)
  add_executable(test_semver tests/test_semver.c)
  target_include_directories(test_semver PRIVATE tests)
  target_link_libraries(test_semver PRIVATE semver_lib)

  # One CTest test per TEST(name) in the source, so each runs in its own process,
  # can be selected with `ctest -R`, and runs in parallel with `ctest -j`.
  # The list is read at configure time; CMAKE_CONFIGURE_DEPENDS re-runs the
  # configuration when the file changes, so new tests are picked up.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS tests/test_semver.c)
  file(STRINGS tests/test_semver.c test_lines REGEX "^TEST\\([A-Za-z0-9_]+\\)")
  foreach(line IN LISTS test_lines)
    string(REGEX REPLACE "^TEST\\(([A-Za-z0-9_]+)\\).*" "\\1" name "${line}")
    add_test(NAME unit.${name} COMMAND test_semver ${name})
    set_tests_properties(unit.${name} PROPERTIES LABELS unit TIMEOUT 10)
  endforeach()

  add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.sh $<TARGET_FILE:semver>)
  set_tests_properties(cli PROPERTIES LABELS integration TIMEOUT 30)

  # A test that must fail: the runner rejects unknown test names.
  add_test(NAME runner.unknown_test_fails COMMAND test_semver no_such_test)
  set_tests_properties(runner.unknown_test_fails PROPERTIES WILL_FAIL TRUE LABELS unit)
endif()
