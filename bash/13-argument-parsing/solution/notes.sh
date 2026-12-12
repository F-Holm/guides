#!/usr/bin/env bash
# notes.sh: a program with subcommands. Each one parses its own options, with getopts.
set -euo pipefail

file=${NOTES_FILE:-$HOME/.notes}

usage() {
    cat << END
usage: notes.sh COMMAND

  add [-t TAG] TEXT...      add a note
  list [-t TAG] [-n N] [-r] the notes; only N, the newest first
  rm NUMBER                 delete a note

The notes are in \$NOTES_FILE, or in ~/.notes
END
}
wrong() {
    echo "notes.sh: $1" >&2
    usage >&2
    exit 2
}

# The : at the start of the options turns off getopts' own messages. Then, the
# letter : means "its value is missing", ? "unknown", and OPTARG says which one.
bad_option() {
    case $1 in
        :) wrong "-$OPTARG needs a value" ;;
        *) wrong "unknown option: -$OPTARG" ;;
    esac
}

cmd_add() {
    local OPTIND option tag=-
    while getopts :t: option; do
        case $option in
            t) tag=$OPTARG ;;
            *) bad_option "$option" ;;
        esac
    done
    shift $((OPTIND - 1)) # what getopts has already used
    (($# > 0)) || wrong "add: the text is missing"
    [[ $tag =~ ^[A-Za-z0-9_-]+$ ]] || wrong "add: wrong tag: $tag"
    local text="$*"
    printf '%s\t%s\n' "$tag" "${text//$'\n'/ }" >> "$file"
}

cmd_list() {
    local OPTIND option tag="" limit=0 reverse=no
    while getopts :t:n:r option; do
        case $option in
            t) tag=$OPTARG ;;
            n) limit=$OPTARG ;;
            r) reverse=yes ;;
            *) bad_option "$option" ;;
        esac
    done
    shift $((OPTIND - 1))
    (($# == 0)) || wrong "list: too many arguments"
    [[ $limit =~ ^[0-9]+$ ]] || wrong "list: wrong number: $limit"
    [[ -e $file ]] || return 0

    local order=cat
    [[ $reverse == no ]] || order=tac
    awk -F '\t' -v tag="$tag" 'tag == "" || $1 == tag {
        printf "%3d %s%s\n", NR, $2, ($1 == "-" ? "" : " [" $1 "]")
    }' "$file" | "$order" | if ((limit > 0)); then sed -n "1,${limit}p"; else cat; fi
}

cmd_rm() {
    [[ $# -eq 1 && $1 =~ ^[1-9][0-9]*$ ]] || wrong "rm: the number is missing"
    local total=0
    [[ ! -e $file ]] || total=$(wc -l < "$file")
    if (($1 > total)); then
        echo "notes.sh: there is no note $1" >&2
        exit 1
    fi
    sed -i "${1}d" "$file"
}

command=${1-}
shift || true
case $command in
    add | list | rm) "cmd_$command" "$@" ;;
    -h | --help | help) usage ;;
    "") wrong "the command is missing" ;;
    *) wrong "unknown command: $command" ;;
esac
