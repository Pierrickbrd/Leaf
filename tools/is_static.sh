#!/usr/bin/env bash
# Whether an ELF binary runs with nothing from the system: no program interpreter (the dynamic
# loader) and no shared library asked for. Not `file`'s wording, which says "statically
# linked" for a fixed-address build and "static-pie linked" for the position-independent one
# Rust makes for musl on x86_64 — the second failed a check that grepped for the first.
#
#   tools/is_static.sh <binary>
set -Eeuo pipefail
binary=${1:?usage: tools/is_static.sh <binary>}
if readelf -lW -- "$binary" | grep -q 'Requesting program interpreter' \
    || readelf -dW -- "$binary" | grep -q '(NEEDED)'; then
    printf '%s is linked dynamically\n' "$binary" >&2
    exit 1
fi
