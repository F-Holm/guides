cmake_minimum_required(VERSION 3.24)
project(debugging_starter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Debugging exercise: default to a Debug build.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

foreach(p orders sessions shapes ledger stats)
  add_executable(${p} src/${p}.cpp)
  target_compile_options(${p} PRIVATE -Wall -Wextra)
endforeach()
