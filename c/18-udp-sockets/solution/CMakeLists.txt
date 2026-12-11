cmake_minimum_required(VERSION 3.20)
project(udpkv LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(proto OBJECT src/proto.c)
target_include_directories(proto PUBLIC include)
target_compile_definitions(proto PUBLIC _POSIX_C_SOURCE=200809L)

add_executable(udpkv-server src/server.c)
add_executable(udpkv src/client.c)

foreach(t proto udpkv-server udpkv)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()
target_link_libraries(udpkv-server PRIVATE proto)
target_link_libraries(udpkv PRIVATE proto)

enable_testing()
add_test(NAME loss COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/loss.sh $<TARGET_FILE_DIR:udpkv>)
