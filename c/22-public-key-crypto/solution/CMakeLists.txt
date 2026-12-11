cmake_minimum_required(VERSION 3.20)
project(pk LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)

add_executable(pk src/main.c src/keys.c src/sign.c src/seal.c)
target_include_directories(pk PRIVATE include)
target_compile_options(pk PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(pk PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(pk PRIVATE OpenSSL::Crypto)

if(SANITIZE)
  target_compile_options(pk PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(pk PRIVATE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME pk COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/pk_test.sh $<TARGET_FILE:pk>)
