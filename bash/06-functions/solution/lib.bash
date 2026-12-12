# lib.bash: functions for other scripts. Use it with `source lib.bash`.
# shellcheck shell=bash
#
# A library only defines things: it does not change options, or print anything.

# Already loaded? A library can be loaded by the script and by other libraries.
[[ -n ${_LIB_LOADED-} ]] && return
_LIB_LOADED=1

# log LEVEL TEXT...: to stderr, with the time. LOG_LEVEL (debug, info, error) is
# the least important level that is shown. The default is info.
log() {
    local level=$1 wanted=${LOG_LEVEL:-info}
    shift
    (($(_level "$level") >= $(_level "$wanted"))) || return 0
    printf '%(%H:%M:%S)T %-5s %s\n' -1 "${level^^}" "$*" >&2
}
_level() {
    case $1 in
        debug) echo 0 ;;
        info) echo 1 ;;
        *) echo 2 ;;
    esac
}

# die TEXT...: reports an error, and ends the script.
die() {
    log error "$@"
    exit 1
}

# require COMMAND...: ends the script if some command is not installed.
require() {
    local command missing=()
    for command in "$@"; do
        type -P "$command" > /dev/null || missing+=("$command")
    done
    ((${#missing[@]} == 0)) || die "not installed: ${missing[*]}"
}

# trim TEXT: prints it without the spaces at both ends.
trim() {
    local text=$1
    # ${text%%[![:space:]]*} is the text until the first character that is not a
    # space, that is, the spaces at the start. Remove them, and the same at the end.
    text=${text#"${text%%[![:space:]]*}"}
    text=${text%"${text##*[![:space:]]}"}
    printf '%s\n' "$text"
}

# join SEPARATOR TEXT...: prints the texts, with the separator in between.
join() {
    (($# > 1)) || return 0
    local separator=$1 first=$2
    shift 2
    printf '%s' "$first" "${@/#/$separator}" # puts the separator before each one
    printf '\n'
}

# contains TEXT OPTION...: succeeds if the text is one of the options.
contains() {
    local wanted=$1 option
    shift
    for option in "$@"; do
        [[ $option == "$wanted" ]] && return 0
    done
    return 1
}

# split_path PATH DIR_VAR NAME_VAR: stores the two parts in the variables with
# those names.
split_path() {
    local -n _dir=$2 _name=$3 # references: to assign _dir is to assign $2
    _name=${1##*/}
    case $1 in
        */*) _dir=${1%/*} _dir=${_dir:-/} ;;
        *) _dir=. ;;
    esac
}
