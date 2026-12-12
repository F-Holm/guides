# common.bash: messages, errors and the lock.
# shellcheck shell=bash

QUIET=no

# Everything goes to stderr. stdout is for the data: list, and prune -n.
log() { [[ $QUIET == yes ]] || echo "$(date +%T) $*" >&2; }
warn() { echo "backup.sh: $*" >&2; }
die() {
    warn "$1"
    exit "${2-1}"
}
wrong_use() {
    warn "$1"
    echo "Try 'backup.sh --help'." >&2
    exit 2
}

# For what nobody foresaw. The expected errors use die.
on_error() {
    local code=$?
    # In a subshell, the failure reaches the main shell afterwards. Report it once.
    ((BASH_SUBSHELL > 0)) || warn "unexpected failure ($code) in line $1: $2"
}

# The lock is released when the process ends, however it ends.
lock() {
    exec 9>> "$DEST/.lock"
    flock -n 9 || die "another backup is running in $DEST" 3
}
