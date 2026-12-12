#!/usr/bin/env bats
# Tests the four scripts, from the folder in $DIR, or from this one.
# shellcheck disable=SC2012      # ls is enough for the names of the tests

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
}

folder() { # a folder signed by ana
    ssh-keygen -q -t ed25519 -N '' -C ana -f ana
    ssh-keygen -q -t ed25519 -N '' -C eve -f eve
    echo "ana@example.com $(cat ana.pub)" > allowed
    mkdir -p "f/sub dir"
    echo one > f/one
    echo two > "f/sub dir/two *"
    "$DIR/sealed.sh" sign ana f
}
verify() { run "$DIR/sealed.sh" verify allowed ana@example.com f; }

@test "sealed: a folder without changes" {
    folder
    verify
    [ "$status" -eq 0 ]
    (cd f && sha256sum --quiet -c SHA256SUMS)
    "$DIR/sealed.sh" sign ana f # again
    verify
    [ "$status" -eq 0 ]
}

@test "sealed: a file changed, removed or added" {
    folder
    echo ONE > f/one
    verify
    [ "$status" -eq 1 ]
    [[ $output == *one* && $output != *two* ]]
    echo one > f/one
    verify
    [ "$status" -eq 0 ]
    touch f/new
    verify
    [ "$status" -eq 1 ]
    [[ $output == *new* ]]
    rm f/new "f/sub dir/two *"
    verify
    [ "$status" -eq 1 ]
    [[ $output == *"two *"* ]]
}

@test "sealed: a link is not a file" {
    folder
    ln -s /etc/passwd f/link
    verify
    [ "$status" -eq 1 ]
}

@test "sealed: another list, or another signer" {
    folder
    echo ONE > f/one
    (cd f && sha256sum ./one "./sub dir/two *" > SHA256SUMS)
    verify
    [ "$status" -eq 1 ]
    "$DIR/sealed.sh" sign eve f
    verify
    [ "$status" -eq 1 ]
    rm f/SHA256SUMS.sig
    verify
    [ "$status" -eq 1 ]
}

@test "secret: there and back" {
    head -c 100000 /dev/urandom > "my file"
    cp "my file" copy
    echo "a  pass*word" > password
    export SECRET_PASSWORD_FILE=password
    "$DIR/secret.sh" encrypt "my file"
    run "$DIR/secret.sh" decrypt "my file.gpg"
    [ "$status" -eq 1 ] # it exists
    rm "my file"
    "$DIR/secret.sh" decrypt "my file.gpg"
    cmp "my file" copy
    [ "$(stat -c %a "my file")" = 600 ]
    # Nothing else is left
    [ "$(LC_ALL=C ls | paste -sd '|' -)" = "copy|my file|my file.gpg|password" ]
    # And any gpg can open it
    gpg --homedir "$(mktemp -d)" --batch --quiet --pinentry-mode loopback \
        --passphrase-file password --decrypt "my file.gpg" 2> /dev/null | cmp - copy
}

@test "secret: a wrong password, or a change, leave nothing" {
    echo hello > f
    echo right > password
    SECRET_PASSWORD_FILE=password "$DIR/secret.sh" encrypt f
    rm f
    echo wrong > other
    SECRET_PASSWORD_FILE=other run "$DIR/secret.sh" decrypt f.gpg
    [ "$status" -eq 1 ]
    printf X | dd of=f.gpg bs=1 seek=$(($(stat -c %s f.gpg) - 5)) conv=notrunc status=none
    SECRET_PASSWORD_FILE=password run "$DIR/secret.sh" decrypt f.gpg
    [ "$status" -eq 1 ]
    [ "$(LC_ALL=C ls | paste -sd '|' -)" = "f.gpg|other|password" ]
}

@test "secret: the password is not in the arguments of any command" {
    mkdir bin
    cat > bin/gpg << 'END'
#!/bin/sh
echo "$@" >> "$ARGUMENTS"
exec /usr/bin/gpg "$@"
END
    chmod +x bin/gpg
    echo hello > f
    echo Pass-1234 > password
    ARGUMENTS=$PWD/arguments PATH=$PWD/bin:$PATH SECRET_PASSWORD_FILE=password \
        "$DIR/secret.sh" encrypt f
    [ -s arguments ]
    run ! grep Pass-1234 arguments
}

certificate() { # certificate DAYS NAME
    openssl req -x509 -newkey ed25519 -nodes -days "$1" -subj /CN=localhost \
        -keyout "$2.key" -out "$2.pem" 2> /dev/null
}

@test "cert-days: files" {
    certificate 90 long
    certificate 10 short
    run "$DIR/cert-days.sh" long.pem
    [ "$status" -eq 0 ]
    [[ $output =~ ^\ +(89|90)\ \ long.pem$ ]]
    run "$DIR/cert-days.sh" long.pem short.pem
    [ "$status" -eq 1 ]
    run "$DIR/cert-days.sh" -w 5 long.pem short.pem
    [ "$status" -eq 0 ]
    run "$DIR/cert-days.sh" /etc/passwd
    [ "$status" -eq 1 ]
    run "$DIR/cert-days.sh" -w
    [ "$status" -eq 2 ]
}

@test "cert-days: a server" {
    certificate 40 server
    port=$((20000 + RANDOM % 10000))
    openssl s_server -accept "127.0.0.1:$port" -cert server.pem -key server.key -quiet \
        < /dev/null > /dev/null 2>&1 3>&- &
    pid=$!
    until (: <> "/dev/tcp/127.0.0.1/$port") 2> /dev/null; do sleep 0.05; done
    run "$DIR/cert-days.sh" "127.0.0.1:$port"
    kill "$pid" 2> /dev/null || true
    [ "$status" -eq 0 ]
    [[ $output =~ ^\ +(39|40)\ \ 127.0.0.1:$port$ ]]
    run "$DIR/cert-days.sh" 127.0.0.1:9
    [ "$status" -eq 1 ]
}

@test "totp: the examples of RFC 6238" {
    key=$(printf 12345678901234567890 | base32)
    totp() { "$DIR/totp.sh" "$1" <<< "$key"; }
    [ "$(totp 59)" = 287082 ]
    [ "$(totp 1111111109)" = 081804 ]
    [ "$(totp 1111111111)" = 050471 ]
    [ "$(totp 1234567890)" = 005924 ]
    [ "$(totp 2000000000)" = 279037 ]
    [ "$(totp 20000000000)" = 353130 ]
}

@test "totp: keys as they are written" {
    expected=$("$DIR/totp.sh" 59 <<< JBSWY3DPEHPK3PXP)
    [[ $expected =~ ^[0-9]{6}$ ]]
    [ "$("$DIR/totp.sh" 59 <<< "jbsw y3dp ehpk 3pxp")" = "$expected" ]
    run "$DIR/totp.sh" 59 <<< "0189"
    [ "$status" -eq 1 ]
    "$DIR/totp.sh" <<< JBSWY3DPEE
}
