# 20 · RAII wrappers for OpenSSL

## Goals

- Wrap a C library's objects in C++ types that cannot leak, double-free or be misused.
- Turn OpenSSL's error queue into exceptions, and decide which failures are not errors.
- Use OpenSSL 3's EVP interfaces from C++: hashing, HMAC, PBKDF2, AES-256-GCM, Ed25519.
- Handle secrets carefully: memory that wipes itself, constant-time comparisons, fixed-size key types.

[C exercises 21](../../c/21-hashing-and-symmetric-crypto/theory.md) and [22](../../c/22-public-key-crypto/theory.md) explain the cryptography: what a hash, a MAC, a KDF, AEAD and a signature are for. This exercise is about **API design**: the same EVP calls, wrapped so that the C++ compiler enforces the rules that C leaves to discipline.

## Owning handles with `unique_ptr`

Every OpenSSL object has a matching free function: `EVP_MD_CTX_new` / `EVP_MD_CTX_free`, `BIO_new` / `BIO_free_all`, and so on. Unlike a file descriptor (exercise 17), these **are** pointers, so `std::unique_ptr` with a custom deleter fits:

```cpp
template <auto Free>                       // the free function is a template argument
struct Deleter {
    template <typename T>
    void operator()(T *p) const noexcept { Free(p); }
};
template <typename T, auto Free>
using Handle = std::unique_ptr<T, Deleter<Free>>;

using MdCtx = Handle<EVP_MD_CTX, EVP_MD_CTX_free>;
MdCtx ctx(EVP_MD_CTX_new());               // freed on every path
```

Why `template <auto Free>` rather than the usual `std::unique_ptr<T, decltype(&free_fn)>`? With a function pointer as the deleter, every handle stores that pointer, and must be given it at construction. With the function as a template argument, the deleter is an empty type, and the handle is one pointer wide. The tests check it at compile time:

```cpp
static_assert(sizeof(Handle<EVP_MD_CTX, EVP_MD_CTX_free>) == sizeof(void *));
static_assert(sizeof(std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>) == 2 * sizeof(void *));
```

Exercise 17 needed its own class because a descriptor is an `int`. Here the standard type does the work, so prefer it.

### Own it from the first moment

An object must be owned **before** anything can throw:

```cpp
// Leaks if the check throws: key is a raw pointer at that moment.
EVP_PKEY *key = PEM_read_bio_PrivateKey(bio, nullptr, cb, nullptr);
if (!EVP_PKEY_is_a(key, "ED25519")) throw Error("not an Ed25519 key");

// Safe: the handle frees it, whatever happens next.
Handle<EVP_PKEY, EVP_PKEY_free> key(check(PEM_read_bio_PrivateKey(bio, nullptr, cb, nullptr), "PEM_read"));
if (!EVP_PKEY_is_a(key.get(), "ED25519")) throw Error("not an Ed25519 key");
return PrivateKey(key.release());          // ownership moves to the result
```

### Reference counting: copies that share

Some OpenSSL objects are reference-counted: `EVP_PKEY_up_ref` adds an owner, and each `EVP_PKEY_free` removes one. That makes a copyable type possible, like `shared_ptr`:

```cpp
PublicKey::PublicKey(const PublicKey &other) : key_(other.key_.get()) {
    check(EVP_PKEY_up_ref(key_.get()), "EVP_PKEY_up_ref");     // now both free their own reference
}
```

The wrappers use both policies on purpose. A `PublicKey` is cheap to share. A `PrivateKey` is move-only, so that a copy of a secret cannot appear by accident.

## Errors

OpenSSL functions report failure by their return value: `1` for success in most functions, `nullptr` for constructors, and sometimes `0` or a negative number. The details go to a **per-thread error queue**. The wrappers check every call and turn failures into exceptions that carry the queue:

```cpp
[[noreturn]] void throw_error(std::string_view what) {
    std::string message(what);
    while (const unsigned long code = ERR_get_error()) {       // drain the queue
        char text[256];
        ERR_error_string_n(code, text, sizeof text);
        message += "\n  ";
        message += text;
    }
    throw Error(message);
}

inline void check(int rc, std::string_view what) { if (rc != 1) throw_error(what); }
template <typename T> T *check(T *p, std::string_view what) { if (!p) throw_error(what); return p; }
```

```console
$ cryptool hash -a NOPE file
cryptool: unknown digest algorithm
  error:0308010C:digital envelope routines::unsupported
```

**Drain the queue.** Entries left behind attach themselves to the next, unrelated failure on that thread. The tests check `ERR_peek_error() == 0` after each error.

**Not every failure is an error.** A signature that does not verify and a GCM tag that does not match are **answers**: `verify` returns `false`, and `open` returns `std::nullopt`. Neither throws. OpenSSL still queues an entry for the bad signature, so `verify` clears it.

## Bytes, views and sizes

```cpp
using Bytes = std::vector<std::uint8_t>;
using ByteView = std::span<const std::uint8_t>;            // any contiguous bytes, not owned
using AesKey = std::array<std::uint8_t, 32>;               // the size is part of the type
```

- Taking `ByteView` parameters lets callers pass a `Bytes`, a `std::array`, part of a buffer, or a string (through `as_bytes(std::string_view)`), with no copies.
- `AesKey` cannot be 31 or 33 bytes: that mistake becomes a compile error, instead of a runtime check that someone forgot.
- The EVP cipher functions take `int` lengths. Converting a `size_t` silently would truncate data over 2 GiB, so `to_int` throws instead.

## Secrets in memory

A key in a `std::vector` stays in the freed heap block after the vector is destroyed, until something reuses it. A core dump, a swap file, or a heap-reading bug can find it there. An allocator can wipe memory before freeing it:

```cpp
template <typename T>
struct CleansingAllocator {
    using value_type = T;
    T *allocate(std::size_t n) { return std::allocator<T>{}.allocate(n); }
    void deallocate(T *p, std::size_t n) noexcept {
        OPENSSL_cleanse(p, n * sizeof(T));                   // not removed by the optimizer, unlike memset
        std::allocator<T>{}.deallocate(p, n);
    }
    // plus a converting constructor and operator==
};
using SecureBytes = std::vector<std::uint8_t, CleansingAllocator<std::uint8_t>>;
```

`pbkdf2` returns `SecureBytes`, and so does `open`, whose plaintext may be secret. This is defense in depth with limits: copies the program makes elsewhere (a `std::string` holding the password, registers, the stack) are not wiped. Keep secrets in few places, for a short time.

Compare MACs and tags with `CRYPTO_memcmp`, never `==` or `memcmp`, which stop at the first difference: the time taken would reveal how many leading bytes were right.

## The EVP interfaces in OpenSSL 3

**Fetching algorithms by name.** OpenSSL 3 loads algorithms from providers. `EVP_MD_fetch(nullptr, "SHA256", nullptr)` returns an `EVP_MD` that must be freed, so it gets a handle too. Fetching by name means `Digest("SHA3-256")` or `Digest("BLAKE2b512")` work without new code.

**Parameters.** Newer interfaces (`EVP_MAC`, `EVP_KDF`) take an array of `OSSL_PARAM`, terminated by an end marker:

```cpp
const OSSL_PARAM params[] = {
    OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, name.data(), 0),
    OSSL_PARAM_construct_end(),
};
EVP_MAC_init(ctx.get(), key.data(), key.size(), params);
```

**Streaming.** `Digest`, `hmac_stream`, `seal_stream` and `open_stream` read 64 KiB at a time, so memory use does not depend on the file size. Ed25519 is the exception: it hashes the message twice internally, so OpenSSL only offers one-shot signing, and `cryptool sign` reads the whole file.

**A test vector beats a round trip.** Encrypting and decrypting back proves only that the two functions agree with each other. The tests compare against published vectors (FIPS 180 for SHA-2, RFC 4231 for HMAC, RFC 7914 for PBKDF2, the GCM specification, RFC 8032 for Ed25519) and against the `openssl` command line tool.

## Streaming decryption and unauthenticated output

GCM decryption produces plaintext **before** it can check the tag at the end. Streaming to the destination file would leave unverified (possibly attacker-modified) data there on failure. The fix is a temporary file, renamed over the target only after the tag checks. An RAII guard makes "remove it on any failure" automatic:

```cpp
TempFile out(out_path);                      // writes out_path.partial-PID
if (!open_stream(key, nonce, header, tag, in, length, out.stream()))
    return 1;                                // ~TempFile removes the partial file
out.commit();                                // rename(): atomic, all or nothing
```

The header (the magic, the iteration count, the salt and the nonce) is passed as **additional authenticated data**. An attacker who lowers the iteration count in the file makes the tag check fail. The tests flip a bit in each region of the file to check this.

## A surprise: the password prompt

`PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr)` with a null password callback does **not** fail on an encrypted key. On a terminal, it prompts, and blocks:

```console
$ cryptool sign encrypted.pem file file.sig        (a build with a null callback)
Enter PEM pass phrase:
```

A library must not talk to the user's terminal, so the wrappers pass a callback that returns no password, and reading an encrypted key fails with an error instead.

## Debugging tips

- **Where did an OpenSSL error come from?** Break in your own error path, where the C++ caller is still on the stack:

  ```console
  (gdb) break ossl::throw_error
  (gdb) run hash -a NOPE file
  #0  ossl::throw_error (what="unknown digest algorithm") at src/core.cpp:8
  #1  ossl::check<evp_md_st> (p=0x0, what="unknown digest algorithm") at include/ossl/core.hpp:49
  #2  ossl::Digest::Digest (this=0x7fffffffcf70, algorithm="NOPE") at src/digest.cpp:13
  (gdb) print/x (unsigned long)ERR_peek_error()
  $1 = 0x308010c
  ```

  `openssl errstr 308010C` decodes a code: `error:0308010C:digital envelope routines::unsupported`.
- `break ERR_new` stops wherever OpenSSL raises any error (`set breakpoint pending on` first: libcrypto is not loaded yet). Expect noise. Here, the first hit came from OpenSSL loading its own configuration file (`CONF_modules_load_file_ex`), an error it raises and clears internally.
- **The distribution's libcrypto has no debug information**: frames inside it show `??`. Install the debug symbols (`libssl3t64-dbgsym` on Ubuntu, from the ddebs repository), or use debuginfod (`DEBUGINFOD_URLS`), when you need to step into OpenSSL.
- **Leaks**: LeakSanitizer names the allocation (`EVP_MD_CTX_new`...) and your frame that called it. A missing handle is the usual cause.
- **Compare with the CLI**: `openssl dgst`, `openssl kdf`, `openssl pkeyutl` and `openssl pkey -text` compute the same things. When your output differs, shrink the input until the difference is obvious.

## Common pitfalls

- Holding a raw pointer from an OpenSSL constructor for even one line before wrapping it.
- Leaving entries in the error queue, or treating a failed verification as an exception.
- Comparing MACs with `==`.
- Reusing a GCM nonce with the same key. It breaks confidentiality **and** authenticity. Random 96-bit nonces are fine for up to about 2³² messages per key.
- Releasing decrypted data before the tag is verified.
- Copying private keys around: make the type move-only.
- Converting `size_t` lengths to `int` silently.

## Further reading

- OpenSSL 3 manual pages: `EVP_DigestInit_ex2(3)`, `EVP_MAC(3)`, `EVP_KDF-PBKDF2(7)`, `EVP_EncryptInit(3)` (the GCM section), `EVP_PKEY-ED25519(7)`, `ERR_get_error(3)`, `OSSL_PARAM(3)`
- The OpenSSL 3.0 migration guide: `migration_guide(7)`
- RFC 8032 (Ed25519), RFC 7914 section 11 (PBKDF2 vectors), RFC 4231 (HMAC vectors)
- OWASP: *Password Storage Cheat Sheet* (PBKDF2 iteration counts)
