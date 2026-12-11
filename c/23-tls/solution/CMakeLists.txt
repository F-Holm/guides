cmake_minimum_required(VERSION 3.20)
project(tls_echo LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# OpenSSL::SSL (libssl) depends on OpenSSL::Crypto (libcrypto); CMake links both.
find_package(OpenSSL 3.0 REQUIRED COMPONENTS SSL Crypto)

add_library(common OBJECT src/net.c src/tlsutil.c)
target_include_directories(common PUBLIC include)
target_compile_definitions(common PUBLIC _POSIX_C_SOURCE=200809L)
target_link_libraries(common PUBLIC OpenSSL::SSL)

foreach(prog tls-server tls-client)
  add_executable(${prog} src/${prog}.c)
  target_link_libraries(${prog} PRIVATE common)
endforeach()

foreach(t common tls-server tls-client)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME tls COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/tls_test.sh $<TARGET_FILE_DIR:tls-server>)
