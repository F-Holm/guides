# 12 · Signed commits

## Goals

- Understand what a signature proves, and what the author's name does not.
- Sign commits and tags with an SSH key or with GPG.
- Verify signatures, and decide who is trusted.

## The problem

The author of a commit is text that anybody can write:

```sh
git -c user.name="Linus Torvalds" -c user.email="torvalds@linux-foundation.org" commit ...
```

The hashes protect the contents: nobody can change a commit without changing its name. But they do not say who made it. A **digital signature** does: only somebody with the private key can make it, and anybody with the public key can check it.

It answers one question: "did the holder of this key create exactly this commit?" The commit includes its tree and its parents, so a signature also covers all the history before it. It does not say that the code is good, or that the owner of the key looked at it.

## Signing with SSH

If you already use an SSH key for pushing, you have everything (Git ≥ 2.34, OpenSSH ≥ 8.2):

```sh
git config --global gpg.format ssh
git config --global user.signingKey ~/.ssh/id_ed25519.pub
git commit -S -m "Signed"                       # one commit
git config --global commit.gpgSign true         # all of them
git config --global tag.gpgSign true
```

The signature is one more header of the commit:

```console
$ git cat-file -p HEAD
tree 4b825dc642cb6eb9a060e54bf8d69288fbee4904
parent dfc467243abcb342afd3d6df93ce76560b0baec1
author Ana <ana@example.com> 1797052097 +0000
committer Ana <ana@example.com> 1797052097 +0000
gpgsig -----BEGIN SSH SIGNATURE-----
 U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgW0uU7ywLDQRAgxQNDjNm66At9h
 ...
 -----END SSH SIGNATURE-----

Signed with SSH
```

The key can also be in a hardware device (`ssh-keygen -t ed25519-sk`), or in an agent.

### Who is who

SSH keys have no names inside, so you keep a list with the keys that you accept, and for whom:

```
# allowed_signers: EMAIL [OPTIONS] KEY
ana@example.com namespaces="git" ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIGi6...
luis@example.com namespaces="git",valid-before="20260601" ssh-ed25519 AAAAC3NzaC1...
```

```console
$ git config gpg.ssh.allowedSignersFile team/allowed_signers
$ git verify-commit HEAD
Good "git" signature for ana@example.com with ED25519 key SHA256:gXeSxAxdNcTENs8yvtFpzTQHPX+v/68dvuJwD/CpHMI
```

With a key that is not in the list, the signature is mathematically correct, and still worth nothing:

```console
$ git verify-commit HEAD
Good "git" signature with ED25519 key SHA256:anqIJ5jSr2MDjxwbW1hoVw93xypcct8cETi/8xMgirA
No principal matched.
$ echo $?
1
```

`namespaces="git"` accepts the key only for Git, and not for other files signed with `ssh-keygen -Y`. `valid-after` and `valid-before` limit the dates: when somebody changes their key, the old one still verifies the old commits.

## Signing with GPG

The traditional way. A GPG key has a name, an email and an expiry date, and other people can certify it.

```console
$ gpg --quick-generate-key "Ana <ana@example.com>" ed25519 sign 1y
$ gpg --list-secret-keys --keyid-format=long
sec   ed25519/8FCD857CB5AB2458 2026-12-12 [SC] [expires: 2027-12-12]
      82E250831B990DE1DA72E2498FCD857CB5AB2458
uid                 [ultimate] Ana <ana@example.com>
$ git config --global gpg.format openpgp        # the default
$ git config --global user.signingKey 82E250831B990DE1DA72E2498FCD857CB5AB2458
```

```console
$ git verify-commit HEAD
gpg: Signature made Sat Dec 12 05:08:17 2026 UTC
gpg:                using EDDSA key 82E250831B990DE1DA72E2498FCD857CB5AB2458
gpg: Good signature from "Ana <ana@example.com>" [ultimate]
```

The keys that are accepted are those in your keyring: `gpg --import ana.asc`. Many projects use GPG to sign their releases. For a team that starts today, SSH is simpler.

## Verifying

| | |
|---|---|
| `git verify-commit HASH`, `git verify-tag v1` | exit code 0 if the signature is valid and trusted |
| `git log --show-signature` | all the details |
| `git log --format='%h %G? %GS %s'` | one line for each commit |
| `git merge --verify-signatures BRANCH` | refuse the merge if the last commit is not signed |

`%G?` is a letter, and `%GS` is the signer:

| | |
|---|---|
| `G` | good |
| `N` | no signature |
| `B` | **bad**: the contents do not match the signature |
| `U` | good, but nobody says whose key it is |
| `X`, `Y`, `R`, `E` | (GPG) expired signature, expired key, revoked key, cannot be checked |

There is a trap. `G` says that **somebody in your list** signed. If Luis signs a commit that says "Ana" as its author, the result is also `G`. A program that checks signatures has to compare `%GS` with `%ce`, the committer's email.

## Signed tags

```sh
git tag -s v1.0 -m "Version 1.0"
git verify-tag v1.0
```

For whoever downloads a project, one signed tag is enough: it covers the commit, and so all the history. Lightweight tags cannot be signed, because they are not objects.

## On GitHub

GitHub shows **Verified** if the signature matches a key that the user has registered, as a *Signing key*: it is a list separate from the authentication keys. Rules for protected branches can require signatures. Commits made on the website, such as merges, are signed by GitHub itself.

Rewriting creates new commits: after a rebase, they carry **your** signature, or none. A signature cannot survive a rebase.

## Debugging tips

- **"error: Load key ... No such file"**, or "Couldn't find key in agent?": `user.signingKey` is the public key, and the private one must be next to it, or in the agent.
- **"gpg failed to sign the data"**: run `echo test | gpg --clearsign` to see the real error. Often, GPG cannot ask for the passphrase: `export GPG_TTY=$(tty)`.
- **"gpg.ssh.allowedSignersFile needs to be configured"**: the signature is there, but there is no list to compare it with.
- `git cat-file -p HEAD` shows whether there is a signature. `GIT_TRACE=1 git commit -S` shows the command that Git runs.

## Common pitfalls

- A private key in the repository. Only the `.pub` files are public.
- Trusting a list of signers that comes in the same commit that you are verifying: an attacker who can change the code can change the list. Compare it with one that you already had.
- Believing that the dates in a commit are proof. Whoever makes the commit writes them.
- A key without a passphrase on a laptop.

## Further reading

- *Pro Git*, chapter 7.4, "Signing Your Work"
- `git help log`, "PRETTY FORMATS"; `man ssh-keygen`, "ALLOWED SIGNERS"
- The Git documentation on `gpg.format`, `gpg.ssh.*` in `git help config`
