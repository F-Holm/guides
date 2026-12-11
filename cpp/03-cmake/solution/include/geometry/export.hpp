// Symbol visibility for the geometry library: what CMake's generate_export_header()
// would generate, written by hand so the Makefile build can use it too.
//
// The CMake build compiles with -fvisibility=hidden: in libgeometry.so, only symbols
// marked GEOMETRY_API are exported. That keeps the library's ABI small and explicit,
// and makes loading faster. (On Windows, the same macro selects dllexport/dllimport.)
#pragma once

#if defined(_WIN32)
#  if defined(GEOMETRY_BUILDING_SHARED)
#    define GEOMETRY_API __declspec(dllexport)
#  elif defined(GEOMETRY_SHARED)
#    define GEOMETRY_API __declspec(dllimport)
#  else
#    define GEOMETRY_API
#  endif
#else
#  define GEOMETRY_API __attribute__((visibility("default")))
#endif
