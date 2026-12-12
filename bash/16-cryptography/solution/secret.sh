#!/usr/bin/env bash
# secret.sh encrypt FILE   FILE -> FILE.gpg
# secret.sh decrypt FILE   FILE.gpg -> FILE
#
# The password is the first line of the file $SECRET_PASSWORD_FILE. Without it, the
# script asks for it. It never appears in the arguments of a command, where any user
# could see it with ps.
set -euo pipefail

die() {
    echo "secret.sh: $1" >&2
    exit "${2-1}"
}

[[ $# -eq 2 && $1 == @(encrypt|decrypt) ]] || die "usage: secret.sh encrypt|decrypt FILE" 2
action=$1 from=$2
[[ -f $from ]] || die "there is no file $from"
if [[ $action == encrypt ]]; then
    to=$from.gpg
else
    [[ $from == *.gpg ]] || die "the name does not end in .gpg: $from"
    to=${from%.gpg}
fi
[[ ! -e $to ]] || die "$to already exists"

if [[ -n ${SECRET_PASSWORD_FILE-} ]]; then
    IFS= read -r password < "$SECRET_PASSWORD_FILE" || [[ -n ${password-} ]] || die "the password is empty"
else
    IFS= read -r -s -p "Password: " password
    echo >&2
    if [[ $action == encrypt ]]; then
        IFS= read -r -s -p "Again: " again
        echo >&2
        [[ $password == "$again" ]] || die "they are different"
    fi
fi
[[ -n $password ]] || die "the password is empty"

# The result goes first to a temporary file. gpg writes while it decrypts, and only
# at the end does it know if somebody has changed the data.
umask 077
home=$(mktemp -d) # an empty configuration, so that the one of the user does not matter
new=$(mktemp "$to.XXXXXX")
trap 'gpgconf --homedir "$home" --kill all 2> /dev/null || true; rm -rf "$home" "$new"' EXIT

options=(--homedir "$home" --batch --yes --quiet --no-symkey-cache
    --pinentry-mode loopback --passphrase-fd 3 --output "$new")
if [[ $action == encrypt ]]; then
    # The s2k options make each attempt to guess the password as slow as possible.
    options+=(--cipher-algo AES256 --s2k-digest-algo SHA512 --s2k-count 65011712 --symmetric)
else
    options+=(--decrypt)
fi
# printf is a builtin: it does not appear in ps either.
gpg "${options[@]}" -- "$from" 3< <(printf '%s\n' "$password") 2> "$home/errors" ||
    die "wrong password, or a damaged file"
mv -- "$new" "$to"
