#!/usr/bin/env sh
# Builds the program one stage at a time so every intermediate file can be inspected.
# Usage: ./stages.sh            (uses cc)
#        CC=clang ./stages.sh
set -eu

CC=${CC:-cc}
CPPFLAGS="-Iinclude"                          # only the preprocessor needs these
CFLAGS="-std=c17 -Wall -Wextra -Wpedantic"

mkdir -p build

for unit in main greet; do
    echo "== $unit.c"
    "$CC" $CPPFLAGS $CFLAGS -E "src/$unit.c"      -o "build/$unit.i"   # 1. preprocess
    "$CC" $CFLAGS -S "build/$unit.i"    -o "build/$unit.s"   # 2. compile to assembly
    "$CC"         -c "build/$unit.s"    -o "build/$unit.o"   # 3. assemble
done

echo "== link"
"$CC" build/main.o build/greet.o -o build/greet              # 4. link

echo "Built build/greet with $CC"
