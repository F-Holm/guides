cmake_minimum_required(VERSION 3.25)
project(kvasync LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(SANITIZE "" CACHE STRING "Sanitizers: address, thread, or empty")
if(SANITIZE STREQUAL "address")
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
elseif(SANITIZE STREQUAL "thread")
  add_compile_options(-fsanitize=thread)
  add_link_options(-fsanitize=thread)
endif()

# Asio is header-only and has no CMake package of its own: download the pinned,
# hash-checked release, and make an INTERFACE target that carries its include
# directory (as SYSTEM: its warnings are not ours), its definitions and Threads.
include(FetchContent)
FetchContent_Declare(asio
  URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-39-0.tar.gz
  URL_HASH SHA256=cc27087fad4b6d85c6b8e4c896c57144b417cfc5a5eab9e204565f51adaec1de)
FetchContent_MakeAvailable(asio)
find_package(Threads REQUIRED)
add_library(asio INTERFACE)
target_include_directories(asio SYSTEM INTERFACE ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(asio INTERFACE ASIO_NO_DEPRECATED)
target_link_libraries(asio INTERFACE Threads::Threads)

add_library(kvasync_core STATIC src/kv.cpp src/server.cpp src/bench.cpp)
target_include_directories(kvasync_core PUBLIC include)
target_link_libraries(kvasync_core PUBLIC asio)

add_executable(kvasync src/kvasync.cpp)
add_executable(kvbench src/kvbench.cpp)
add_executable(tick src/tick.cpp)
add_executable(test_async tests/test_async.cpp)
foreach(t kvasync kvbench test_async)
  target_link_libraries(${t} PRIVATE kvasync_core)
endforeach()
target_link_libraries(tick PRIVATE asio)

foreach(t kvasync_core kvasync kvbench tick test_async)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
endforeach()

enable_testing()
add_test(NAME test_async COMMAND test_async)
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:kvasync>)
