cmake_minimum_required(VERSION 3.20)
project(securechat LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
find_package(OpenSSL 3.0 REQUIRED COMPONENTS SSL Crypto)

add_library(common OBJECT src/net.c src/tls.c)
target_include_directories(common PUBLIC include)
target_compile_definitions(common PUBLIC _POSIX_C_SOURCE=200809L)
target_link_libraries(common PUBLIC OpenSSL::SSL)

add_executable(securechatd src/server.c src/chat.c)
add_executable(securechat src/client.c)

foreach(t common securechatd securechat)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
  if(NOT t STREQUAL "common")
    target_link_libraries(${t} PRIVATE common)
  endif()
endforeach()

enable_testing()
add_test(NAME chat COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/chat_test.sh $<TARGET_FILE_DIR:securechatd>)
set_tests_properties(chat PROPERTIES TIMEOUT 120)
