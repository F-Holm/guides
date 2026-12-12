#!/usr/bin/env bats
# The whole program, with real files, and the real tar and gpg. With DIR, the one in
# another folder.
# shellcheck disable=SC2016      # the fakes are code for another shell

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME/..}
    cd "$BATS_TEST_TMPDIR" || return
    export HOME=$PWD/home TMPDIR=$PWD/tmp
    unset XDG_CONFIG_HOME
    mkdir -p "$HOME/.config" "$HOME/my files/node_modules" dest bin tmp
    echo one > "$HOME/my files/one"
    echo run > "$HOME/my files/run.sh"
    chmod 750 "$HOME/my files/run.sh"
    echo big > "$HOME/my files/node_modules/big"
    ln -s one "$HOME/my files/link"
    (umask 077 && echo "a  password" > "$HOME/.config/password")
    cat > "$HOME/.config/backup.conf" << END
# a comment
source = ~/my files
exclude=node_modules
dest = $PWD/dest
password_file = ~/.config/password
keep_daily = 2
keep_weekly = 0
keep_monthly = 0
END
    # A date that the tests can choose, only for the name of the backup.
    cat > bin/date << 'END'
#!/bin/sh
if [ "$*" = "-u +%Y-%m-%dT%H%M%SZ" ] && [ -n "$NOW" ]; then echo "$NOW"; else exec /usr/bin/date "$@"; fi
END
    chmod +x bin/date
    PATH=$PWD/bin:$PATH
}

backup() { "$DIR/backup.sh" "$@"; }
at() { NOW=$1T020000Z backup -q run; } # at DAY: a backup of that day
fake() {                               # fake COMMAND CODE
    printf '#!/bin/bash\n%s\n' "$2" > "bin/$1"
    chmod +x "bin/$1"
}
in_dest() { find dest -name 'backup-*' -printf '%f\n' | LC_ALL=C sort; }

@test "run and restore: there and back" {
    at 2030-01-01
    [ "$(in_dest)" = "backup-2030-01-01T020000Z.tar.gz.gpg
backup-2030-01-01T020000Z.tar.gz.gpg.sha256" ]

    backup -q restore latest back
    copy="back$HOME/my files"
    [ "$(cat "$copy/one")" = one ]
    [ "$(stat -c %a "$copy/run.sh")" = 750 ]
    [ "$(readlink "$copy/link")" = one ]
    [ ! -e "$copy/node_modules" ]
    [ -z "$(ls tmp)" ]
}

@test "run: without this program, the backups can be opened too" {
    at 2030-01-01
    cd dest
    sha256sum -c --quiet ./*.sha256
    mkdir ../gnupg
    gpg --homedir ../gnupg --batch --quiet --pinentry-mode loopback --passphrase-file "$HOME/.config/password" \
        --decrypt ./*.gpg 2> /dev/null | tar tz | grep -q "my files/one"
}

@test "run: the old ones are deleted after a good one" {
    at 2030-01-01
    at 2030-01-02
    at 2030-01-03
    run backup list
    [ "${#lines[@]}" -eq 2 ]
    [[ ${lines[0]} == "backup-2030-01-02T020000Z "* ]]
    [[ ${lines[1]} == "backup-2030-01-03T020000Z "* ]]
    [ "$(in_dest | wc -l)" -eq 4 ]
}

@test "run: if tar fails, nothing is deleted, and nothing is left halfway" {
    at 2030-01-01
    at 2030-01-02
    before=$(in_dest)
    fake tar 'echo half; exit 2'
    run at 2030-01-03
    [ "$status" -eq 1 ]
    [ "$output" = "backup.sh: tar failed (2)" ]
    [ "$(in_dest)" = "$before" ]
}

@test "run: the same if gpg fails" {
    at 2030-01-01
    before=$(in_dest)
    fake gpg '[[ $* != *--symmetric* ]] || exit 2; exec /usr/bin/gpg "$@"'
    run at 2030-01-03
    [ "$status" -eq 1 ]
    [ "$(in_dest)" = "$before" ]
}

@test "run: a file that changes meanwhile is only a warning" {
    fake tar '/usr/bin/tar "$@"; code=$?; [[ $1 != --create ]] || exit 1; exit $code'
    run at 2030-01-01
    [ "$status" -eq 0 ]
    [[ $output == *"changed during"* ]]
}

@test "run: TERM in the middle, and what a power cut left" {
    touch dest/backup-2029-12-31T020000Z.tar.gz.gpg.partial
    fake tar 'echo half; sleep 1; exit 2'
    NOW=2030-01-01T020000Z "$DIR/backup.sh" -q run 2> /dev/null 3>&- &
    sleep 0.5
    [ "$(in_dest)" = backup-2030-01-01T020000Z.tar.gz.gpg.partial ]
    kill -TERM $!
    wait $! || true
    [ -z "$(in_dest)" ]
}

@test "run: only one at a time" {
    (flock 9 && sleep 2) 9> dest/.lock 3>&- &
    sleep 0.2
    run at 2030-01-01
    [ "$status" -eq 3 ]
    [ -z "$(in_dest)" ]
}

@test "verify: finds a change" {
    at 2030-01-01
    at 2030-01-02
    run backup verify
    [ "$status" -eq 0 ]
    name=backup-2030-01-01T020000Z
    printf X | dd of=dest/$name.tar.gz.gpg bs=1 seek=200 conv=notrunc status=none
    run backup -q verify
    [ "$status" -eq 1 ]
    [ "$output" = "backup.sh: DAMAGED: $name" ]
    # Also if somebody corrects the hash
    (cd dest && sha256sum $name.tar.gz.gpg > $name.tar.gz.gpg.sha256)
    run backup verify $name
    [ "$status" -eq 1 ]
    run backup restore $name back
    [ "$status" -eq 1 ]
    [ ! -e back ]
}

@test "verify: with another password" {
    at 2030-01-01
    echo other > "$HOME/.config/password"
    run backup verify
    [ "$status" -eq 1 ]
}

@test "restore: never on top of something" {
    at 2030-01-01
    mkdir back
    echo precious > back/file
    run backup restore latest back
    [ "$status" -eq 1 ]
    [ "$(cat back/file)" = precious ]
    run backup restore ../dest/backup-2030-01-01T020000Z other
    [ "$status" -eq 1 ]
    run backup restore nosuch other
    [ "$status" -eq 1 ]
}

@test "prune: with --dry-run, and without" {
    sed -i 's/keep_daily = 2/keep_daily = 9/' "$HOME/.config/backup.conf"
    at 2030-01-01
    at 2030-01-02
    sed -i 's/keep_daily = 9/keep_daily = 1/' "$HOME/.config/backup.conf"
    run --separate-stderr backup --dry-run prune
    [ "$output" = "would delete backup-2030-01-01T020000Z" ]
    [ "$(in_dest | wc -l)" -eq 4 ]
    backup -q prune
    [ "$(in_dest | wc -l)" -eq 2 ]
}

@test "configuration: mistakes have the code 2, and say where" {
    bad() { # bad SED-COMMAND MESSAGE
        sed -E "$1" "$HOME/.config/backup.conf" > bad.conf
        run backup -c bad.conf run
        echo "$output"
        [ "$status" -eq 2 ] && [[ $output == *"$2"* ]] && [ -z "$(in_dest)" ]
    }
    bad 's/^keep_daily/keep_dayly/' "bad.conf:6: unknown name: keep_dayly"
    bad 's/^keep_daily.*/keep_daily = many/' "bad.conf:6"
    bad 's/^keep_daily.*/keep_daily/' "bad.conf:6"
    bad 's/^keep_daily.*/keep_daily = 0/' "keep nothing"
    bad '/^source/d' "source is missing"
    bad 's/^source.*/source = files/' "absolute"
    bad 's/^source.*/source = ~\/nosuch/' "does not exist"
    bad "s|^source.*|source = $PWD|" "dest is inside source"
    bad 's/^dest.*/dest = \/mnt\/not mounted/' "/mnt/not mounted"
    chmod 644 "$HOME/.config/password"
    bad 's/a/a/' "chmod 600"
}

@test "configuration: it is data, and not code" {
    echo 'exclude = $(touch hacked)`touch hacked`' >> "$HOME/.config/backup.conf"
    at 2030-01-01
    [ ! -e hacked ]
}

@test "wrong uses" {
    for arguments in "" "sing" "-z run" "-c" "run more" "restore latest" "-n run"; do
        # shellcheck disable=SC2086      # split on purpose
        run backup $arguments
        [ "$status" -eq 2 ]
    done
    run backup --help
    [ "$status" -eq 0 ]
}
