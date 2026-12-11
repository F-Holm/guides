cmake_minimum_required(VERSION 3.20)
project(debugging_starter LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# These programs exist to be debugged: default to Debug (-g, no optimization).
# Try -DCMAKE_BUILD_TYPE=RelWithDebInfo (-O2 -g) to see "<optimized out>".
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)

foreach(prog inventory scores primes bank spawner)
  add_executable(${prog} src/${prog}.c)
  target_compile_definitions(${prog} PRIVATE _POSIX_C_SOURCE=200809L)
  target_compile_options(${prog} PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(${prog} PRIVATE Threads::Threads)
endforeach()
