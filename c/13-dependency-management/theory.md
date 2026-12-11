# 13 · Dependency management

## Goals

- Know the ways a C project can get its third-party libraries, and the trade-offs of each.
- Consume system libraries with `pkg-config` (make) and `find_package` (CMake).
- Download pinned, hash-verified dependencies with CMake's `FetchContent`, or vendor them.
- Know what Conan and vcpkg offer.

## C has no standard package manager

Unlike Cargo, npm or Maven, C has no single, universal way to get dependencies. In practice you combine:

| Approach | How | Pros | Cons |
|----------|-----|------|------|
| System packages | `apt install libssl-dev` | fast, security updates from the distro | the version depends on the distro; different package names everywhere |
| Vendoring | copy the source into `third_party/` (or use a git submodule) | fully reproducible, works offline | you must update it yourself; repository bloat |
| Fetch at build time | CMake `FetchContent`, or a download script | pinned version, small repository | needs network access on first build |
| Package managers | Conan, vcpkg | many libraries, consistent versions, binary caches | one more tool to learn and set up |

Whatever you choose: **pin versions**, **verify hashes** of anything you download, and **check licenses** (MIT, BSD, Apache-2.0, zlib are permissive; GPL has obligations).

## System libraries: the `-dev` package

A library usually ships as two packages: the runtime (`libssl3`, the `.so`) and the development files (`libssl-dev`: headers, the unversioned `.so` symlink, and the `.pc` file).

```sh
sudo apt install zlib1g-dev libssl-dev        # Debian/Ubuntu
sudo dnf install zlib-devel openssl-devel     # Fedora
brew install openssl@3                        # macOS (zlib is part of the SDK)
```

## pkg-config

Every library installs a `.pc` file that describes how to compile and link against it:

```sh
$ pkg-config --modversion libcrypto
3.5.5
$ pkg-config --cflags --libs libcrypto zlib
-lcrypto -lz
$ cat /usr/lib/x86_64-linux-gnu/pkgconfig/zlib.pc
prefix=/usr
includedir=${prefix}/include
libdir=${prefix}/lib/x86_64-linux-gnu
Name: zlib
Version: 1.3.1
Libs: -L${libdir} -lz
Cflags: -I${includedir}
```

In a Makefile:

```make
PKGS     := zlib libcrypto
CPPFLAGS += $(shell pkg-config --cflags $(PKGS))
LDLIBS   += $(shell pkg-config --libs $(PKGS))

# Fail early with a helpful message instead of a cryptic compile error:
ifneq ($(shell pkg-config --exists $(PKGS) && echo ok),ok)
  $(error Missing dependencies: install zlib and OpenSSL development packages)
endif
```

- `pkg-config --atleast-version=3.0 libcrypto` checks the version.
- `PKG_CONFIG_PATH=/opt/foo/lib/pkgconfig` adds search paths (needed for Homebrew's keg-only OpenSSL, or for libraries in your home directory).
- `pkg-config --static --libs` lists the extra libraries needed for static linking.

## CMake: `find_package`

```cmake
find_package(ZLIB REQUIRED)
find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)

target_link_libraries(app PRIVATE ZLIB::ZLIB OpenSSL::Crypto)
```

`find_package` works in two modes:

- **Module mode**: CMake ships a `FindZLIB.cmake` script that searches the system.
- **Config mode**: the library installs `FooConfig.cmake` (`lib/cmake/Foo/`) describing its targets. Point CMake at unusual locations with `-DCMAKE_PREFIX_PATH=/opt/foo` or `-DFoo_DIR=...`.

Either way, you get **imported targets** (`ZLIB::ZLIB`) that carry their include directories, definitions and transitive dependencies. Link them like your own targets; never use raw `-I`/`-l` flags.

For a library that only has a `.pc` file:

```cmake
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium>=1.0.18)
target_link_libraries(app PRIVATE PkgConfig::SODIUM)
```

## CMake: `FetchContent`

`FetchContent` downloads a dependency at configure time and makes it part of your build:

```cmake
include(FetchContent)
FetchContent_Declare(cjson
  URL      https://github.com/DaveGamble/cJSON/archive/refs/tags/v1.7.18.tar.gz
  URL_HASH SHA256=3aa806844a03442c00769b83e99970be70fbef03735ff898f4811dd03b9f5ee5
  DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(cjson)      # downloads, then add_subdirectory() on its CMakeLists.txt
```

- **Always** pin a version (a tag or commit) and a hash. `GIT_TAG main` makes builds non-reproducible and is a supply-chain risk.
- If the dependency's own `CMakeLists.txt` does not suit you (it builds too much, or has no proper targets), add `SOURCE_SUBDIR none`: CMake then downloads it without adding its build, and you write a small target yourself from `${cjson_SOURCE_DIR}`.
- `-DFETCHCONTENT_FULLY_DISCONNECTED=ON` builds offline once the dependencies have been downloaded. `-DFETCHCONTENT_SOURCE_DIR_CJSON=/path` uses a local copy instead.
- Since CMake 3.24, `FIND_PACKAGE_ARGS` in `FetchContent_Declare` tries `find_package` first and downloads only if that fails.

## Vendoring with make

make has no `FetchContent`, but a download rule with hash verification gives you the same guarantees:

```make
CJSON_VERSION := 1.7.18
CJSON_SHA256  := 3aa806844a03442c00769b83e99970be70fbef03735ff898f4811dd03b9f5ee5
CJSON_DIR     := third_party/cJSON-$(CJSON_VERSION)

$(CJSON_DIR)/cJSON.c:
	mkdir -p third_party
	curl -fsSL -o third_party/cjson.tar.gz https://github.com/.../v$(CJSON_VERSION).tar.gz
	echo "$(CJSON_SHA256)  third_party/cjson.tar.gz" | sha256sum -c -
	tar -xzf third_party/cjson.tar.gz -C third_party
```

Or commit the files (small single-file libraries such as cJSON, stb, or sqlite's amalgamation are often vendored like this), or add the project as a `git submodule` pinned to a commit.

## Package managers: Conan and vcpkg

```sh
# vcpkg (manifest mode): a vcpkg.json lists the dependencies
vcpkg new --application && vcpkg add port zlib openssl cjson
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake

# Conan 2: a conanfile.txt lists the dependencies
conan install . --output-folder=build --build=missing
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake
```

Both build or download binaries for your exact compiler and settings, then hand them to CMake through a toolchain file. Your `CMakeLists.txt` keeps using plain `find_package`, which is why you should write it that way. The C++ guide covers them in depth.

## Debugging tips

- `pkg-config --debug libcrypto`: see where it searched.
- `cmake --find-package` is legacy; use `cmake -S . -B b --debug-find-pkg=OpenSSL` to trace the search.
- `cmake -LA build-cmake | grep -i openssl`: see what was found (`OPENSSL_INCLUDE_DIR`, ...).
- `ldd ./app` / `readelf -d ./app`: confirm which library *versions* end up being loaded.

## Common pitfalls

- Compiling against one version's headers and linking another's library (two OpenSSL installs). The `#define OPENSSL_VERSION_NUMBER` in the header and `OpenSSL_version()` at run time disagree.
- Downloading `latest` or `main`: builds change under you.
- Forgetting the license file of vendored code.
- Hard-coding `/usr/include/...` paths instead of asking pkg-config or CMake.

## Further reading

- pkg-config guide: <https://people.freedesktop.org/~dbn/pkg-config-guide.html>
- CMake, Using Dependencies Guide: <https://cmake.org/cmake/help/latest/guide/using-dependencies/index.html>
- vcpkg: <https://learn.microsoft.com/vcpkg/>, Conan: <https://docs.conan.io/2/>
