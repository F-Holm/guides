# The Git guide's tools: git 2.53 with its manual and `git subtree`, Git LFS, GnuPG and
# OpenSSH for signing. Same Ubuntu 26.04 base as the C guide.
FROM ubuntu:26.04

ARG USERNAME=dev
ENV DEBIAN_FRONTEND=noninteractive

# unminimize restores the man pages the base image strips: git help rebase, ...
RUN apt-get update \
 && apt-get install -y --no-install-recommends unminimize \
 && yes | unminimize \
 && apt-get install -y --no-install-recommends \
        git git-man git-lfs git-filter-repo gnupg openssh-client \
        man-db less nano vim-tiny bash-completion shellcheck \
        perl curl ca-certificates make sudo \
 && rm -rf /var/lib/apt/lists/*

# A non-root user with UID 1000 (Ubuntu's default "ubuntu" user is removed to free it).
RUN if id -u ubuntu >/dev/null 2>&1; then userdel --remove ubuntu || true; fi \
 && useradd --create-home --shell /bin/bash --uid 1000 "$USERNAME" \
 && echo "$USERNAME ALL=(ALL) NOPASSWD:ALL" > "/etc/sudoers.d/$USERNAME" \
 && chmod 0440 "/etc/sudoers.d/$USERNAME" \
 && git config --system --add safe.directory /workspaces/guides

USER $USERNAME
