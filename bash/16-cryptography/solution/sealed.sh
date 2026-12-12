#!/usr/bin/env bash
# sealed.sh: shows that nobody has touched a folder since its author signed it.
#
#   sealed.sh sign KEY FOLDER                 with a private key of ssh
#   sealed.sh verify ALLOWED SIGNER FOLDER    with the public keys that we trust
#
# The folder gets two files: SHA256SUMS, with the hash of each file, and
# SHA256SUMS.sig, the signature of the first one.
set -euo pipefail

namespace=sealed-folder # a signature made for this is not valid for anything else

# The hash of each file of the current folder, sorted by name. What the list cannot
# describe is not accepted: names with a newline, and links, which can point outside.
hashes() {
    if [[ -n $(find . -name $'*\n*' -print -quit) ]]; then
        echo "sealed.sh: there are names with newlines" >&2
        return 1
    fi
    if [[ -n $(find . ! -type f ! -type d -print -quit) ]]; then
        echo "sealed.sh: there are links or special files" >&2
        return 1
    fi
    find . -type f ! -path ./SHA256SUMS ! -path ./SHA256SUMS.sig -print0 |
        LC_ALL=C sort -z | xargs -0 -r sha256sum --
}

case ${1-}:$# in
    sign:3)
        key=$(realpath -- "$2")
        cd -- "$3"
        sums=$(hashes)
        printf '%s\n' "$sums" > SHA256SUMS
        rm -f SHA256SUMS.sig # ssh-keygen would ask before overwriting it
        ssh-keygen -q -Y sign -f "$key" -n "$namespace" SHA256SUMS
        ;;
    verify:4)
        allowed=$(realpath -- "$2") signer=$3
        cd -- "$4"
        # First the signature: until then, SHA256SUMS is only what somebody says.
        if ! ssh-keygen -q -Y verify -f "$allowed" -I "$signer" -n "$namespace" \
            -s SHA256SUMS.sig < SHA256SUMS > /dev/null; then
            echo "sealed.sh: the signature is not valid" >&2
            exit 1
        fi
        # `sha256sum -c` does not see the files that somebody has added. Comparing the
        # complete list does.
        sums=$(hashes)
        if ! changes=$(diff <(printf '%s\n' "$sums") SHA256SUMS); then
            echo "sealed.sh: these files have changed:" >&2
            # Each line is: < or >, the hash, two spaces, and the name.
            sed -nE 's/^[<>] \\?[0-9a-f]{64}  /  /p' <<< "$changes" | LC_ALL=C sort -u >&2
            exit 1
        fi
        echo "sealed.sh: signed by $signer, without changes"
        ;;
    *)
        echo "usage: sealed.sh sign KEY FOLDER | sealed.sh verify ALLOWED SIGNER FOLDER" >&2
        exit 2
        ;;
esac
