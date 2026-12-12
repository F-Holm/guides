#!/usr/bin/env bash
# greet.sh [-s] NAME...: a small program that uses the library.

# Next to this file, and not in the current folder.
# shellcheck source=lib.bash
source "${BASH_SOURCE[0]%/*}/lib.bash" || exit 1

usage() {
    echo "usage: greet.sh [-s] NAME..."
}

greeting() { # greeting NAME
    local name
    name=$(trim "$1")
    [[ -n $name ]] || return 1
    echo "Hello, $name"
}

main() {
    local shout=no name text
    if contains "${1-}" -h --help; then
        usage
        return 0
    fi
    if [[ ${1-} == -s ]]; then
        shout=yes
        shift
    fi
    (($# > 0)) || die "$(usage)"

    log debug "$# names, shout=$shout"
    for name in "$@"; do
        text=$(greeting "$name") || die "an empty name"
        if [[ $shout == yes ]]; then
            text="${text^^}!"
        fi
        echo "$text"
    done
}

# Only when it is executed. With `source greet.sh`, a test can call the functions.
if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    main "$@"
fi
