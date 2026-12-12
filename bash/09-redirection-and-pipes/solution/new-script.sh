#!/usr/bin/env bash
# new-script.sh NAME DESCRIPTION: creates a script from a template.
set -o noclobber # > refuses to overwrite a file that exists

if (($# != 2)); then
    echo "usage: new-script.sh NAME DESCRIPTION" >&2
    exit 2
fi

# Without quotes in END, variables are replaced, and what belongs to the new
# script needs a backslash. With 'END', nothing is.
{
    cat << END
#!/usr/bin/env bash
# $1: $2
# Created by ${USER:-somebody} on $(date +%F)
END
    cat << 'END'
set -euo pipefail

main() {
    echo "$0: $# arguments"
}
main "$@"
END
} > "$1" || exit 1
chmod +x "$1"
