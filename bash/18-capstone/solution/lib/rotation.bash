# rotation.bash: decides which backups are no longer needed. It only reads names and
# writes names. It does not touch any file, so it is easy to test.
# shellcheck shell=bash

# rotation_expired DAILY WEEKLY MONTHLY < NAMES: the names that can be deleted.
#
# It keeps the last backup of each one of the last DAILY days, of the last WEEKLY weeks
# and of the last MONTHLY months. Only the ones that have a backup count: if the computer
# was off for a month, the old ones are not deleted because of that.
# The newest one is always kept.
rotation_expired() {
    local -A days=() weeks=() months=()
    local names dates i day week month keep
    mapfile -t names < <(LC_ALL=C sort -r)
    ((${#names[@]} > 0)) || return 0

    # One call to date for all the names: backup-2030-01-31T020000Z -> 2030-01-31
    mapfile -t dates < <(printf '%s\n' "${names[@]}" |
        sed -E 's/^backup-([0-9-]{10}).*/\1/' | date -u -f - '+%F %G-%V %Y-%m')
    ((${#dates[@]} == ${#names[@]})) || die "there is a backup with a wrong date"

    for i in "${!names[@]}"; do # from the newest to the oldest
        read -r day week month <<< "${dates[i]}"
        keep=no
        if ((i == 0)); then keep=yes; fi
        # The first that appears of each day is its last one.
        if [[ -z ${days[$day]-} ]] && ((${#days[@]} < $1)); then days[$day]=1 keep=yes; fi
        if [[ -z ${weeks[$week]-} ]] && ((${#weeks[@]} < $2)); then weeks[$week]=1 keep=yes; fi
        if [[ -z ${months[$month]-} ]] && ((${#months[@]} < $3)); then months[$month]=1 keep=yes; fi
        [[ $keep == yes ]] || echo "${names[i]}"
    done
}
