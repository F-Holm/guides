#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "${1:-release}"

# 1. A key only for this exercise, without a passphrase. Yours should have one.
key=$(mktemp -d)/marta
ssh-keygen -q -t ed25519 -N "" -C marta@example.com -f "$key"
git config gpg.format ssh
git config user.signingKey "$key.pub"           # ssh-keygen finds the private one next to it
git config commit.gpgSign true
git config tag.gpgSign true

# 2. Who can sign. Luis's key was stolen, so it counts only until June.
cp "$key.pub" team/marta.pub
{
    echo "# EMAIL [OPTIONS] KEY"
    echo "ana@example.com namespaces=\"git\" $(cut -d' ' -f1,2 team/ana.pub)"
    echo "luis@example.com namespaces=\"git\",valid-before=\"20260601\" $(cut -d' ' -f1,2 team/luis.pub)"
    echo "marta@example.com namespaces=\"git\" $(cut -d' ' -f1,2 team/marta.pub)"
} > team/allowed_signers
# A relative path is relative to the top folder of the working tree.
git config gpg.ssh.allowedSignersFile team/allowed_signers

# 3.
cp "$here/audit.sh" .
git add audit.sh team
git commit --quiet -m "Audit the signatures"
./audit.sh main || echo "(there are suspicious commits)"

# 4.
git tag -a v1.0 -m "Version 1.0"                # tag.gpgSign signs it: the same as -s
git verify-tag v1.0
