cmake_minimum_required(VERSION 3.20)
project(framed_tcp LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# The shared code is built once, as an OBJECT library, and linked into both programs.
add_library(net OBJECT src/net.c)
target_include_directories(net PUBLIC include)
target_compile_definitions(net PUBLIC _POSIX_C_SOURCE=200809L)

foreach(prog server client)
  add_executable(${prog} src/${prog}.c)
  target_link_libraries(${prog} PRIVATE net)
endforeach()

foreach(t net server client)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()
