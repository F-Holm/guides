#!/usr/bin/env bash
# handler.sh FOLDER: answers one HTTP request, which arrives on stdin, on stdout.
# It knows nothing about the network: server.sh, or socat, connect it.
set -uo pipefail

root=$(realpath -- "${1:?usage: handler.sh FOLDER}") || exit 1

respond() { # respond STATUS TYPE LENGTH: what goes before the body
    printf '%s\r\n' "HTTP/1.0 $1" "Content-Type: $2" "Content-Length: $3" "Connection: close" ""
    echo "${method:--} ${target:--} -> ${1%% *}" >&2
}
error() { # error STATUS
    respond "$1" text/plain $((${#1} + 1))
    [[ $method == HEAD ]] || echo "$1"
    exit 0
}

method="" target=""
IFS=' ' read -r -t 5 method target version || error "408 Request Timeout"
version=${version%$'\r'}
# Read the headers, although they are not used: if we close with data unread, the
# client can receive an error instead of our answer.
for ((n = 0; n < 100; n++)); do
    IFS= read -r -t 5 header || break
    [[ -n ${header%$'\r'} ]] || break
done

[[ $version == HTTP/1.[01] && $target == /* ]] || error "400 Bad Request"
[[ $method == GET || $method == HEAD ]] || error "501 Not Implemented"

path=${target%%\?*} # without ?a=b
# %20 -> \x20 -> a space. First, the real backslashes have to be doubled.
path=${path//\\/\\\\}
printf -v path '%b' "${path//%/\\x}"

# realpath solves the .. and the links. What is left must still be inside the root.
# If not, it "does not exist": a 403 would say that it does.
file=$(realpath -e -- "$root$path" 2> /dev/null) || error "404 Not Found"
[[ $file == "$root" || $file == "$root"/* ]] || error "404 Not Found"
if [[ -d $file ]]; then file=$file/index.html; fi
[[ -f $file && -r $file ]] || error "404 Not Found"

case ${file,,} in
    *.html) type="text/html; charset=utf-8" ;;
    *.txt | *.md) type="text/plain; charset=utf-8" ;;
    *.css) type=text/css ;;
    *.js) type=text/javascript ;;
    *.json) type=application/json ;;
    *.png) type=image/png ;;
    *) type=application/octet-stream ;;
esac
respond "200 OK" "$type" "$(stat -c %s -- "$file")"
[[ $method == HEAD ]] || cat -- "$file"
