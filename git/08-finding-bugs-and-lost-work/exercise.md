# 08 · Exercise: one bug and three accidents

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)
- A POSIX shell

## Goal

Find a bug among 60 commits without reading them, and recover three things that somebody lost.

## Setup

```console
$ /path/to/guides/git/08-finding-bugs-and-lost-work/starter/setup.sh vat
Created vat.
$ cd vat
$ ./net.sh 1210
1000
$ ./net.sh 200
100
```

`net.sh` computes a price without its 21 % of VAT, in cents. For 1210, 1000 is right. For 200, the result should be 165. In the version `v1.0` it was.

## Requirements

1. Write a test script, outside the repository, and find the first bad commit with `git bisect run`. Some commits in between have a `net.sh` that does not even parse: they are neither good nor bad. Tag the culprit with `culprit`, and finish the bisect.
2. The history is shared. Undo that commit on `main` with another one, and keep the proposed message.
3. Somebody deleted the branch `discounts`, with two commits that were not merged. Restore it, with its name.
4. A `git reset --hard` removed the commit `List the products without VAT` from `main`. Bring it back to `main`.
5. Somebody ran `git add rates.txt`, and then deleted the file without committing. One of its lines contained the word `reduced`. Recover it, and commit it on `main` as `Add the rates`.

## How to check it

```console
$ cd ..
$ /path/to/guides/git/08-finding-bugs-and-lost-work/starter/check.sh vat
ok    the tag culprit is on the first bad commit
ok    no bisect is running
ok    the new commits of main
ok    net.sh works
ok    the branch discounts is back
ok    exempt.txt is back
ok    rates.txt is back
ok    nothing is pending
All correct.
```

[`solution/solve.sh`](solution/solve.sh) has the commands, and [`solution/test-net.sh`](solution/test-net.sh) the test.

## Questions

1. How many commits did the bisect test? How many would be needed for 1000 commits? And for a million?
2. Who wrote the bug, and what does the message say? What could have prevented it?
3. What does `git blame net.sh` say, before and after step 2?
4. Change your test so that it uses `./net.sh 1210`. What happens, and why?
5. Make a fresh clone of the repository, before solving it, and look for the lost commits there. Are they in the clone?

## Stretch goals

- Find the culprit without `bisect`, with `git log -S` or `git log -L`.
- Do the bisect by hand, with `good`, `bad` and `skip`. Give a wrong answer on purpose, and correct it with `bisect log` and `bisect replay`.
- Drop a stash, and recover it from `git fsck`.
