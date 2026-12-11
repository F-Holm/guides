# 13 · Exercise: find duplicate files

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake`
- Optional: `strace` (Linux) to watch file access

```sh
sudo apt install build-essential clang cmake ninja-build strace   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build strace           # Fedora
xcode-select --install && brew install cmake ninja                # macOS
```

## Goal

Write `dupfind`, which lists groups of files with identical contents under some directories. It must read as little as possible, never trust a hash alone, and survive unreadable files and directories.

## Requirements

1. **`dedup::scan(roots, options)`**:
   - walks each root with `recursive_directory_iterator` and the `error_code` overloads only: an error is recorded as `path: message`, and the walk continues;
   - considers regular files only, and skips symlinks unless `follow_symlinks`; with `follow_symlinks`, symlinked directories are entered too;
   - counts each file once, even with overlapping roots (`weakly_canonical`);
   - ignores files smaller than `min_size` (default 1: empty files are not reported).
2. Three stages:
   - group by size (sizes seen once are never read);
   - within a size, group by a 64-bit FNV-1a hash of the contents, read in binary mode in 64 KiB blocks;
   - within a hash, confirm byte by byte, which may split a hash group.
3. Groups are reported largest file first; paths in a group are sorted.
4. **`human_size`**: `1023 B`, `1.5 KiB`, `5.0 GiB`.
5. **`dupfind [-m MIN_BYTES] [-L] DIR...`** prints each group and a summary line. Errors go to stderr. The exit status is 0 without duplicates, 1 with duplicates, 2 for a usage error.
6. Tests:
   - `test_dup` builds a fixture with `std::filesystem` in a temporary directory (nested files, same size but different contents, files that differ only in their last block, empty files, a symlink, an unreadable file) and checks hashes, comparisons, every option, overlapping roots and error reporting;
   - `tests/cli.sh` does the same through the program, with `cp`, `chmod` and `mktemp`.

## Example

```
$ ./build/release/dupfind .
2 x 2.9 KiB:
  ./backup/blank.raw
  ./photos/blank.raw
3 x 9 B:
  ./backup/img1.jpg
  ./photos/2025/img1-copy.jpg
  ./photos/img1.jpg
6 files, 2 duplicate groups, 2.9 KiB reclaimable
$ ./build/release/dupfind photos/2025 notes.txt
dupfind: notes.txt: Not a directory
1 files, 0 duplicate groups, 0 B reclaimable
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
./build/release/dupfind -m 1000000 ~          # big duplicates in your home directory
strace -c -e trace=openat,read ./build/release/dupfind ~/some/dir   # how many files were actually read?
```

## Stretch goals

- Hard links are the same file, not duplicates: detect them (`fs::equivalent`, or `fs::hard_link_count` and the inode via `stat`), and report them separately.
- Hash only the first 4 KiB as an extra stage before the full hash, and measure the saved reads on a large tree.
- Hash the files of different size groups in parallel with the thread pool from exercise 12.
- Add `--delete-interactive`, which asks which copy to keep, and replaces the others with hard links (`fs::create_hard_link`) after a successful byte comparison.
