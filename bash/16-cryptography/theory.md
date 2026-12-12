# 16 · Cryptography from the command line

## Goals

- Check that a file has not changed, and who wrote it.
- Encrypt with a password, in a way that detects changes.
- Read certificates.
- Use keys in scripts without showing them to everybody.

Which tool is for what:

| You want | Use |
|----------|-----|
| to detect an accident | a hash: `sha256sum` |
| to prove who wrote it | a signature: `ssh-keygen -Y`, `gpg`, `openssl pkeyutl` |
| that nobody else can read it | encryption: `gpg --symmetric`, `age` |
| random numbers | `openssl rand`, `/dev/urandom`. Never `$RANDOM` |

## Hashes

```console
$ printf hello | sha256sum
2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824  -
$ echo hello | sha256sum
5891b5b522d5df086d0ff0b110fbd9d21bb4fc7163af34d08286a2e846f6be03  -
```

They are different, because `echo` adds a newline. It is the commonest mistake when comparing with another program.

```console
$ sha256sum a b > SHA256SUMS; echo TWO > b
$ sha256sum -c SHA256SUMS; echo "code $?"
a: OK
b: FAILED
sha256sum: WARNING: 1 computed checksum did NOT match
code 1
```

`-c` checks the files **in the list**. It does not notice new files. And if an attacker can change the file, they can also change the hash beside it. A hash is only worth what the place that you got it from is worth. MD5 and SHA-1 are broken for this.

An HMAC is a hash with a key: only somebody with the key can compute it.

## Signatures

The private key signs, and the public one verifies.

**With an ssh key**, which you probably have already:

```console
$ ssh-keygen -q -t ed25519 -N '' -C ana -f id
$ ssh-keygen -Y sign -f id -n file a
Signing file a
Write signature to a.sig
$ echo "ana@example.com $(cat id.pub)" > allowed
$ ssh-keygen -Y verify -f allowed -I ana@example.com -n file -s a.sig < a
Good "file" signature for ana@example.com with ED25519 key SHA256:g2hNg/MQYX6cnKygNXKnHM+RAOE7jpc4Hzu42PKZrA8
$ ssh-keygen -Y verify -f allowed -I ana@example.com -n file -s a.sig < b; echo "code $?"
Signature verification failed: incorrect signature
Could not verify signature.
code 255
```

`allowed` says which keys you trust, and for whom. `-n` is the purpose: a signature for `file` is not valid for `git`.

**With gpg**, which Linux distributions use:

```console
$ gpg --detach-sign --armor a
$ gpg --verify a.asc a
gpg: Good signature from "Ana <ana@example.com>" [ultimate]
```

`gpg --verify` returns 0 for **any** key that you have imported. Check whose it is, or use `gpgv` with only the keys that you accept.

**With openssl**, with keys in PEM format:

```sh
openssl genpkey -algorithm ed25519 -out key.pem
openssl pkey -in key.pem -pubout -out pub.pem
openssl pkeyutl -sign -rawin -inkey key.pem -in f -out f.sig
openssl pkeyutl -verify -rawin -pubin -inkey pub.pem -in f -sigfile f.sig
```

## Encryption with a password

```sh
gpg --symmetric --cipher-algo AES256 file       # creates file.gpg
gpg --decrypt file.gpg
```

A password is not a key. It is turned into one with a **slow** function (KDF), so that trying millions of passwords is expensive. With `gpg`, `--s2k-count 65011712` makes it as slow as it allows.

Encryption must also be **authenticated**: changing a byte must be an error. `gpg` does this. `openssl enc` does not:

```console
$ openssl enc -aes-256-gcm -pbkdf2 -in f -out f.gcm -pass file:p
enc: AEAD ciphers not supported
```

With `openssl enc -aes-256-cbc -pbkdf2`, a changed file can decrypt to garbage without any error. You will find it in many scripts. For something new, use `gpg` or [`age`](https://age-encryption.org).

`gpg` writes the text while it reads, and checks at the end. Until it ends with the code 0, do not use what it wrote.

## Secrets in scripts

Any user of the machine can see the arguments of every process:

```sh
gpg --passphrase "$password" ...       # WRONG: visible with ps
```

These are better, from best to worst:

- another descriptor: `--passphrase-fd 3 ... 3< <(printf '%s\n' "$password")`. `printf` is part of Bash, so there is no process;
- a file that only you can read (`chmod 600`, or `umask 077` before creating it);
- an environment variable, which your user and root can see, and which children inherit.

To ask for one: `IFS= read -r -s -p "Password: " password`. And `set +x` while you use it.

## Certificates

```console
$ openssl x509 -in c.pem -noout -subject -enddate -ext subjectAltName
subject=CN=localhost
notAfter=Jan 11 05:51:34 2027 GMT
X509v3 Subject Alternative Name:
    DNS:localhost
```

| | |
|---|---|
| `openssl s_client -connect host:443 -servername host < /dev/null` | the certificate of a server |
| `openssl x509 -checkend 86400` | code 1 if it expires within a day |
| `openssl verify -CAfile ca.pem c.pem` | is it signed by this CA? |
| `openssl req -x509 -newkey ed25519 -nodes -subj /CN=localhost -days 30 ...` | a self-signed one, for tests |

`s_client` continues although the certificate is not valid. For a real check, add `-verify_return_error`.

## Debugging tips

- `xxd` and `od -c` show the bytes. An extra `0a` at the end is a newline.
- `openssl asn1parse -in key.pem` and `gpg --list-packets file.gpg` show what is inside a file.
- `ssh-keygen -lf id.pub` prints the fingerprint of a key.

## Common pitfalls

- Binary data in a variable. Bash loses the bytes with a 0. Convert it to hexadecimal or base64.
- `base64` cuts the lines at 76 characters. Use `-w 0`.
- Verifying, and continuing in spite of the result. Use `if ! verify; then exit 1; fi`.
- `[[ $a == "$b" ]]` to compare secrets takes longer when more characters are equal. In a service on the network, do not do this with Bash.
- Inventing your own format. If a tool exists, use it.

## Further reading

- `man ssh-keygen`, "ALLOWED SIGNERS"; `man gpg`; `man openssl-x509`
- RFC 6238, the codes of two-factor authentication
