# 17 · Testing with bats

## Goals

- Write tests for scripts with bats.
- Replace commands by fakes, so that the tests need neither the network nor a full disk.
- Test failures, and not only successes.
- Know if your tests are good.

## A test

[bats](https://bats-core.readthedocs.io) runs each `@test` as a Bash function, with `set -e`. If a command fails, the test fails:

```sh
#!/usr/bin/env bats

@test "passes" { [ 1 -eq 1 ]; }

@test "fails" {
    run echo hi
    [ "$status" -eq 0 ]
    [ "$output" = bye ]
}

@test "not here" { skip "no network"; }
```

```console
$ bats demo.bats
1..3
ok 1 passes
not ok 2 fails
# (in test file demo.bats, line 8)
#   `[ "$output" = bye ]' failed
ok 3 not here # skip no network
```

### `run`

`run CMD` runs something without stopping if it fails, and saves:

| | |
|---|---|
| `$status` | the exit code |
| `$output` | stdout and stderr together, without the final newlines |
| `${lines[@]}` | `$output` by lines |
| `$stderr`, `${stderr_lines[@]}` | with `run --separate-stderr` |

`run -1 cmd` also requires the code to be 1, and `run ! cmd`, that it fails. These forms need `bats_require_minimum_version 1.5.0`.

`run` works in a subshell: the variables that the command changes are lost. If you expect a success, you can call the script without `run`.

### Before and after

| | |
|---|---|
| `setup`, `teardown` | before and after **each** test. `teardown` also runs if the test failed |
| `setup_file`, `teardown_file` | once for the whole file |
| `$BATS_TEST_TMPDIR` | an empty folder for each test. bats deletes it |
| `$BATS_TEST_DIRNAME` | the folder of the file with the tests |
| `load helpers` | reads `helpers.bash`, with functions for several files |

Each test must be able to run alone, and in any order. `bats -f text` runs only those whose name matches.

### More readable messages

`[ "$output" = bye ]` does not say what `$output` was. Some options:

- `bats --print-output-on-failure` prints the last `$output`;
- `diff <(echo "expected") <(echo "$output")` shows the difference;
- the libraries `bats-support` and `bats-assert` have `assert_output` and `assert_success`.

## Faking commands

A script calls `df`, `curl` and `date`. For the test, you want to decide what they answer. The shell looks for commands in the order of `PATH`, so put a folder with yours first:

```sh
setup() {
    mkdir "$BATS_TEST_TMPDIR/bin"
    PATH=$BATS_TEST_TMPDIR/bin:$PATH
    cat > "$BATS_TEST_TMPDIR/bin/curl" << 'END'
#!/bin/sh
echo "$@" >> "$BATS_TEST_TMPDIR/curl.calls"
exit 7
END
    chmod +x "$BATS_TEST_TMPDIR/bin/curl"
}
```

This fake does two things:

- it **answers** what you need: here, that there is no network;
- it **takes notes**, so that the test can check how it was called.

With `sleep` replaced, a test of retries takes no time. With `date` replaced, you can test what happens tomorrow.

What a fake cannot prove is that the real `curl` accepts your options. Keep some test with the real thing, for example against a local server, as in exercise 15.

### Scripts that can be tested

- Files and URLs come from arguments or variables, with a default value. Nothing is fixed, such as `/var/lib/...`.
- Functions that compute are apart from those that act.
- A script can be loaded without running it, so that its functions can be tested one by one:

  ```sh
  main() { ...; }
  if [[ ${BASH_SOURCE[0]} == "$0" ]]; then main "$@"; fi
  ```

## What to test

For each sentence of the description of the script, at least one test. And around each number, the limits: if it says "90 or more", try 89 and 90.

Think also about: nothing, one and many; spaces and strange characters; the second run; each thing that can fail, and what is left after it.

### Are your tests good?

Put a bug in the script. If no test fails, one is missing. Doing it systematically is called **mutation testing**, and the script `mutate.sh` of the exercise does it.

A test that has never failed proves nothing. See it fail once.

## Debugging tips

- What you print in a test is only shown if it fails. To always see it, write to descriptor 3: `echo "here" >&3`.
- `bats -x` prints each command. `--no-tempdir-cleanup` keeps the temporary folders.
- If bats does not end, a process in the background is still holding descriptor 3. Start it with `3>&-`.

## Common pitfalls

- `[[ ... ]]` or `(( ))` in the middle of a test, with **Bash 3.2** (macOS): they do not stop the test. With Bash 5 they do.
- `! command` never makes a test fail, unless it is the last line, because `set -e` ignores it. Use `run ! command`:

  ```sh
  @test "a trap" {
      ! true          # this "fails", and the test passes
      [[ 1 == 1 ]]
  }
  ```

- `run cmd | grep x`: the pipe belongs to `run`, and not to `cmd`. Use `run bash -c 'cmd | grep x'`.
- `run` without looking at `$status`.
- Testing how the script works inside, and not what it does. Then any change breaks the tests.

## Further reading

- [bats-core.readthedocs.io](https://bats-core.readthedocs.io), "Writing tests" and "Gotchas"
- [github.com/bats-core/bats-assert](https://github.com/bats-core/bats-assert)
