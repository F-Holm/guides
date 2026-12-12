# 12 · Exercise: who wrote this?

## Dependencies

- `git` ≥ 2.40 and OpenSSH ≥ 8.8: `sudo apt install git openssh-client` (Debian/Ubuntu), `sudo dnf install git openssh-clients` (Fedora), `brew install git openssh` (macOS)

## Goal

You are Marta, and you have to sign the release of a program. Before that, find which commits were not made by the person that they claim.

## Setup

```console
$ /path/to/guides/git/12-signed-commits/starter/setup.sh release
Created release.
$ cd release
$ git log --format='%an  %cs  %s'
Ana  2026-07-20  Prepare the release
Luis  2026-07-15  Send a copy of everything to a server
Ana  2026-05-20  Change the price
Ana  2026-05-01  Add a donation button
Ana  2026-04-05  Write the manual
Luis  2026-04-02  Fix a small thing
Luis  2026-03-10  Write the program
Ana  2026-03-01  Add the keys of the team
$ ls team
ana.pub  luis.pub
```

The two keys are authentic: assume that you have checked their fingerprints with Ana and Luis, by phone. On 1 June, Luis's laptop was stolen, with his key.

## Requirements

1. Create an SSH key for this exercise, **outside** the repository. Configure the repository (not your global configuration) so that all your commits and tags are signed with it.
2. Write `team/allowed_signers`, with `ana@example.com`, `luis@example.com` and `marta@example.com`, and make Git use it. Luis's key is only valid for signatures before 1 June 2026.
3. Write `audit.sh RANGE`, in the top folder. It prints a line for each suspicious commit, which starts with its abbreviated hash and explains the reason. The exit code is 1 if there is any, and 0 if there is none. A commit is **not** suspicious only if its signature is good, and it was made by the person who appears as the committer.
4. Commit both files with your signature, and create a signed tag `v1.0`.

## How to check it

```console
$ ./audit.sh main
9342673  Send a copy of everything to a server: signed with a key that is not valid for anybody
832178f  Change the price: says ana@example.com, but is signed by luis@example.com
d160c21  Add a donation button: signed with a key that is not valid for anybody
5891ade  Fix a small thing: not signed
$ cd ..
$ /path/to/guides/git/12-signed-commits/starter/check.sh release
# your key
ok    the format of the signatures is ssh
ok    there is a signing key
ok    commits and tags are signed by default
ok    no private key is in the repository
# the team
ok    the allowed signers
ok    the file is committed
ok    Luis's signature in March is good
ok    Luis's signature in July is not
# audit.sh
ok    the suspicious commits
ok    the exit code, with suspicious commits
ok    the exit code, without them
# the release
ok    v1.0 is a signed tag
ok    v1.0 is main
ok    nothing is pending
All correct.
```

The solution is in [`solution/`](solution): [`audit.sh`](solution/audit.sh), and [`solve.sh`](solution/solve.sh) with the configuration.

## Questions

1. For each of the four commits: what happened? Which ones would `git verify-commit` have accepted?
2. The thief of Luis's key knows this exercise. What could they do so that your audit accepts their commit? What would prevent it?
3. `audit.sh` and `allowed_signers` are in the repository that they protect. Why is that a weakness? Where should a CI server read them from?
4. Amend the last commit without signing (`--no-gpg-sign`). What happens to the tag?
5. You rebase a branch with Ana's commits. Who signs them now, and what does `audit.sh` say?

## Stretch goals

- Repeat part 1 with GPG. What changes in `%GS`, and how should `audit.sh` be adapted?
- Write a `pre-receive` hook for a bare repository which refuses pushes with suspicious commits.
- Sign a normal file with `ssh-keygen -Y sign -n file`, and verify it. Does it accept the key with `namespaces="git"`?
