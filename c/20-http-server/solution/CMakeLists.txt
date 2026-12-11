cmake_minimum_required(VERSION 3.20)
project(httpd LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(Threads REQUIRED)

add_executable(httpd src/main.c src/http.c src/queue.c src/net.c)
target_include_directories(httpd PRIVATE include)
target_compile_options(httpd PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(httpd PRIVATE _XOPEN_SOURCE=700)
target_link_libraries(httpd PRIVATE Threads::Threads)

if(SANITIZE)
  target_compile_options(httpd PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(httpd PRIVATE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME http COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/http_test.sh $<TARGET_FILE:httpd>)
