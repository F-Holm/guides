#!/usr/bin/env bash
# audit.sh RANGE: lists the commits that are not signed by the person who committed them.
#
# A good signature (G) is not enough: it only says that SOMEBODY of the team
# signed. The signer must also be the one that the commit claims.
set -euo pipefail

git log --format='%h%x09%G?%x09%GS%x09%ce%x09%s' "${1:?usage: audit.sh RANGE}" |
    awk -F '\t' '
        $2 == "G" && $3 == $4 { next }
        {
            if      ($2 == "N") reason = "not signed"
            else if ($2 == "G") reason = "says " $4 ", but is signed by " $3
            else if ($2 == "B") reason = "BAD signature: the commit was modified"
            else                reason = "signed with a key that is not valid for anybody"
            print $1 "  " $5 ": " reason
            found = 1
        }
        END { exit found }'
