cmake_minimum_required(VERSION 3.24)
project(raii LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)


add_library(raii STATIC src/unique_fd.cpp src/mapped_file.cpp src/temp_dir.cpp src/buffer.cpp)
target_include_directories(raii PUBLIC include)
add_executable(wcmap src/main.cpp)
target_link_libraries(wcmap PRIVATE raii)
add_executable(test_raii tests/test_raii.cpp)
target_link_libraries(test_raii PRIVATE raii)

foreach(t raii wcmap test_raii)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME test_raii COMMAND test_raii)
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:wcmap>)
