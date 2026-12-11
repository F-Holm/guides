cmake_minimum_required(VERSION 3.24)
project(logstat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)


add_library(logstat_core STATIC src/logstat.cpp)
target_include_directories(logstat_core PUBLIC include)
add_executable(logstat src/main.cpp)
target_link_libraries(logstat PRIVATE logstat_core)
add_executable(lookup_bench src/lookup_bench.cpp)
target_link_libraries(lookup_bench PRIVATE logstat_core)
add_executable(test_logstat tests/test_logstat.cpp)
target_link_libraries(test_logstat PRIVATE logstat_core)

foreach(t logstat_core logstat lookup_bench test_logstat)
  target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor)
  if(SANITIZE)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endif()
endforeach()

enable_testing()
add_test(NAME test_logstat COMMAND test_logstat)
add_test(NAME cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:logstat>)
