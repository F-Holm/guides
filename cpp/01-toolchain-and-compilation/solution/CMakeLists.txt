cmake_minimum_required(VERSION 3.24)
project(units LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)   # -std=c++23, not -std=gnu++23
set(CMAKE_C_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(units STATIC src/units.cpp src/legacy.c)
target_include_directories(units PUBLIC include)

add_executable(convert src/main.cpp)
add_executable(features src/features.cpp)
# A C main linked with a C++ library: CMake sees units' C++ sources and links
# with the C++ driver automatically.
add_executable(c_client src/c_client.c)

target_link_libraries(convert PRIVATE units)
target_link_libraries(c_client PRIVATE units)

foreach(t units convert features c_client)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic $<$<COMPILE_LANGUAGE:CXX>:-Wconversion -Wshadow>)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME units COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/run.sh $<TARGET_FILE_DIR:convert>)
