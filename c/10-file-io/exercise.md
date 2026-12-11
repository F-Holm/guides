# 10 · Exercise: `carc`, a tiny archiver

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))
- `xxd` (usually comes with `vim`) to inspect the binary output: `sudo apt install xxd`

## Goal

Design and implement a simple binary archive format, like a minimal `tar`, using both stdio and POSIX I/O.

## Format

All integers are **little-endian**.

```
header:   "CARC" (4 bytes)  version: u16 = 1  count: u32
entry:    name_len: u16  name: name_len bytes (not null-terminated)
          size: u64      crc32: u32           data: size bytes
          ... repeated `count` times
```

`crc32` is the standard CRC-32 (the IEEE polynomial `0xEDB88320`, reflected, as used by zlib, gzip and PNG) of the file's data.

## Requirements

1. `carc pack <archive> <file>...`:
   - Stores each file under its **base name** (`dir/a.txt` → `a.txt`).
   - Reads the input files with POSIX `open`/`read`.
   - Writes the archive with stdio (`fopen`/`fwrite`), using explicit little-endian encoding (`put_u16le` and friends). Never `fwrite` a struct.
   - Writes to `<archive>.tmp` first, then `fflush`, `fsync` and `rename`, so a failed run never leaves a half-written archive behind.
2. `carc list <archive>`: prints `size  crc32  name` for each entry, skipping over the data with `fseek`.
3. `carc extract <archive> <dir>`:
   - Writes each file into `<dir>` with POSIX `open(..., O_WRONLY | O_CREAT | O_EXCL, 0644)` and a `write_all` loop that handles short writes.
   - **Rejects** names that are empty, contain `/`, or are `.` or `..` (print an error and stop with exit status 1).
   - Verifies each file's CRC-32 while extracting, and reports a mismatch.
4. Validate everything you read: the magic, the version, truncated files (`fread` returning less than expected), and absurd sizes. Print a clear error for each, and never crash or overflow.
5. Every I/O call's result is checked, including `fclose`.
6. Implement CRC-32 yourself: a 256-entry table generated at startup, or computed bit by bit.

## Example

```
$ printf 'hello\n' > a.txt; head -c 100000 /dev/urandom > b.bin
$ ./build/release/carc pack test.carc a.txt b.bin
$ ./build/release/carc list test.carc
       6  363a3020  a.txt
  100000  1c2b8a7e  b.bin            (your CRC differs: random data)
$ mkdir out && ./build/release/carc extract test.carc out && cmp a.txt out/a.txt && echo same
same
$ xxd test.carc | head -2
00000000: 4341 5243 0100 0200 0000 0500 612e 7478  CARC........a.tx
```

## How to test

```sh
make asan
crc32 a.txt                                 # from libarchive-zip-perl, to compare CRCs
head -c 20 test.carc > broken.carc && ./build/asan/carc list broken.carc   # truncated: clean error
printf 'CARC\x01\x00\x01\x00\x00\x00\x02\x00..' > evil.carc
head -c 12 /dev/zero >> evil.carc           # size 0, crc 0
./build/asan/carc extract evil.carc out     # "refusing unsafe name '..'"
strace -e trace=openat,rename ./build/release/carc pack t.carc a.txt   # see the temp file and the rename
```

## Stretch goals

- Store the Unix permissions (`st_mode & 0777` from `fstat`) and restore them with `fchmod`.
- Add `carc cat <archive> <name>` that writes one file to `stdout`.
- Support directories recursively with `opendir`/`readdir`.
