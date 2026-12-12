# 10 · Exercise: three kinds of text

## Dependencies

- GNU `grep`, `sed`, `gawk`, coreutils, and `jq`: `sudo apt install gawk jq` (Debian/Ubuntu), `sudo dnf install gawk jq` (Fedora), `brew install grep gnu-sed gawk coreutils jq` (macOS)
- `bats`: `sudo apt install bats`, `sudo dnf install bats`, `brew install bats-core`

## Goal

Summarize a log, convert JSON, and change a configuration file. Without loops in Bash that read lines.

## Requirements

1. **`access.sh [LOG]`** summarizes the log of a web server, such as [`starter/access-log.txt`](starter/access-log.txt). Without a file, it reads stdin. The result has to be exactly this:

   ```console
   $ ./access.sh access-log.txt
   Requests: 253, from 7 addresses
   Sent: 6.2 MiB
   Status:
     200 172
     304 41
     401 12
     404 17
     500 11
   Top pages:
     /products        94
     /                56
     /img/logo.png    20
   Busiest hour: 08:00 (65)
   Suspicious:
     198.51.100.66 (7 failed logins)
     203.0.113.7 (3 failed logins)
   ```

   - the size is the sum of the bytes, where `-` is zero;
   - pages are counted without their query (`?page=2`). Only the three most visited appear, in a column of 16 characters;
   - ties are solved in alphabetical order;
   - suspicious are the addresses with three or more failed logins: a `POST` to `/login` with the status 401.

2. **`orders.sh FILE`** converts [`starter/orders.json`](starter/orders.json) into CSV, with `jq`. Only the paid orders, and in the last line, the total rounded to two decimals:

   ```console
   $ ./orders.sh orders.json
   "id","customer","city","units","total"
   1001,"Ana Gómez","Rosario",3,110.99
   1003,"Zoe","Lima",0,0
   1004,"Ana Gómez","Rosario",3,59.97
   "","","","",170.96
   ```

   A missing city is `?`. Quotes and commas in the names must be correct CSV.

3. **`set-option.sh FILE KEY VALUE`** changes a line `KEY = VALUE`:

   - it replaces the first line with that key, with any spaces around it;
   - if there is none, it activates the first one that is commented with `#`;
   - if there is none either, it adds it at the end, although the last line may not have its newline;
   - the key can only have letters, digits, `_`, `.` and `-`. With another, the code is 2. The value can be anything, for example `/usr/bin`, `a&b` or `C:\new`;
   - the rest of the file does not change.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/10-text-processing/solution/text.bats
text.bats
 ✓ access: the summary
 ✓ access: from stdin
 ✓ access: only three pages, and ties in alphabetical order
 ✓ orders
 ✓ orders: quotes, commas, and a city that is missing
 ✓ orders: a file that is not JSON
 ✓ set-option: change, activate and add
 ✓ set-option: an active line is preferred to a comment
 ✓ set-option: characters that are special for sed
 ✓ set-option: a wrong key

10 tests, 0 failures
```

The references are in [`solution/`](solution).

## Questions

1. Write in a single line of `awk`: the average size of the answers with the status 200.
2. In `access.sh`, why does `sort | uniq -c | sort` have two `sort`?
3. What happens in `orders.sh` without `// 0`, and an order with no items?
4. `set-option.sh f a.b 1` on a file with `axb = 0`: what would a careless version do?

## Stretch goals

- Add to `access.sh` a bar of `#` for each hour of the day.
- Write the inverse of `orders.sh`: from CSV to JSON, with `jq -R`.
