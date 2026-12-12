#!/usr/bin/env bash
# cert-days.sh [-w DAYS] FILE|HOST:PORT...: the days that each certificate has left.
# The code is 1 if one has fewer than DAYS (30 by default), or cannot be read.
set -uo pipefail

limit=30
if [[ ${1-} == -w ]]; then
    limit=${2-}
    shift 2 || true
fi
if (($# == 0)) || [[ ! $limit =~ ^[0-9]+$ ]]; then
    echo "usage: cert-days.sh [-w DAYS] FILE|HOST:PORT..." >&2
    exit 2
fi

certificate() { # certificate FILE|HOST:PORT: in PEM
    if [[ -f $1 ]]; then
        cat -- "$1"
    elif [[ $1 =~ ^[A-Za-z0-9.-]+:[0-9]+$ ]]; then
        # -servername, because a server can have one for each name.
        timeout 10 openssl s_client -connect "$1" -servername "${1%:*}" < /dev/null 2> /dev/null
    else
        return 1
    fi
}

now=$(date +%s) code=0
for target; do
    if ! end=$(certificate "$target" | openssl x509 -noout -enddate 2> /dev/null); then
        printf '%6s  %s\n' "?" "$target"
        code=1
        continue
    fi
    # notAfter=Jan 11 05:51:34 2027 GMT
    seconds=$(($(date -d "${end#notAfter=}" +%s) - now))
    # Towards minus infinity: one that expired an hour ago has -1 days, and not 0.
    days=$(((seconds - (seconds < 0 ? 86399 : 0)) / 86400))
    printf '%6d  %s\n' "$days" "$target"
    ((days >= limit)) || code=1
done
exit "$code"
