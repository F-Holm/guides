cmake_minimum_required(VERSION 3.24)
project(ossl LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(OpenSSL 3.0 REQUIRED)

add_library(ossl STATIC src/core.cpp src/digest.cpp src/aead.cpp src/ed25519.cpp)
target_include_directories(ossl PUBLIC include)
target_link_libraries(ossl PUBLIC OpenSSL::SSL OpenSSL::Crypto)
add_executable(cryptool src/cryptool.cpp)
target_link_libraries(cryptool PRIVATE ossl)
add_executable(test_ossl tests/test_ossl.cpp)
target_link_libraries(test_ossl PRIVATE ossl)

foreach(t ossl cryptool test_ossl)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME test_ossl COMMAND test_ossl)
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:cryptool>)
