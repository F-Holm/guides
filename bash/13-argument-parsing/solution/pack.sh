#!/usr/bin/env bash
# pack.sh: creates a compressed archive. Its options are parsed by hand, because
# getopts does not know the long ones.
set -euo pipefail

usage() {
    cat << END
usage: pack.sh [OPTION]... FILE...
Creates a .tar.gz with the files.

  -o, --output FILE     the archive (default: archive.tar.gz)
  -l, --level N         compression, from 1 to 9 (default: 6)
  -x, --exclude PATTERN leave out what matches; it can be repeated
  -n, --dry-run         print the command, and do not run it
  -v, --verbose         say what it does; twice, more
  -h, --help            this help
END
}

# Wrong use: a short message, on stderr, and the code 2.
wrong() {
    echo "pack.sh: $1" >&2
    echo "Try 'pack.sh --help'." >&2
    exit 2
}

output=archive.tar.gz level=6 dry_run=no verbose=0
excludes=() files=()

while (($# > 0)); do
    # First, the three ways of writing an option become one: separate words.
    case $1 in
        --*=*) # --output=x becomes --output x
            # shellcheck disable=SC2295      # the = is not a pattern
            set -- "${1%%=*}" "${1#*=}" "${@:2}"
            has_value=yes
            ;;
        -[olx]?*) # -ox becomes -o x
            set -- "${1:0:2}" "${1:2}" "${@:2}"
            has_value=yes
            ;;
        -[nvh][!-]*) # -vn becomes -v -n
            set -- "${1:0:2}" "-${1:2}" "${@:2}"
            has_value=no
            ;;
        *) has_value=no ;;
    esac

    case $1 in
        -o | --output | -l | --level | -x | --exclude)
            (($# >= 2)) || wrong "$1 needs a value"
            case $1 in
                -o | --output) output=$2 ;;
                -l | --level) level=$2 ;;
                -x | --exclude) excludes+=("$2") ;;
            esac
            shift 2
            ;;
        -n | --dry-run | -v | --verbose | -h | --help)
            [[ $1 != --* || $has_value == no ]] || wrong "$1 does not take a value"
            case $1 in
                -n | --dry-run) dry_run=yes ;;
                -v | --verbose) ((verbose += 1)) ;;
                -h | --help)
                    usage
                    exit 0
                    ;;
            esac
            shift
            ;;
        --) # the rest are files, although they start with a dash
            shift
            files+=("$@")
            break
            ;;
        -?*) wrong "unknown option: $1" ;;
        *) # a file, or a lonely -. Options are also accepted after it
            files+=("$1")
            shift
            ;;
    esac
done

[[ $level =~ ^[1-9]$ ]] || wrong "the level must be from 1 to 9: $level"
[[ -n $output ]] || wrong "the name of the archive is empty"
((${#files[@]} > 0)) || wrong "there are no files"

command=(tar --create --file "$output" --use-compress-program "gzip -$level")
for pattern in "${excludes[@]}"; do
    command+=(--exclude "$pattern")
done
((verbose < 2)) || command+=(--verbose)
command+=(-- "${files[@]}")

if [[ $dry_run == yes ]]; then
    echo "${command[*]@Q}"
    exit 0
fi
((verbose == 0)) || echo "pack.sh: ${#files[@]} arguments -> $output" >&2
"${command[@]}"
