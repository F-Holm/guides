cmake_minimum_required(VERSION 3.24)
project(shapes LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# The version header, generated at configure time (exercise 03 covers configure_file).
execute_process(COMMAND git describe --tags --always --dirty
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                OUTPUT_VARIABLE SHAPES_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
if(NOT SHAPES_VERSION)
  set(SHAPES_VERSION unknown)
endif()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/gen/version.hpp
     CONTENT "#define SHAPES_VERSION \"@SHAPES_VERSION@\"\n" @ONLY)

add_library(geometry STATIC src/geometry/circle.cpp src/geometry/polygon.cpp src/geometry/parse.cpp)
target_include_directories(geometry PUBLIC include)

add_executable(shapes src/app/main.cpp)
target_include_directories(shapes PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/gen)
target_link_libraries(shapes PRIVATE geometry)

add_executable(test_geometry tests/test_geometry.cpp)
target_link_libraries(test_geometry PRIVATE geometry)

foreach(t geometry shapes test_geometry)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME unit COMMAND test_geometry)
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:shapes>)
