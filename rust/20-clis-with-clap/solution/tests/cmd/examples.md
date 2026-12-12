# Examples

These commands are tests: `tests/cli.rs` runs them.

Errors, as key=value pairs:

```console
$ jl -q grep -w level=error -f time,msg,status,user.name -o logfmt tests/data/app.jsonl
time=10:00:04 msg=request status=500 user.name=bob

```

Slow requests, and only some fields:

```console
$ jl -q grep --where msg=request --where 'ms>10' --fields time,status,user.name tests/data/app.jsonl
{"time":"10:00:02","status":200,"user.name":"ana"}
{"time":"10:00:04","status":500,"user.name":"bob"}

```

Counting:

```console
$ jl count --by level tests/data/app.jsonl
jl: tests/data/app.jsonl:5: expected value at line 1 column 1 (skipped)
      3  info
      1  error
      1  warn

$ jl -q count -b user.name -w msg=request --top 1 tests/data/app.jsonl
      2  ana

```

Mistakes:

```console
$ jl grep -w level tests/data/app.jsonl
? 2
error: invalid value 'level' for '--where <FILTER>': expected KEY=VALUE, or one of != < <= > >=

For more information, try '--help'.

$ jl gerp
? 2
error: unrecognized subcommand 'gerp'

  tip: some similar subcommands exist: 'g', 'grep'

Usage: jl [OPTIONS] <COMMAND>

For more information, try '--help'.

$ jl -q --strict grep
? 2
error: the argument '--quiet' cannot be used with '--strict'

Usage: jl --quiet <COMMAND>

For more information, try '--help'.

$ jl grep -o xml
? 2
error: invalid value 'xml' for '--output <OUTPUT>'
  [possible values: json, logfmt, tsv]

For more information, try '--help'.

```
