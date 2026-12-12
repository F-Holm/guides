# trace.bash: with `source trace.bash`, a script that dies because of set -e says
# where it was, and through which calls it arrived there.
# shellcheck shell=bash

_trace() {
    local code=$? command=$BASH_COMMAND i
    # In a subshell, the failure reaches the main shell afterwards. Report it once.
    ((BASH_SUBSHELL == 0)) || return
    {
        echo "${BASH_SOURCE[1]##*/}: failed ($code): $command"
        # FUNCNAME[i] was called from the line BASH_LINENO[i], in the file
        # BASH_SOURCE[i+1]. Position 0 is this function.
        for ((i = 1; i < ${#FUNCNAME[@]}; i++)); do
            echo "    at ${FUNCNAME[i]} (${BASH_SOURCE[i]##*/}:${BASH_LINENO[i - 1]})"
        done
    } >&2
}
set -E # functions inherit the trap
trap _trace ERR
