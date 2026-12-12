#!/usr/bin/env bash
# describe.sh PATH...: says what each path is.

status=0
for path in "$@"; do
    # Links first: all the other tests follow them, and describe the target.
    if [[ -L $path && ! -e $path ]]; then
        what="broken link to $(readlink -- "$path")"
    elif [[ -L $path ]]; then
        what="link to $(readlink -- "$path")"
    elif [[ ! -e $path ]]; then
        what="does not exist"
        status=1
    elif [[ -d $path ]]; then
        if [[ -z $(ls -A -- "$path") ]]; then
            what="empty folder"
        else
            what="folder"
        fi
    elif [[ -f $path ]]; then
        case $path in
            *.jpg | *.jpeg | *.png) what="picture" ;;
            *.tar | *.tar.* | *.tgz | *.zip) what="archive" ;;
            *.sh) what="script" ;;
            *) what="file" ;;
        esac
        [[ -s $path ]] || what+=", empty"
        [[ -x $path ]] && what+=", executable"
    else
        what="something special" # a device, a socket, a pipe
    fi
    echo "$path: $what"
done
exit "$status"
