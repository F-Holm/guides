cmake_minimum_required(VERSION 3.20)
project(stats VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_executable(stats src/main.c src/stats.c src/input.c)
target_include_directories(stats PRIVATE include)
target_compile_options(stats PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(stats PRIVATE m)

if(SANITIZE)
  target_compile_options(stats PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(stats PRIVATE -fsanitize=address,undefined)
endif()

install(TARGETS stats RUNTIME DESTINATION bin)

enable_testing()
add_test(NAME stats_output
         COMMAND sh -c "$<TARGET_FILE:stats> < ${CMAKE_CURRENT_SOURCE_DIR}/tests/input.txt | diff -u ${CMAKE_CURRENT_SOURCE_DIR}/tests/expected.txt -")
