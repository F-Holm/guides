cmake_minimum_required(VERSION 3.20)
project(textkit VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)

# Same layout as the Makefile: bin/, lib/, plugins/ inside the build directory.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Installed executables find libtextkit.so relative to themselves.
set(CMAKE_INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")

add_compile_options(-Wall -Wextra -Wpedantic)

# --- libraries -------------------------------------------------------------------
add_library(textkit SHARED lib/textkit.c)
set_target_properties(textkit PROPERTIES
  VERSION ${PROJECT_VERSION}              # libtextkit.so.1.0.0
  SOVERSION ${PROJECT_VERSION_MAJOR}      # soname libtextkit.so.1 + symlinks
  C_VISIBILITY_PRESET hidden)
target_include_directories(textkit PUBLIC include)

add_library(textkit_static STATIC lib/textkit.c)
set_target_properties(textkit_static PROPERTIES OUTPUT_NAME textkit)   # libtextkit.a
target_include_directories(textkit_static PUBLIC include)

# --- programs --------------------------------------------------------------------
add_executable(textapp app/main.c)
target_link_libraries(textapp PRIVATE textkit ${CMAKE_DL_LIBS})

add_executable(textapp-static app/main.c)
target_link_libraries(textapp-static PRIVATE textkit_static ${CMAKE_DL_LIBS})

# --- plugins: MODULE libraries are meant for dlopen, never linked against --------
foreach(plugin upper rot13)
  add_library(${plugin} MODULE plugins/${plugin}.c)
  target_include_directories(${plugin} PRIVATE include)
  set_target_properties(${plugin} PROPERTIES
    PREFIX ""                             # upper.so, not libupper.so
    C_VISIBILITY_PRESET hidden
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins)
endforeach()

# --- install ---------------------------------------------------------------------
install(TARGETS textkit textkit_static textapp textapp-static
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(TARGETS upper rot13 LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/textkit)
install(FILES include/textkit.h include/plugin.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
