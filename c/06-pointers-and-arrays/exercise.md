# 06 · Exercise: a generic array toolkit

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))

## Goal

Implement a small library of array algorithms, some specific to `int` and some generic over any element type, and a command-line driver for it.

## Requirements

Library (`include/arrayutil.h`, `src/arrayutil.c`):

1. `void reverse_ints(int *begin, int *end)`: reverse in place using **two pointers** that walk towards each other. No `[]` indexing allowed.
2. `size_t count_if(const int *v, size_t n, bool (*pred)(int))`: count the elements for which `pred` returns true.
3. `void gsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))`: a **generic insertion sort**, with the same contract as `qsort`. Work with `unsigned char *` and `memcpy` (or a byte-swap helper); you must not assume anything about the element type.
4. `void *gfind(const void *key, const void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))`: generic linear search; returns a pointer to the first match, or `NULL`.
5. `void transpose(const int *in, int *out, size_t rows, size_t cols)`: transpose a `rows × cols` matrix stored as a flat array.
6. Every pointer parameter that is only read is `const`.

Driver (`src/main.c`):

7. `arrays ints <n>...`: print the numbers reversed, sorted ascending, sorted descending (two different comparators passed to `gsort`), and how many are even and how many are negative (two predicates passed to `count_if`).
8. `arrays words <w>...`: sort the words with `gsort` (careful: the elements are `char *`), then use `gfind` to report the index of `"apple"`, or say it is not there.
9. `arrays matrix`: transpose a hard-coded 2×3 matrix and print both.
10. `arrays selftest`: fill arrays of random `int`s and `double`s, sort one copy with `gsort` and another with `qsort`, and check that the results are identical (`memcmp`). Repeat for many sizes, including 0 and 1. Print `selftest: OK`.
11. Pick the subcommand through a **table** of `{ const char *name; int (*run)(int argc, char **argv); }`.

## Example

```
$ ./build/release/arrays ints 5 -3 9 1 8
reversed:   8 1 9 -3 5
ascending:  -3 1 5 8 9
descending: 9 8 5 1 -3
even:       1
negative:   1
$ ./build/release/arrays words pear apple fig
sorted:     apple fig pear
"apple" found at index 0
$ ./build/release/arrays matrix
1 2 3
4 5 6
transposed:
1 4
2 5
3 6
$ ./build/release/arrays selftest
selftest: OK
```

## How to test

```sh
make asan && ./build/asan/arrays selftest       # any out-of-bounds access is reported
./build/asan/arrays ints                        # zero numbers: must not crash
```

## Stretch goals

- Implement `gbsearch` (binary search) and use it on the sorted words.
- Make `gsort` *stable* and show the difference with `qsort` by sorting `struct`s by one key.
- Replace insertion sort with merge sort (it needs a temporary buffer: exercise 08).
