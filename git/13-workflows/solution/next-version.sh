#!/usr/bin/env bash
# next-version.sh: the next semantic version, according to the commits since the last tag.
set -euo pipefail

last=$(git describe --tags --abbrev=0 --match 'v[0-9]*' 2> /dev/null) || last=""
range=HEAD
[ -z "$last" ] || range="$last..HEAD"

bump=none
while IFS= read -r -d '' message; do
    subject=${message%%$'\n'*}
    if [[ $subject =~ ^[a-z]+(\([^\)]*\))?!: ]] || [[ $message =~ (^|$'\n')BREAKING[\ -]CHANGE:\  ]]; then
        bump=major
        break
    elif [[ $subject =~ ^feat(\([^\)]*\))?: ]]; then
        bump=minor
    elif [[ $subject =~ ^(fix|perf)(\([^\)]*\))?: ]] && [ "$bump" = none ]; then
        bump="patch"
    fi
done < <(git log -z --format=%B "$range")

if [ "$bump" = none ]; then
    echo "next-version: nothing to release since ${last:-the beginning}" >&2
    exit 1
fi
[ -n "$last" ] || { echo v0.1.0; exit; }

IFS=. read -r major minor patch <<< "${last#v}"
case $bump in
    major) echo "v$((major + 1)).0.0" ;;
    minor) echo "v$major.$((minor + 1)).0" ;;
    patch) echo "v$major.$minor.$((patch + 1))" ;;
esac
