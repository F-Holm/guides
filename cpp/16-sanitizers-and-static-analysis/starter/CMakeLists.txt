cmake_minimum_required(VERSION 3.24)
project(sanitizers LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # compile_commands.json: clang-tidy -p build reads it

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# cmake -B build-asan -DSANITIZER=address   (or undefined, thread)
set(SANITIZER "" CACHE STRING "Sanitizer to build with: address, undefined, thread")
set_property(CACHE SANITIZER PROPERTY STRINGS "" address undefined thread)
option(LIBDEBUG "Build with the libstdc++ debug mode (-D_GLIBCXX_DEBUG)" OFF)

# Optional: run clang-tidy on every file as it compiles (-DTIDY=ON).
option(TIDY "Run clang-tidy during the build" OFF)
if(TIDY)
  find_program(CLANG_TIDY clang-tidy REQUIRED)
  set(CMAKE_CXX_CLANG_TIDY ${CLANG_TIDY})
endif()

find_package(Threads REQUIRED)

foreach(prog greet team average podium ready import meter)
  add_executable(${prog} src/${prog}.cpp)
  target_compile_options(${prog} PRIVATE -Wall -Wextra)
  target_link_libraries(${prog} PRIVATE Threads::Threads)
  if(SANITIZER)
    target_compile_options(${prog} PRIVATE -fsanitize=${SANITIZER} -fno-omit-frame-pointer)
    target_link_options(${prog} PRIVATE -fsanitize=${SANITIZER})
    if(SANITIZER STREQUAL "undefined")
      target_compile_options(${prog} PRIVATE -fno-sanitize-recover=all)
    endif()
  endif()
  if(LIBDEBUG)
    target_compile_definitions(${prog} PRIVATE _GLIBCXX_DEBUG)
  endif()
endforeach()
