# The C++ guide's toolchain, on the same Ubuntu 26.04 base as the C guide:
# GCC 15, Clang/LLDB 21, CMake 4, Ninja, OpenSSL 3.5, GoogleTest, Asio and Conan.
FROM ubuntu:26.04

ARG USERNAME=dev
ENV DEBIAN_FRONTEND=noninteractive

# unminimize restores the man pages the base image strips: man 2 socket, man 3 SSL_read, ...
RUN apt-get update \
 && apt-get install -y --no-install-recommends unminimize \
 && yes | unminimize \
 && apt-get install -y --no-install-recommends \
        build-essential make cmake ninja-build pkg-config gdb \
        libgtest-dev libgmock-dev libasio-dev pipx zip unzip tar \
        clang clang-tidy clang-tools llvm lldb \
        valgrind cppcheck lcov \
        libssl-dev libssl-doc openssl \
        manpages-dev manpages-posix-dev man-db less \
        netcat-openbsd curl ca-certificates iproute2 lsof procps \
        git sudo bash-completion file xxd python3 \
 && rm -rf /var/lib/apt/lists/*

# Without this, gdb, lldb and the sanitizers' symbolizer query debuginfod servers on
# the internet, which makes them hang for many seconds (see C exercises 24 and 25).
RUN rm -f /etc/debuginfod/*.urls

# A non-root user with UID 1000 (Ubuntu's default "ubuntu" user is removed to free it).
RUN if id -u ubuntu >/dev/null 2>&1; then userdel --remove ubuntu || true; fi \
 && useradd --create-home --shell /bin/bash --uid 1000 "$USERNAME" \
 && echo "$USERNAME ALL=(ALL) NOPASSWD:ALL" > "/etc/sudoers.d/$USERNAME" \
 && chmod 0440 "/etc/sudoers.d/$USERNAME" \
 && git config --system --add safe.directory /workspaces/guides

USER $USERNAME
ENV PATH="/home/$USERNAME/.local/bin:$PATH"

# Conan 2, isolated by pipx, with a profile for the default compiler (GCC).
RUN pipx install conan && conan profile detect
