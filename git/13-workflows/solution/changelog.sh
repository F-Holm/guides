#!/usr/bin/env bash
# changelog.sh RANGE: the changes that matter to the users, in Markdown.
set -euo pipefail
range=${1:?usage: changelog.sh RANGE}

section() { # section TITLE REGEX: the commits whose subject matches
    local lines
    # "type(scope)!: text" becomes "- **scope:** text"
    lines=$(git log --reverse --no-merges --format='%s (%h)' "$range" |
        sed -nE -e "/$2/!d" \
            -e 's/^[a-z]+\(([^)]*)\)!?: /- **\1:** /p' -e t \
            -e 's/^[a-z]+!?: /- /p')
    [ -z "$lines" ] || printf '## %s\n\n%s\n\n' "$1" "$lines"
}
section "Breaking changes" '^[a-z]+(\([^)]*\))?!:'
section "Features" '^feat(\([^)]*\))?:'
section "Fixes" '^(fix|perf)(\([^)]*\))?:'
