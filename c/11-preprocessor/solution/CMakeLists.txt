cmake_minimum_required(VERSION 3.20)
project(macrolab LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_executable(macrolab src/main.c src/log.c src/errors.c)
target_include_directories(macrolab PRIVATE include)
target_compile_options(macrolab PRIVATE -Wall -Wextra -Wpedantic)

if(SANITIZE)
  target_compile_options(macrolab PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(macrolab PRIVATE -fsanitize=address,undefined)
endif()

set(LOG_LEVEL 1 CACHE STRING "Compile-time log level: 0 debug, 1 info, 2 warn, 3 error")
option(LOG_COLOR "Colored log levels" OFF)
target_compile_definitions(macrolab PRIVATE LOG_LEVEL=${LOG_LEVEL} $<$<BOOL:${LOG_COLOR}>:LOG_COLOR>)
