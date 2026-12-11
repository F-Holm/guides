cmake_minimum_required(VERSION 3.20)
project(stats VERSION 1.0 LANGUAGES C)

# --- Project-wide settings -------------------------------------------------
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

include(GNUInstallDirs)

# Shared warning and sanitizer flags, kept in an INTERFACE target so each
# real target opts in with one target_link_libraries() call.
add_library(project_options INTERFACE)
target_compile_options(project_options INTERFACE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)
if(SANITIZE)
  target_compile_options(project_options INTERFACE
    -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(project_options INTERFACE -fsanitize=address,undefined)
endif()

# --- Library ----------------------------------------------------------------
add_library(statslib STATIC lib/stats.c lib/input.c)
target_include_directories(statslib PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/stats>)
# PUBLIC: the library's headers do not need libm, but with a static library
# the final executable must still link it, so the requirement has to propagate.
target_link_libraries(statslib
  PUBLIC m
  PRIVATE project_options)

# --- Application ------------------------------------------------------------
add_executable(stats app/main.c)
target_link_libraries(stats PRIVATE statslib project_options)

# --- Tests ------------------------------------------------------------------
enable_testing()

add_executable(test_stats tests/test_stats.c)
target_link_libraries(test_stats PRIVATE statslib project_options)
add_test(NAME unit COMMAND test_stats)

add_test(NAME output
         COMMAND sh -c "$<TARGET_FILE:stats> < tests/input.txt | diff -u tests/expected.txt -"
         WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# --- Install ----------------------------------------------------------------
install(TARGETS stats statslib
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES include/stats.h include/input.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/stats)
