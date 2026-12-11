cmake_minimum_required(VERSION 3.25)
project(chatd LANGUAGES CXX)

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
find_package(OpenSSL 3.0 REQUIRED)
add_library(asio INTERFACE)
target_include_directories(asio SYSTEM INTERFACE ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(asio INTERFACE ASIO_NO_DEPRECATED)
target_link_libraries(asio INTERFACE Threads::Threads)

add_library(chat_core STATIC src/hub.cpp src/tls.cpp src/server.cpp)
target_include_directories(chat_core PUBLIC include)
target_link_libraries(chat_core PUBLIC asio OpenSSL::SSL OpenSSL::Crypto)

add_executable(chatd src/chatd.cpp)
add_executable(chat src/chat.cpp)
add_executable(test_chat tests/test_chat.cpp)
foreach(t chatd chat test_chat)
  target_link_libraries(${t} PRIVATE chat_core)
endforeach()

foreach(t chat_core chatd chat test_chat)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
endforeach()

enable_testing()
# A test fixture: CTest runs "certs" before any test that requires it, even
# with ctest -R or -j.
set(CERTS ${CMAKE_CURRENT_BINARY_DIR}/certs)
add_test(NAME certs COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make-certs.sh ${CERTS})
set_tests_properties(certs PROPERTIES FIXTURES_SETUP certs)
add_test(NAME test_chat COMMAND test_chat ${CERTS})
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:chatd> ${CERTS})
set_tests_properties(test_chat cli PROPERTIES FIXTURES_REQUIRED certs)
