cmake_minimum_required(VERSION 3.20)
project(carc LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_executable(carc src/main.c src/crc32.c src/fdio.c)
target_include_directories(carc PRIVATE include)
target_compile_options(carc PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(carc PRIVATE _POSIX_C_SOURCE=200809L)

if(SANITIZE)
  target_compile_options(carc PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(carc PRIVATE -fsanitize=address,undefined)
endif()
