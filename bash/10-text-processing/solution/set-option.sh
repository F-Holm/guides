#!/usr/bin/env bash
# set-option.sh FILE KEY VALUE: changes "KEY = VALUE" in a configuration file.
# If the only line with the key is a comment, it activates it. If there is none, it
# adds one at the end.
set -euo pipefail

if (($# != 3)) || [[ ! $2 =~ ^[A-Za-z0-9_.-]+$ ]]; then
    echo "usage: set-option.sh FILE KEY VALUE" >&2
    exit 2
fi
file=$1 key=$2 value=$3

# In a regular expression, the dots of the key mean "any character". In the
# replacement of sed, & \ and the separator (here, |) are special too.
key_re=${key//./\\.}
# shellcheck disable=SC2001      # Bash's own // has other rules for & and \
value_safe=$(sed 's/[&\|]/\\&/g' <<< "$value")
active="^[[:space:]]*${key_re}[[:space:]]*="
comment="^[[:space:]]*#[[:space:]]*${key_re}[[:space:]]*="

for line in "$active" "$comment"; do
    if grep -qE "$line" "$file"; then
        # 0,/re/ is "until the first line that matches" (GNU sed). With another
        # separator, it is written 0,\|re| . An empty expression repeats the last one.
        sed -i -E "0,\\|$line.*| s||$key = $value_safe|" "$file"
        exit
    fi
done

# The last line may not end with a newline. $( ) removes it, if there is one.
if [[ -n $(tail -c 1 "$file") ]]; then
    echo >> "$file"
fi
printf '%s = %s\n' "$key" "$value" >> "$file"
