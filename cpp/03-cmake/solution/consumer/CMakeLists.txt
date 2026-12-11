# A separate project that uses the *installed* geometry package, the way any
# third-party project would. Build it with -DCMAKE_PREFIX_PATH=<install prefix>.
cmake_minimum_required(VERSION 3.24)
project(consumer LANGUAGES CXX)

find_package(geometry 1.2 CONFIG REQUIRED)   # 1.2 or a newer 1.x (SameMajorVersion)

add_executable(consumer main.cpp)
# Imported targets carry their include paths, C++ standard and link line with them.
target_link_libraries(consumer PRIVATE geometry::geometry geometry::format)
