# 08 · Exercise: word frequencies with a hash map

## Dependencies

- `make` or `cmake`, and `gcc` or `clang`
- `valgrind` (Linux x86-64/ARM64; on macOS use `make asan` instead)

```sh
sudo apt install build-essential clang valgrind    # Debian/Ubuntu
sudo dnf install gcc clang make valgrind           # Fedora
```

## Goal

Count how often each word appears in a text of any size, using data structures that you allocate and free yourself, with **zero** memory errors and **zero** leaks.

## Requirements

1. A hash map module (`strmap.h/.c`) from strings to counts:
   - `struct strmap *strmap_new(void)` and `void strmap_free(struct strmap *m)`.
   - `int strmap_increment(struct strmap *m, const char *key)`: adds 1 to the count of `key`, inserting it with a count of 1 if it is new. The map stores its **own copy** of the key. Returns -1 when an allocation fails.
   - `size_t strmap_size(const struct strmap *m)`.
   - `struct strmap_entry *strmap_entries(const struct strmap *m)`: returns a newly allocated array of `{const char *key; size_t count;}` for every entry. The caller frees the array, but not the keys, which still belong to the map.
   - Separate chaining, with the FNV-1a hash. When the load factor exceeds 0.75, double the number of buckets and **rehash** (moving the existing nodes, without copying keys).
   - `struct strmap` is an **opaque** type: its definition lives only in `strmap.c`.
2. `main.c`:
   - Reads `stdin` with `getline` (lines of any length).
   - Splits words on non-letters, converting them to lowercase (`can't` → `can`, `t`).
   - Prints the top N words (default 10, or `-n N`) sorted by count descending, then alphabetically. Uses `qsort` on the entries array.
   - Prints `total words: X, unique: Y` at the end.
3. Every allocation is checked. On failure, the program frees what it has, prints an error, and exits with status 1.
4. `valgrind --leak-check=full --error-exitcode=1` reports **no errors and no leaks**, and the ASan build runs cleanly.

## Example

```
$ printf 'the cat and the hat\nThe END. the end?\n' | ./build/release/wordfreq -n 3
     4 the
     2 end
     1 and
total words: 9, unique: 5
```

## How to test

```sh
make debug
curl -s https://www.gutenberg.org/cache/epub/1342/pg1342.txt | \
    valgrind --leak-check=full --error-exitcode=1 ./build/debug/wordfreq -n 5
make asan && ./build/asan/wordfreq < /usr/share/common-licenses/GPL-3
seq 1 200000 | tr '0-9' 'a-j' | ./build/release/wordfreq -n 1  # 200000 unique words: many rehashes
printf '' | ./build/asan/wordfreq                                 # empty input: no UB either
```

## Stretch goals

- Introduce a bug on purpose (a missing `free`, then a use after free), and read what valgrind and ASan report for each.
- Add `strmap_remove`.
- Replace separate chaining with open addressing (linear probing) and compare the speed with `time`.
