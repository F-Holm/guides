# The Rust guide's toolchain: the official Rust dev container image (Debian trixie,
# rustup, cargo, clippy, rustfmt), plus the debuggers, valgrind, Miri and a few cargo tools.
FROM mcr.microsoft.com/devcontainers/rust:1

RUN apt-get update \
 && export DEBIAN_FRONTEND=noninteractive \
 && apt-get install -y --no-install-recommends \
        gdb lldb valgrind libclang-dev pkg-config libssl-dev openssl netcat-openbsd iproute2 xxd \
 && rm -rf /var/lib/apt/lists/*

RUN rustup component add clippy rustfmt rust-src \
 && rustup toolchain install nightly --profile minimal -c miri -c rust-src

# Built from source (a few minutes, once: the image is cached). A throwaway CARGO_HOME
# keeps root-owned files out of /usr/local/cargo, which the vscode user writes to.
RUN CARGO_HOME=/tmp/cargo-build cargo install --locked --root /usr/local \
        cargo-nextest cargo-audit tokio-console bindgen-cli cbindgen \
 && rm -rf /tmp/cargo-build
