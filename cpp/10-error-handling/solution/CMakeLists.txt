cmake_minimum_required(VERSION 3.24)
project(conf LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)


add_library(conf_core STATIC src/conf.cpp)
target_include_directories(conf_core PUBLIC include)
add_executable(confcheck src/confcheck.cpp)
target_link_libraries(confcheck PRIVATE conf_core)
add_executable(test_conf tests/test_conf.cpp)
target_link_libraries(test_conf PRIVATE conf_core)

foreach(t conf_core confcheck test_conf)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME test_conf COMMAND test_conf)
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:confcheck>)

target_compile_definitions(test_conf PRIVATE CONFIG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/configs")
