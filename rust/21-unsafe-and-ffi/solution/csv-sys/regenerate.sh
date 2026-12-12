#!/bin/sh
# Generates src/bindings.rs from csrc/csv.h (cargo install bindgen-cli).
cd "$(dirname "$0")" || exit 1
bindgen csrc/csv.h \
    --rust-target 1.88 --rust-edition 2024 \
    --default-enum-style newtype \
    --allowlist-item 'csv_.*' \
    --output src/bindings.rs
