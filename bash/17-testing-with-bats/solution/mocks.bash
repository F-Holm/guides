# mocks.bash: replaces commands by others that do nothing, and take note.
# shellcheck shell=bash

# Call it in setup. From here on, the commands in $MOCKS come before the real ones.
mocks_setup() {
    MOCKS=$BATS_TEST_TMPDIR/mocks
    mkdir -p "$MOCKS"
    export MOCKS PATH=$MOCKS:$PATH
}

# mock NAME [CODE]: the command NAME runs this Bash code. Each call leaves a line in
# $MOCKS/NAME.calls, with its arguments, quoted.
mock() {
    cat > "$MOCKS/$1" << END
#!/usr/bin/env bash
echo "\${*@Q}" >> "\$MOCKS/$1.calls"
n=\$(wc -l < "\$MOCKS/$1.calls") # which call it is: 1, 2...
${2-}
END
    chmod +x "$MOCKS/$1"
}

# calls NAME: how many times it was called
calls() {
    if [[ -e $MOCKS/$1.calls ]]; then wc -l < "$MOCKS/$1.calls"; else echo 0; fi
}
