# 13 · Exercise: `digest`, a tool with three dependencies

## Dependencies

- `make` or `cmake`, `gcc` or `clang`, and `pkg-config`
- zlib and OpenSSL 3 development files
- `curl` and `sha256sum` (for the make build; network access on the first build). On macOS, use `make SHA256SUM="shasum -a 256"`.

```sh
sudo apt install build-essential cmake pkg-config zlib1g-dev libssl-dev curl   # Debian/Ubuntu
sudo dnf install gcc make cmake pkgconf-pkg-config zlib-devel openssl-devel curl  # Fedora
brew install cmake pkg-config openssl@3                                         # macOS
export PKG_CONFIG_PATH="$(brew --prefix openssl@3)/lib/pkgconfig"               # macOS
```

## Goal

Write a file-inspection tool that uses three third-party libraries, each obtained in a different way:

| Library | Used for | make | CMake |
|---------|----------|------|-------|
| zlib | CRC-32 and the compressed size | `pkg-config` | `find_package(ZLIB)` |
| OpenSSL `libcrypto` | SHA-256 | `pkg-config` | `find_package(OpenSSL ... COMPONENTS Crypto)` |
| cJSON 1.7.18 | JSON output | download + `sha256sum -c` into `third_party/` | `FetchContent` with `URL_HASH` |

## Requirements

1. `digest [--json] <file>...`: for each file, stream its contents in chunks of 64 KiB (never load the whole file into memory) and compute:
   - the size in bytes;
   - the CRC-32, with zlib's `crc32()`;
   - the SHA-256, with OpenSSL's `EVP_DigestInit_ex`, `EVP_DigestUpdate` and `EVP_DigestFinal_ex`, using `EVP_sha256()`;
   - the size after `deflate` at level 9, counting the output without storing it.
2. Without `--json`, print a table. With `--json`, build a cJSON document and print it with `cJSON_Print`:

   ```json
   {
       "versions": {"zlib": "1.3.1", "openssl": "OpenSSL 3.5.5 ...", "cjson": "1.7.18"},
       "files": [{"name": "a.txt", "size": 6, "crc32": "363a3020", "sha256": "5891b5b5...", "deflated": 14}]
   }
   ```

   Free every cJSON object and every OpenSSL context.
3. **Makefile**:
   - It gets the flags for `zlib` and `libcrypto` from `pkg-config`, and fails with a clear message, including install commands, if they are missing.
   - It downloads cJSON 1.7.18 to `third_party/`, **verifies its SHA-256 before extracting it**, and compiles `cJSON.c` as part of the program.
   - `make distclean` also removes `third_party/`.
4. **CMakeLists.txt**:
   - It uses `find_package` and imported targets for zlib and OpenSSL (requiring OpenSSL ≥ 3.0).
   - It gets cJSON with `FetchContent`, pinned by URL and hash, with `SOURCE_SUBDIR none`, and builds it as a small static library target.
5. The program prints the versions of the libraries **it actually runs with** (`zlibVersion()`, `OpenSSL_version(OPENSSL_VERSION)`, `cJSON_Version()`), not the header macros.
6. Exit status 1 if any file cannot be read; the other files are still processed.

## How to test

```sh
printf 'hello\n' > a.txt
make && ./build/release/digest a.txt
sha256sum a.txt                                   # must match
./build/release/digest --json a.txt /etc/hosts | python3 -m json.tool
cmake -S . -B build-cmake && cmake --build build-cmake && ./build-cmake/digest --json a.txt
make asan && ./build/asan/digest /usr/bin/* > /dev/null   # no leaks (LeakSanitizer)

# Simulate tampering: corrupt the expected hash in the Makefile, then:
make distclean && make                            # the download must be rejected
```

## Stretch goals

- Use `pkg_check_modules(... IMPORTED_TARGET)` for zlib in CMake instead of `find_package`, and compare.
- Add `FIND_PACKAGE_ARGS` so CMake uses a system-installed cJSON when one exists.
- Write a `vcpkg.json` manifest for the three dependencies and build with the vcpkg toolchain file.
