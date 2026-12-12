# The Bash guide's tools: bash 5, GNU text tools, shellcheck, shfmt, bats, and the
# networking and crypto command-line tools. Same Ubuntu 26.04 base as the C guide.

# bashdb, the debugger, is not packaged by Ubuntu. Its branch has to match the version of
# bash, and "bash --debugger" looks for it in /usr/share/bashdb.
FROM ubuntu:26.04 AS bashdb
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
        ca-certificates git autoconf automake make texinfo binutils \
 && git clone --branch bash-5.3 https://github.com/Trepan-Debuggers/bashdb.git /src \
 && cd /src && git checkout --quiet d152cc7 \
 && ./autogen.sh --prefix=/usr && make && make install DESTDIR=/out

FROM ubuntu:26.04

ARG USERNAME=dev
ENV DEBIAN_FRONTEND=noninteractive LANG=C.UTF-8

# unminimize restores the man pages the base image strips (man bash, man 1 awk, ...).
RUN apt-get update \
 && apt-get install -y --no-install-recommends unminimize \
 && yes | unminimize \
 && apt-get install -y --no-install-recommends \
        bash bash-completion coreutils grep sed gawk findutils diffutils procps psmisc \
        shellcheck shfmt bats jq \
        curl netcat-openbsd socat iproute2 bind9-dnsutils ca-certificates \
        openssl gnupg openssh-client \
        man-db manpages less git sudo file xxd \
 && rm -rf /var/lib/apt/lists/*

# Ubuntu 26.04 replaced GNU coreutils (ls, cp, sort, ...) with their Rust rewrite,
# uutils, which lacks some GNU options. This guide teaches the GNU tools, so swap them back.
RUN apt-get update \
 && apt-get install -y --no-install-recommends --allow-remove-essential \
        coreutils-from-gnu coreutils-from-uutils- \
 && rm -rf /var/lib/apt/lists/*

COPY --from=bashdb /out/usr/bin/bashdb /usr/bin/bashdb
COPY --from=bashdb /out/usr/share/bashdb /usr/share/bashdb

# A non-root user with UID 1000 (Ubuntu's default "ubuntu" user is removed to free it).
RUN if id -u ubuntu >/dev/null 2>&1; then userdel --remove ubuntu || true; fi \
 && useradd --create-home --shell /bin/bash --uid 1000 "$USERNAME" \
 && echo "$USERNAME ALL=(ALL) NOPASSWD:ALL" > "/etc/sudoers.d/$USERNAME" \
 && chmod 0440 "/etc/sudoers.d/$USERNAME" \
 && git config --system --add safe.directory /workspaces/guides

USER $USERNAME
