cmake_minimum_required(VERSION 3.20)
project(safecp LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_executable(safecp src/main.c src/error.c src/sys.c)
target_include_directories(safecp PRIVATE include)
target_compile_options(safecp PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(safecp PRIVATE _POSIX_C_SOURCE=200809L)

if(SANITIZE)
  target_compile_options(safecp PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(safecp PRIVATE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME fault_injection
         COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/run.sh $<TARGET_FILE:safecp>)
