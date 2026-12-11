#!/usr/bin/env bash
# Builds and installs geometry into a temporary prefix (static, then shared), then
# builds the separate consumer/ project against the installed package and runs it.
# Usage: tests/package_test.sh <source-dir>
set -eu
SRC=$(cd "${1:?usage: package_test.sh <source-dir>}" && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
gen=(); command -v ninja >/dev/null && gen=(-G Ninja)

for kind in static shared; do
    shared=OFF; [ "$kind" = shared ] && shared=ON
    cmake -S "$SRC" -B "$W/build-$kind" "${gen[@]}" -DBUILD_SHARED_LIBS=$shared -DGEOMETRY_BUILD_TESTS=OFF > "$W/log" \
        || { cat "$W/log"; exit 1; }
    cmake --build "$W/build-$kind" > "$W/log" || { cat "$W/log"; exit 1; }
    cmake --install "$W/build-$kind" --prefix "$W/prefix-$kind" > "$W/log"

    cmake -S "$SRC/consumer" -B "$W/consumer-$kind" "${gen[@]}" -DCMAKE_PREFIX_PATH="$W/prefix-$kind" > "$W/log" \
        || { cat "$W/log"; exit 1; }
    cmake --build "$W/consumer-$kind" > "$W/log" || { cat "$W/log"; exit 1; }
    out=$("$W/consumer-$kind/consumer")
    [ "$out" = "consumer built against geometry 1.2.0
rectangle  area     12.000  perimeter     14.000" ] || { echo "FAIL $kind consumer: $out"; exit 1; }
    echo "ok   $kind: installed, found by find_package, consumer runs"

    # The installed program finds its library through its RPATH ($ORIGIN/../lib).
    echo "circle 1" | "$W/prefix-$kind/bin/shapes" > /dev/null && echo "ok   $kind: installed shapes runs"
done

lib=$(find "$W/prefix-shared" -name 'libgeometry.so.1.2.0')
[ -n "$lib" ] && [ -L "${lib%.2.0}" ] && echo "ok   shared: libgeometry.so.1.2.0 with the libgeometry.so.1 soname link"
# Hidden visibility: the API is exported, but inline functions defined in the
# headers (VISIBILITY_INLINES_HIDDEN) are not: 22 exported symbols instead of 39.
exported=$(nm -DC --defined-only "$lib")
if grep -q 'geometry::parse_shape' <<< "$exported" && ! grep -q 'Circle::name' <<< "$exported"; then
    echo "ok   shared: GEOMETRY_API symbols exported, inline functions hidden"
else
    echo "FAIL exported symbols:"; echo "$exported"; exit 1
fi
# A consumer asking for an incompatible major version is refused.
mkdir "$W/v2" && printf 'cmake_minimum_required(VERSION 3.24)\nproject(v2 LANGUAGES CXX)\nfind_package(geometry 2.0 CONFIG REQUIRED)\n' > "$W/v2/CMakeLists.txt"
if cmake -S "$W/v2" -B "$W/v2/build" -DCMAKE_PREFIX_PATH="$W/prefix-static" > "$W/log" 2>&1; then
    echo "FAIL find_package(geometry 2.0) should fail"; exit 1
fi
grep -q 'version: 1.2.0' "$W/log" && echo "ok   find_package(geometry 2.0) is refused (SameMajorVersion)"
echo "all package tests passed"
