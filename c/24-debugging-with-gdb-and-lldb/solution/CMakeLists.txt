cmake_minimum_required(VERSION 3.20)
project(debugging_solution LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
find_package(Threads REQUIRED)

foreach(prog inventory scores primes bank spawner)
  add_executable(${prog} src/${prog}.c)
  target_compile_definitions(${prog} PRIVATE _POSIX_C_SOURCE=200809L)
  target_compile_options(${prog} PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(${prog} PRIVATE Threads::Threads)
  if(SANITIZE)
    target_compile_options(${prog} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${prog} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME fixed COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/run.sh $<TARGET_FILE_DIR:inventory>)
