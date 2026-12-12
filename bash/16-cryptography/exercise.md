# 16 · Exercise: seals, secrets and certificates

## Dependencies

- `bash` ≥ 5, GNU coreutils
- `openssl` ≥ 3, `gnupg`, and OpenSSH ≥ 8.1: `sudo apt install openssl gnupg openssh-client` (Debian/Ubuntu), `sudo dnf install openssl gnupg2 openssh-clients` (Fedora), `brew install bash coreutils openssl gnupg` (macOS)
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bats-core` (macOS)

## Goal

Write four small security tools. Each one only connects programs that already exist. The difficulty is not leaving any hole between them.

## Requirements

1. **`sealed.sh`** proves that a folder is as its author left it:
   - `sign KEY FOLDER` writes `SHA256SUMS`, with the hash of every file, and `SHA256SUMS.sig`, its signature with an ssh key;
   - `verify ALLOWED SIGNER FOLDER` checks the signature, and then the files. It detects files that have changed, **and those added or removed**. Links are not accepted.

   ```console
   $ ./sealed.sh sign id f
   $ ./sealed.sh verify allowed ana@example.com f
   sealed.sh: signed by ana@example.com, without changes
   $ echo X > f/a; touch f/new
   $ ./sealed.sh verify allowed ana@example.com f; echo "code $?"
   sealed.sh: these files have changed:
     ./a
     ./new
   code 1
   ```

2. **`secret.sh encrypt FILE`** creates `FILE.gpg`, and **`secret.sh decrypt FILE.gpg`**, the original, which only its owner can read:
   - the password is the first line of `$SECRET_PASSWORD_FILE`. Without it, the script asks, and, to encrypt, asks twice;
   - the password is never in the arguments of a command;
   - with a wrong password or a damaged file, no file is created. If the result already exists, it is not overwritten;
   - the original is not deleted. Any `gpg` can open the result.

3. **`cert-days.sh [-w DAYS] FILE|HOST:PORT...`** prints the days that each certificate has left. The code is 1 if one has fewer than `DAYS` (30), or cannot be read:

   ```console
   $ ./cert-days.sh c.pem nosuch.pem; echo "code $?"
       10  c.pem
        ?  nosuch.pem
   code 1
   ```

4. **`totp.sh [TIME]`** reads from stdin a key in base32, and prints the code of six digits that an app of two-factor authentication would show. RFC 6238 has the algorithm, and examples. `openssl dgst -sha1 -mac HMAC -macopt hexkey:...` computes the HMAC.

   ```console
   $ ./totp.sh 59 <<< JBSWY3DPEHPK3PXP
   996554
   ```

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/16-cryptography/solution/cryptography.bats
cryptography.bats
 ✓ sealed: a folder without changes
 ✓ sealed: a file changed, removed or added
 ✓ sealed: a link is not a file
 ✓ sealed: another list, or another signer
 ✓ secret: there and back
 ✓ secret: a wrong password, or a change, leave nothing
 ✓ secret: the password is not in the arguments of any command
 ✓ cert-days: files
 ✓ cert-days: a server
 ✓ totp: the examples of RFC 6238
 ✓ totp: keys as they are written

11 tests, 0 failures
```

The references are in [`solution/`](solution).

## Questions

1. In `sealed.sh verify`, why does the signature go before the hashes? What would be wrong in the other order?
2. An attacker replaces the folder with an **older** version, also signed by ana. Does `sealed.sh` notice? How would you solve it?
3. `totp.sh` breaks one of the rules of the theory. Which one? How serious is it?
4. Why does `secret.sh` write to a temporary file, if `gpg` already detects the changes?

## Stretch goals

- Try `sealed.sh` with the key of your GitHub account. `https://github.com/USER.keys` publishes the public ones.
- Let `secret.sh` encrypt for a person, with their public key, instead of with a password.
- Run `cert-days.sh` once a day with `cron`, or a systemd timer.
