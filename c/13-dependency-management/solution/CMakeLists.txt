cmake_minimum_required(VERSION 3.20)
project(digest LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# --- system dependencies: imported targets ------------------------------------------
find_package(ZLIB REQUIRED)
find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)

# --- cJSON: downloaded at configure time, pinned by URL and hash -----------------------
include(FetchContent)
FetchContent_Declare(cjson
  URL      https://github.com/DaveGamble/cJSON/archive/refs/tags/v1.7.18.tar.gz
  URL_HASH SHA256=3aa806844a03442c00769b83e99970be70fbef03735ff898f4811dd03b9f5ee5
  DOWNLOAD_EXTRACT_TIMESTAMP ON
  # Only download: cJSON's own CMakeLists.txt builds more than we need, so point
  # SOURCE_SUBDIR at a directory that does not exist and define our own target.
  SOURCE_SUBDIR none)
FetchContent_MakeAvailable(cjson)

add_library(cjson STATIC ${cjson_SOURCE_DIR}/cJSON.c)
target_include_directories(cjson SYSTEM PUBLIC ${cjson_SOURCE_DIR})  # SYSTEM: no warnings from its headers
target_link_libraries(cjson PRIVATE m)

# --- the program ----------------------------------------------------------------------
add_executable(digest src/main.c src/digest.c)
target_include_directories(digest PRIVATE include)
target_compile_options(digest PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(digest PRIVATE ZLIB::ZLIB OpenSSL::Crypto cjson)

if(SANITIZE)
  foreach(t digest cjson)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endforeach()
endif()
