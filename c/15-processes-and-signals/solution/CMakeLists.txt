cmake_minimum_required(VERSION 3.20)
project(msh LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_executable(msh src/main.c src/parse.c src/run.c)
target_include_directories(msh PRIVATE include)
target_compile_options(msh PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(msh PRIVATE _POSIX_C_SOURCE=200809L)

if(SANITIZE)
  target_compile_options(msh PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(msh PRIVATE -fsanitize=address,undefined)
endif()
