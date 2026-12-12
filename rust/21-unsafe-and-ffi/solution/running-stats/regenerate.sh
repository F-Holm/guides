#!/bin/sh
# Generates include/running_stats.h (cargo install cbindgen).
cd "$(dirname "$0")" || exit 1
cbindgen --config cbindgen.toml --output include/running_stats.h
