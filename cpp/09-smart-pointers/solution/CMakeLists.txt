cmake_minimum_required(VERSION 3.24)
project(smart LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)


add_library(smart STATIC src/tree.cpp)
target_include_directories(smart PUBLIC include)
add_executable(pathtree src/pathtree.cpp)
target_link_libraries(pathtree PRIVATE smart)
add_executable(smartdemo src/smartdemo.cpp)
target_link_libraries(smartdemo PRIVATE smart)
add_executable(test_smart tests/test_smart.cpp)
target_link_libraries(test_smart PRIVATE smart)

foreach(t smart pathtree smartdemo test_smart)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME test_smart COMMAND test_smart)
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:pathtree>)
