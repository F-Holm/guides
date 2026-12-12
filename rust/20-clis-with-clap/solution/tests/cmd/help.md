# Help

```console
$ jl --help
Query JSON Lines files

Each line of the input is a JSON object. Lines that are not valid are reported and skipped, unless
--strict is given.

Usage: jl [OPTIONS] <COMMAND>

Commands:
  grep         Print the lines that match every filter [alias: g]
  count        Count lines, grouped by the value of a field
  completions  Print a shell's completion script
  help         Print this message or the help of the given subcommand(s)

Options:
      --color <WHEN>
          When to use colors

          Possible values:
          - auto:   Only if the output is a terminal
          - always
          - never
          
          [env: JL_COLOR=]
          [default: auto]

      --strict
          Stop at the first invalid line

  -q, --quiet
          Do not report invalid lines

  -h, --help
          Print help (see a summary with '-h')

  -V, --version
          Print version

Exit codes:
  0  at least one line matched
  1  no line matched
  2  an error

$ jl grep --help
Print the lines that match every filter

Usage: jl grep [OPTIONS] [FILE]...

Arguments:
  [FILE]...
          Files to read; none, or -, is standard input

Options:
      --color <WHEN>
          When to use colors

          Possible values:
          - auto:   Only if the output is a terminal
          - always
          - never
          
          [env: JL_COLOR=]
          [default: auto]

  -w, --where <FILTER>
          Keep lines where a field has a value: KEY=VALUE, or with !=, <, <=, >, >=
          
          Repeat it to require several conditions. Use dots for nested fields, as in user.name=ana.

  -f, --fields <FIELD>
          Print only these fields, separated by commas

      --strict
          Stop at the first invalid line

  -o, --output <OUTPUT>
          How to print each line

          Possible values:
          - json:   JSON, one object per line
          - logfmt: key=value pairs
          - tsv:    Only the values, separated by tabs
          
          [default: json]

  -q, --quiet
          Do not report invalid lines

  -n, --limit <N>
          Stop after this many matches

  -h, --help
          Print help (see a summary with '-h')

  -V, --version
          Print version

```
