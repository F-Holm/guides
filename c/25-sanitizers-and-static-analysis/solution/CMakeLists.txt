cmake_minimum_required(VERSION 3.20)
project(sanitizers LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # compile_commands.json: clang-tidy -p build reads it

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# cmake -B build-asan -DSANITIZER=address   (or undefined, thread, memory with CC=clang)
set(SANITIZER "" CACHE STRING "Sanitizer to build with: address, undefined, thread, memory")
set_property(CACHE SANITIZER PROPERTY STRINGS "" address undefined thread memory)

# Optional: run clang-tidy on every file as it compiles (-DTIDY=ON).
option(TIDY "Run clang-tidy during the build" OFF)
if(TIDY)
  find_program(CLANG_TIDY clang-tidy REQUIRED)
  set(CMAKE_C_CLANG_TIDY ${CLANG_TIDY})
endif()

find_package(Threads REQUIRED)

foreach(prog shout history words stats counter options config)
  add_executable(${prog} src/${prog}.c)
  target_compile_definitions(${prog} PRIVATE _POSIX_C_SOURCE=200809L)
  target_compile_options(${prog} PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(${prog} PRIVATE Threads::Threads)
  if(SANITIZER)
    target_compile_options(${prog} PRIVATE -fsanitize=${SANITIZER} -fno-omit-frame-pointer -U_FORTIFY_SOURCE)
    target_link_options(${prog} PRIVATE -fsanitize=${SANITIZER})
    if(SANITIZER STREQUAL "undefined")
      target_compile_options(${prog} PRIVATE -fno-sanitize-recover=all)
    endif()
  endif()
endforeach()

enable_testing()
add_test(NAME fixed COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/run.sh $<TARGET_FILE_DIR:shout>)
