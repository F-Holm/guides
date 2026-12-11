# 12 · Static and shared libraries

## Goals

- Build static (`.a`) and shared (`.so`) libraries with make and CMake.
- Understand how the linker and the dynamic loader find libraries.
- Version shared libraries (soname) and control which symbols they export.
- Load plugins at run time with `dlopen`.

## Static libraries

A static library is an archive of object files. At link time, the linker copies the objects your program needs into the executable.

```sh
gcc -c vec.c mat.c                 # vec.o mat.o
ar rcs libgeom.a vec.o mat.o       # r: insert/replace, c: create, s: write an index
ar t libgeom.a                     # list members
gcc main.c -L. -lgeom -o app       # -lgeom searches for libgeom.so, then libgeom.a, in -L dirs
```

- The result is self-contained: nothing to install next to the executable.
- Updating the library means relinking every program that uses it.
- **Link order matters.** GNU ld scans libraries left to right and only pulls in what is *currently* undefined, so `gcc -lgeom main.o` fails while `gcc main.o -lgeom` works.

## Shared libraries

A shared library is loaded at run time by the dynamic loader (`ld.so`) and shared by every process that uses it.

```sh
gcc -fPIC -c vec.c mat.c                       # position-independent code
gcc -shared -o libgeom.so vec.o mat.o
gcc main.c -L. -lgeom -o app
./app        # error while loading shared libraries: libgeom.so: cannot open shared object file
```

The linker found the library, but the **loader** at run time does not search `.`. It looks in:

1. the `DT_RPATH`/`DT_RUNPATH` entries embedded in the executable (`-Wl,-rpath,DIR`),
2. `LD_LIBRARY_PATH` (good for quick tests, bad as a permanent fix),
3. the `ldconfig` cache (`/etc/ld.so.conf`), and `/lib`, `/usr/lib`.

```sh
gcc main.c -L. -lgeom -Wl,-rpath,'$ORIGIN' -o app     # $ORIGIN = the executable's directory
gcc main.c -L lib -lgeom -Wl,-rpath,'$ORIGIN/../lib'  # the usual bin/ + lib/ layout
```

### Inspecting

```sh
ldd ./app                          # which .so files it will load, and from where
readelf -d ./app | grep -E 'NEEDED|RUNPATH'
readelf -d libgeom.so | grep SONAME
nm -D libgeom.so                   # exported dynamic symbols
LD_DEBUG=libs ./app                # watch the loader search (glibc)
```

## Versioning: the soname

Shared libraries follow the convention `libNAME.so.MAJOR.MINOR.PATCH`:

```
libgeom.so       -> libgeom.so.1         (dev symlink, used by -lgeom at link time)
libgeom.so.1     -> libgeom.so.1.2.0     (soname symlink, used by the loader)
libgeom.so.1.2.0                          (the real file)
```

```sh
gcc -shared -Wl,-soname,libgeom.so.1 -o libgeom.so.1.2.0 vec.o mat.o
ln -sf libgeom.so.1.2.0 libgeom.so.1
ln -sf libgeom.so.1 libgeom.so
```

The executable records the **soname** (`libgeom.so.1`) in its `NEEDED` list. Compatible updates (1.2.0 → 1.3.0) only replace the file the symlink points to. Incompatible ABI changes bump the major number, so old and new programs can coexist.

**ABI compatibility** means more than "same function names": changing a struct's layout, a function's parameters or an enum's values breaks binaries compiled against the old version. Opaque types (exercise 09) make ABI stability much easier.

## Symbol visibility

By default, every non-`static` function in a shared library is exported, internal helpers included. Export only the public API:

```c
/* geom.h */
#if defined(__GNUC__)
#  define GEOM_API __attribute__((visibility("default")))
#else
#  define GEOM_API
#endif

GEOM_API double vec_length(struct vec v);
```

and compile the library with `-fvisibility=hidden`. The benefits: a smaller symbol table, faster loading, no accidental API surface, and better optimization. (Windows needs `__declspec(dllexport/dllimport)` instead, and CMake's `GenerateExportHeader` writes these macros for you.)

## Loading plugins at run time: `dlopen`

```c
#include <dlfcn.h>        /* link with -ldl on older glibc (merged into libc since 2.34) */

void *handle = dlopen("./plugins/upper.so", RTLD_NOW | RTLD_LOCAL);
if (handle == NULL) {
    fprintf(stderr, "%s\n", dlerror());
}
const struct plugin *p = dlsym(handle, "textkit_plugin");   /* look up an exported symbol */
...
dlclose(handle);
```

Exporting a **data object** (a struct of function pointers) instead of individual functions has two advantages: it bundles an API version number, and it avoids converting `void *` to a function pointer, which ISO C does not allow (`-Wpedantic` warns about it; POSIX allows it). Check the version before using a plugin.

## In CMake

```cmake
add_library(geom SHARED src/vec.c src/mat.c)
set_target_properties(geom PROPERTIES
  VERSION 1.2.0                     # libgeom.so.1.2.0
  SOVERSION 1                       # soname libgeom.so.1, plus the symlinks
  C_VISIBILITY_PRESET hidden)       # -fvisibility=hidden
target_include_directories(geom PUBLIC include)

add_library(geom_static STATIC src/vec.c src/mat.c)
set_target_properties(geom_static PROPERTIES OUTPUT_NAME geom)   # also libgeom.a

add_library(upper MODULE plugins/upper.c)   # MODULE: loaded with dlopen, never linked against
set_target_properties(upper PROPERTIES PREFIX "")                # upper.so, not libupper.so

set(CMAKE_INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
target_link_libraries(app PRIVATE geom ${CMAKE_DL_LIBS})
```

CMake sets an rpath into the build tree automatically, and replaces it with `INSTALL_RPATH` on `cmake --install`. `-DBUILD_SHARED_LIBS=ON` turns every `add_library` without a type into a shared one.

## macOS and Windows, briefly

- macOS: `.dylib`, `-dynamiclib`, `install_name` instead of soname, `@rpath`/`@loader_path` instead of `$ORIGIN`, `otool -L` instead of `ldd`.
- Windows: `.dll` plus an import library `.lib`, `__declspec(dllexport)`, and no rpath: DLLs are searched next to the `.exe` and in `PATH`.

## Debugging tips

- gdb: `info sharedlibrary` lists the loaded libraries. `set stop-on-solib-events 1` stops whenever one is loaded (useful with `dlopen`). Breakpoints in a plugin can be set before it loads (answer "y" to "Make breakpoint pending").
- lldb: `image list`, and `breakpoint set -n plugin_func` works for libraries that are not loaded yet.

## Common pitfalls

- "undefined reference": the library is missing from the link line, or appears before the objects that use it.
- "cannot open shared object file" at run time: the loader cannot find it (rpath or `LD_LIBRARY_PATH`).
- Forgetting `-fPIC` for code that goes into a `.so`.
- Global state in a static library that ends up linked into several shared libraries: two copies of the state.
- Breaking the ABI without bumping the major version.

## Further reading

- Ulrich Drepper, *How To Write Shared Libraries*: <https://akkadia.org/drepper/dsohowto.pdf>
- `man ld.so`, `man dlopen`, `man ldconfig`
- CMake RPATH handling: <https://gitlab.kitware.com/cmake/community/-/wikis/doc/cmake/RPATH-handling>
