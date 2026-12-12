# archive.bash: everything that knows how a backup is stored:
#
#   DEST/backup-2030-01-31T020000Z.tar.gz.gpg
#   DEST/backup-2030-01-31T020000Z.tar.gz.gpg.sha256
#
# The second one allows checking a copy in another place, without the password.
#
# In the commands that delete, ${DEST:?} ends the script if the variable is empty. So a
# mistake elsewhere can never turn into deleting things in /.
# shellcheck shell=bash

readonly EXTENSION=.tar.gz.gpg
GPG_HOME="" PARTIAL=""

# With an empty folder for gpg, neither the configuration nor the keys of the user matter.
archive_prepare() { GPG_HOME=$(mktemp -d); }

archive_cleanup() { # at the end, whatever happens
    if [[ -n $PARTIAL ]]; then rm -f -- "${PARTIAL:?}"; fi
    if [[ -n $GPG_HOME ]]; then
        gpgconf --homedir "$GPG_HOME" --kill all 2> /dev/null || true
        rm -rf -- "${GPG_HOME:?}"
    fi
}

# What a previous run left halfway, for example because of a power cut. Nobody else can
# be writing it, because we have the lock.
archive_clean() { rm -f -- "${DEST:?}"/backup-*.partial; }

# The password goes by descriptor 3, so that ps does not show it.
crypt() { # crypt OPTION...: from stdin to stdout
    gpg --homedir "$GPG_HOME" --batch --quiet --no-symkey-cache --pinentry-mode loopback \
        --passphrase-fd 3 "$@" 3< "$PASSWORD_FILE"
}

archive_create() { # archive_create NAME
    local file=$1$EXTENSION options=() item codes
    [[ ! -e $DEST/$file ]] || die "$file already exists"
    PARTIAL=$DEST/$file.partial
    (umask 077 && : > "$PARTIAL")
    for item in "${EXCLUDES[@]}"; do options+=(--exclude "$item"); done

    # Without the / at the start, the names are relative to the folder of the restore.
    # shellcheck disable=SC2153      # SOURCES comes from config.bash
    local sources=("${SOURCES[@]#/}")
    set +e
    trap - ERR
    tar --create --gzip --directory / "${options[@]}" -- "${sources[@]}" |
        crypt --symmetric --cipher-algo AES256 --s2k-digest-algo SHA512 --s2k-count 65011712 \
            > "$PARTIAL"
    codes=("${PIPESTATUS[@]}")
    set -e
    trap 'on_error "$LINENO" "$BASH_COMMAND"' ERR
    # tar returns 1 if a file changed while it was reading it. In a computer in use,
    # it is normal. 2 is a real error.
    ((codes[0] <= 1)) || die "tar failed (${codes[0]})"
    ((codes[0] == 0)) || warn "some files changed during the backup"
    ((codes[1] == 0)) || die "gpg failed (${codes[1]})"

    sync -- "$PARTIAL" # on the disk, before it gets its final name
    item=$(sha256sum < "$PARTIAL")
    echo "${item%% *}  $file" > "$DEST/$file.sha256"
    mv -- "$PARTIAL" "$DEST/$file"
    PARTIAL=""
}

archive_verify() { # archive_verify NAME
    (cd -- "$DEST" && sha256sum --status -c -- "$1$EXTENSION.sha256") 2> /dev/null || return 1
    crypt --decrypt < "$DEST/$1$EXTENSION" 2> /dev/null | tar --list --gzip > /dev/null 2>&1
}

archive_extract() { # archive_extract NAME DIR
    crypt --decrypt < "$DEST/$1$EXTENSION" |
        tar --extract --gzip --preserve-permissions --directory "$2"
}

archive_delete() { # archive_delete NAME
    local file=${1:?}$EXTENSION
    rm -f -- "${DEST:?}/${file:?}" "${DEST:?}/${file:?}.sha256"
}

archive_size() { numfmt --to=iec "$(stat -c %s -- "$DEST/$1$EXTENSION")"; }

archive_names() { # from the oldest to the newest: the order of the names is that of the dates
    local file
    for file in "$DEST"/backup-????-??-??T??????Z"$EXTENSION"; do
        [[ -e $file ]] || continue
        file=${file##*/}
        echo "${file%"$EXTENSION"}"
    done
}

archive_find() { # archive_find NAME|latest
    local name
    if [[ $1 == latest ]]; then
        name=$(archive_names | tail -n 1)
        [[ -n $name ]] || die "there are no backups"
    else
        name=${1%"$EXTENSION"}
        [[ $name == backup-* && $name != */* && -e $DEST/$name$EXTENSION ]] || die "there is no backup $1"
    fi
    echo "$name"
}
