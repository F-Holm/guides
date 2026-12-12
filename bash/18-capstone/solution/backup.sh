#!/usr/bin/env bash
# backup.sh: encrypted backups, with rotation. `backup.sh --help` explains its use.
set -Eeuo pipefail

here=$(dirname -- "$(realpath -- "${BASH_SOURCE[0]}")")
source "$here/lib/common.bash"
source "$here/lib/config.bash"
source "$here/lib/archive.bash"
source "$here/lib/rotation.bash"

usage() {
    cat << END
usage: backup.sh [-c FILE] [-n] [-q] COMMAND

  run               create a backup, check it, and delete the old ones
  list              the backups, from the oldest to the newest
  verify [NAME]     check one, or all: that it is complete, and that it decrypts
  restore NAME DIR  extract one in a new folder. NAME can be "latest"
  prune             only delete the old ones

  -c, --config FILE  default: ~/.config/backup.conf
  -n, --dry-run      for prune: say what would be deleted
  -q, --quiet        only warnings and errors
  -h, --help         this help

Exit codes: 0 all right, 1 failure, 2 wrong use or configuration, 3 another backup is
running.
END
}

cmd_run() {
    (($# == 0)) || wrong_use "run: too many arguments"
    local name
    lock
    archive_clean

    name=backup-$(date -u +%Y-%m-%dT%H%M%SZ)
    log "creating $name"
    archive_create "$name"
    # Before deleting anything, the new one has to be good.
    archive_verify "$name" || die "the new backup is not valid: $name"
    log "ready: $name ($(archive_size "$name"))"
    prune
}

cmd_list() {
    (($# == 0)) || wrong_use "list: too many arguments"
    local name
    while read -r name; do
        printf '%s  %8s\n' "$name" "$(archive_size "$name")"
    done < <(archive_names)
}

cmd_verify() {
    (($# <= 1)) || wrong_use "verify: too many arguments"
    local name code=0 names
    if (($# == 1)); then
        names=$(archive_find "$1")
    else
        names=$(archive_names)
    fi
    [[ -n $names ]] || die "there are no backups"
    while read -r name; do
        if archive_verify "$name"; then
            log "ok: $name"
        else
            warn "DAMAGED: $name"
            code=1
        fi
    done <<< "$names"
    exit "$code"
}

cmd_restore() {
    (($# == 2)) || wrong_use "restore: NAME and DIR are needed"
    local name
    name=$(archive_find "$1")
    # Never on top of something: restoring must not be able to lose data.
    if [[ -e $2 ]] && [[ ! -d $2 || -n $(ls -A -- "$2") ]]; then
        die "$2 exists, and is not an empty folder"
    fi
    archive_verify "$name" || die "$name is damaged"
    mkdir -p -- "$2"
    archive_extract "$name" "$2"
    log "restored $name in $2"
}

cmd_prune() {
    (($# == 0)) || wrong_use "prune: too many arguments"
    lock
    prune
}

prune() {
    local name old
    old=$(archive_names | rotation_expired "$KEEP_DAILY" "$KEEP_WEEKLY" "$KEEP_MONTHLY")
    [[ -n $old ]] || return 0
    while read -r name; do
        if [[ $dry_run == yes ]]; then
            echo "would delete $name"
        else
            archive_delete "$name"
            log "deleted $name"
        fi
    done <<< "$old"
}

config=${XDG_CONFIG_HOME:-$HOME/.config}/backup.conf dry_run=no
while (($# > 0)); do
    case $1 in
        -c | --config)
            (($# >= 2)) || wrong_use "$1 needs a value"
            config=$2
            shift 2
            ;;
        -n | --dry-run)
            dry_run=yes
            shift
            ;;
        -q | --quiet)
            QUIET=yes
            shift
            ;;
        -h | --help)
            usage
            exit 0
            ;;
        -*) wrong_use "unknown option: $1" ;;
        *) break ;;
    esac
done
command=${1-}
shift || true
case $command in
    run | list | verify | restore | prune) ;;
    "") wrong_use "the command is missing" ;;
    *) wrong_use "unknown command: $command" ;;
esac
[[ $dry_run == no || $command == prune ]] || wrong_use "--dry-run is only for prune"

trap 'on_error "$LINENO" "$BASH_COMMAND"' ERR
trap archive_cleanup EXIT
config_load "$config"
archive_prepare
"cmd_$command" "$@"
