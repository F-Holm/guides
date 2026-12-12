# config.bash: reads the configuration. `source` would be shorter, but it would run
# whatever the file contains, and would accept a name with a mistake in silence.
# shellcheck shell=bash

config_load() { # config_load FILE: leaves the values in global variables
    local file=$1 line key value number=0
    SOURCES=() EXCLUDES=()
    DEST="" PASSWORD_FILE="" KEEP_DAILY=7 KEEP_WEEKLY=4 KEEP_MONTHLY=12

    [[ -f $file && -r $file ]] || die "cannot read the configuration: $file" 2
    while IFS= read -r line || [[ -n $line ]]; do
        ((number += 1))
        [[ ! $line =~ ^[[:space:]]*(#|$) ]] || continue
        [[ $line =~ ^[[:space:]]*([a-z_]+)[[:space:]]*=[[:space:]]*(.*[^[:space:]])[[:space:]]*$ ]] ||
            die "$file:$number: this is not NAME = VALUE: $line" 2
        key=${BASH_REMATCH[1]} value=${BASH_REMATCH[2]}
        # ~/ is the only expansion.
        # shellcheck disable=SC2088      # the ~ is text
        if [[ $value == '~/'* ]]; then value=$HOME/${value:2}; fi
        case $key in
            source) SOURCES+=("$value") ;;
            exclude) EXCLUDES+=("$value") ;;
            dest) DEST=$value ;;
            password_file) PASSWORD_FILE=$value ;;
            keep_daily | keep_weekly | keep_monthly)
                [[ $value =~ ^[0-9]{1,4}$ ]] || die "$file:$number: not a number: $value" 2
                printf -v "${key^^}" '%d' "$((10#$value))"
                ;;
            *) die "$file:$number: unknown name: $key" 2 ;;
        esac
    done < "$file"
    config_check "$file"
}

config_check() { # config_check FILE
    local source
    ((${#SOURCES[@]} > 0)) || die "$1: source is missing" 2
    [[ -n $DEST ]] || die "$1: dest is missing" 2
    [[ -n $PASSWORD_FILE ]] || die "$1: password_file is missing" 2
    ((KEEP_DAILY + KEEP_WEEKLY + KEEP_MONTHLY > 0)) || die "$1: it would keep nothing" 2

    # The destination is not created: if it is a disk that is not mounted, the backup
    # would be on the main disk, and nobody would notice.
    [[ -d $DEST && -w $DEST ]] || die "dest is not a folder that can be written: $DEST" 2
    DEST=$(realpath -- "$DEST")
    for source in "${SOURCES[@]}"; do
        [[ $source == /* ]] || die "source must be an absolute path: $source" 2
        [[ -e $source ]] || die "source does not exist: $source" 2
        [[ $DEST/ != "$(realpath -- "$source")"/* ]] || die "dest is inside source: $source" 2
    done

    [[ -s $PASSWORD_FILE && -r $PASSWORD_FILE ]] || die "cannot read password_file: $PASSWORD_FILE" 2
    # The last two digits of the permissions: the group, and the others.
    [[ $(stat -L -c %a -- "$PASSWORD_FILE") =~ 00$ ]] ||
        die "others can read the password. Run: chmod 600 $PASSWORD_FILE" 2
}
