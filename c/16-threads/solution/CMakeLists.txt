cmake_minimum_required(VERSION 3.20)
project(pwc LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(Threads REQUIRED)

add_executable(pwc src/main.c src/queue.c)
target_include_directories(pwc PRIVATE include)
target_compile_options(pwc PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(pwc PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(pwc PRIVATE Threads::Threads)

if(SANITIZE)
  target_compile_options(pwc PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(pwc PRIVATE -fsanitize=address,undefined)
endif()
