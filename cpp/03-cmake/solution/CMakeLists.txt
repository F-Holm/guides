cmake_minimum_required(VERSION 3.24)
project(geometry VERSION 1.2.0 DESCRIPTION "Shapes and their areas" LANGUAGES CXX)

# Top-level-only settings: when this project is added to another with
# add_subdirectory/FetchContent, it must not impose them on its parent.
if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  endif()
endif()

option(BUILD_SHARED_LIBS "Build geometry as a shared library" OFF)
option(GEOMETRY_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

include(GNUInstallDirs)              # CMAKE_INSTALL_LIBDIR, ..._INCLUDEDIR, ..._BINDIR

# Warnings for our own targets only, per compiler, through a generator expression.
add_library(geometry_warnings INTERFACE)
target_compile_options(geometry_warnings INTERFACE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor>
  $<$<CXX_COMPILER_ID:MSVC>:/W4>)
if(SANITIZE)
  target_compile_options(geometry_warnings INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(geometry_warnings INTERFACE -fsanitize=address,undefined)
endif()

# The generated version header, in the build tree.
configure_file(include/geometry/version.hpp.in ${PROJECT_BINARY_DIR}/include/geometry/version.hpp @ONLY)

# --- the compiled library: STATIC or SHARED depending on BUILD_SHARED_LIBS ---
add_library(geometry src/geometry/circle.cpp src/geometry/polygon.cpp src/geometry/parse.cpp)
add_library(geometry::geometry ALIAS geometry)   # same name inside the build and after install
target_compile_features(geometry PUBLIC cxx_std_23)   # consumers need C++23 too: PUBLIC
target_include_directories(geometry PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>    # while building this project
  $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>    # (the generated version.hpp)
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)   # after installation
target_link_libraries(geometry PRIVATE $<BUILD_INTERFACE:geometry_warnings>)
set_target_properties(geometry PROPERTIES
  CXX_VISIBILITY_PRESET hidden              # -fvisibility=hidden: export only GEOMETRY_API
  VISIBILITY_INLINES_HIDDEN ON
  VERSION ${PROJECT_VERSION}                # libgeometry.so.1.2.0
  SOVERSION ${PROJECT_VERSION_MAJOR})       # libgeometry.so.1 (the ABI version)
if(BUILD_SHARED_LIBS)
  target_compile_definitions(geometry PRIVATE GEOMETRY_BUILDING_SHARED PUBLIC GEOMETRY_SHARED)
endif()

# --- a header-only library: INTERFACE, so it has no sources and no binary ---
add_library(geometry_format INTERFACE)
add_library(geometry::format ALIAS geometry_format)
target_link_libraries(geometry_format INTERFACE geometry)
set_target_properties(geometry_format PROPERTIES EXPORT_NAME format)

# --- the program ---
add_executable(shapes apps/shapes.cpp)
target_link_libraries(shapes PRIVATE geometry::format geometry_warnings)
# Installed in bin/, it finds the shared library in ../lib.
set_target_properties(shapes PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")

# --- installation and the CMake package ---
install(TARGETS geometry geometry_format shapes
        EXPORT geometryTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/geometry DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} FILES_MATCHING PATTERN "*.hpp")
install(FILES ${PROJECT_BINARY_DIR}/include/geometry/version.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/geometry)

set(GEOMETRY_CMAKE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/geometry)
install(EXPORT geometryTargets NAMESPACE geometry:: DESTINATION ${GEOMETRY_CMAKE_DIR})

include(CMakePackageConfigHelpers)
configure_package_config_file(cmake/geometryConfig.cmake.in
  ${PROJECT_BINARY_DIR}/geometryConfig.cmake INSTALL_DESTINATION ${GEOMETRY_CMAKE_DIR})
write_basic_package_version_file(${PROJECT_BINARY_DIR}/geometryConfigVersion.cmake
  COMPATIBILITY SameMajorVersion)
install(FILES ${PROJECT_BINARY_DIR}/geometryConfig.cmake ${PROJECT_BINARY_DIR}/geometryConfigVersion.cmake
        DESTINATION ${GEOMETRY_CMAKE_DIR})

# --- tests ---
if(GEOMETRY_BUILD_TESTS)
  enable_testing()
  add_executable(test_geometry tests/test_geometry.cpp)
  target_link_libraries(test_geometry PRIVATE geometry geometry_warnings)
  add_test(NAME unit COMMAND test_geometry)
  add_test(NAME cli COMMAND ${PROJECT_SOURCE_DIR}/tests/cli.sh $<TARGET_FILE_DIR:shapes>)
  add_test(NAME package COMMAND ${PROJECT_SOURCE_DIR}/tests/package_test.sh ${PROJECT_SOURCE_DIR})
  set_tests_properties(unit cli PROPERTIES LABELS fast)
  set_tests_properties(package PROPERTIES LABELS slow TIMEOUT 300)
endif()
