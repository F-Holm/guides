cmake_minimum_required(VERSION 3.20)
project(bits LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_executable(bits src/main.c src/intops.c)
target_include_directories(bits PRIVATE include)
target_compile_options(bits PRIVATE -Wall -Wextra -Wpedantic)

if(SANITIZE)
  target_compile_options(bits PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(bits PRIVATE -fsanitize=address,undefined)
endif()
