# 04 · Exercise: `bits`, an integer inspector

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))

## Goal

Write a command-line tool that inspects integers and performs arithmetic **without ever invoking undefined behavior**.

## Requirements

1. `bits show <n>`: parse `n` (decimal, `0x` hex or `0` octal, as `strtoll` with base 0 does) into an `int64_t` and print:

   ```
   $ bits show 42
   dec:     42
   hex:     0x2a
   oct:     052
   bin:     0b101010
   popcnt:  3
   fits:    int8 int16 int32 int64
   ```

   - `bin` has no leading zeros (`0b0` for zero). For negative numbers, print the 64-bit two's complement bit pattern (and the hex and octal of the bits as `uint64_t`).
   - `popcnt` counts the set bits. Implement it yourself with bitwise operators; do not use `__builtin_popcount`.
   - `fits` lists every signed type among `int8`, `int16`, `int32` and `int64` whose range contains the value (use the `INTn_MIN`/`INTn_MAX` macros).
2. `bits add <a> <b>`, `bits sub <a> <b>` and `bits mul <a> <b>`: compute in `int64_t`. On overflow, print `overflow` to `stderr` and exit with status 2. Detect overflow **before** performing the operation (do not use `__builtin_*_overflow`).
3. `bits shl <n> <k>`: shift the bits of `n`, as a `uint64_t`, left by `k`. If `k` is not in `0..63`, print an error and exit with status 2.
4. Parsing: reject empty strings, trailing garbage (`12abc`) and out-of-range values (check `errno == ERANGE`), with exit status 1 and a message.
5. Dispatch the subcommands with `strcmp` and a small table or `if`/`else` chain, and the operator with a `switch`.
6. No warnings with `-Wall -Wextra -Wpedantic`, and **no runtime errors** under `make asan` (UBSan) for every example below.

## How to test

```sh
make asan
./build/asan/bits show 42
./build/asan/bits show -1                     # bin: 64 ones, fits: all four
./build/asan/bits show 0x7fffffffffffffff
./build/asan/bits add 9223372036854775807 1   # overflow, exit 2
./build/asan/bits mul -9223372036854775808 -1 # overflow, exit 2
./build/asan/bits sub -9223372036854775808 1  # overflow, exit 2
./build/asan/bits mul 3037000499 3037000499   # 9223372030926249001
./build/asan/bits shl 1 63                    # 9223372036854775808 (as unsigned)
./build/asan/bits shl 1 64                    # error, exit 2
./build/asan/bits show 12abc                  # error, exit 1
echo $?
```

## Stretch goals

- Add `bits float <x>`: print the sign, exponent and mantissa fields of a `double` (copy the bytes into a `uint64_t` with `memcpy`; why not a pointer cast?).
- Accept a `0b` prefix for binary input.
- Compile with `-Wconversion` and fix every warning.
