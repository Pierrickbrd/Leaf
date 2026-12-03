#!/usr/bin/env bash
# Runs the static server on Linux distributions it was not built on: the same binary scans the
# test library and answers /health in each, or this fails naming the one it did not.
#
#   tools/runs_anywhere.sh <leaf-server> [image...]
#
# The binary is musl and links nothing from the system, so a distribution's C library, its
# age or its absence of one is not supposed to matter. Each image proves that once.
set -Eeuo pipefail

binary=$(realpath -- "${1:?usage: tools/runs_anywhere.sh <leaf-server> [image...]}")
shift
(($#)) || set -- ubuntu:22.04 ubuntu:24.04 debian:12 debian:13 fedora:latest \
    opensuse/tumbleweed archlinux:latest alpine:latest
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
work=$(mktemp -d)
trap 'docker rm -f leaf-anywhere >/dev/null 2>&1 || true; rm -rf -- "$work"' EXIT

port=$(python3 -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')

for image in "$@"; do
    rm -rf -- "${work:?}/lib"
    python3 "$root/tools/fixture.py" "$work/lib" >/dev/null
    chmod -R a+rwX "$work/lib"
    run=(docker run --rm --network host -v "$binary:/leaf-server:ro" -v "$work/lib:/srv/leaf"
         -e LEAF_LIBRARY=/srv/leaf/library -e LEAF_DB=/srv/leaf/data/index.sqlite
         -e LEAF_INBOX=/srv/leaf/inbox -e LEAF_CACHE=/srv/leaf/cache -e LEAF_DROP=/srv/leaf/drop
         -e LEAF_HOST=127.0.0.1 -e LEAF_PORT="$port")

    version=$("${run[@]}" "$image" /leaf-server --version)
    "${run[@]}" "$image" /leaf-server scan >/dev/null \
        || { printf '%s: the scan failed\n' "$image" >&2; exit 1; }

    "${run[@]:0:2}" -d --name leaf-anywhere "${run[@]:2}" "$image" /leaf-server serve >/dev/null
    answered=
    for _ in $(seq 1 50); do
        if answered=$(python3 -c "import urllib.request; print(urllib.request.urlopen('http://127.0.0.1:$port/health', timeout=1).status)" 2>/dev/null); then
            break
        fi
        sleep 0.2
    done
    docker rm -f leaf-anywhere >/dev/null
    [[ "$answered" == 200 ]] || { printf '%s: /health did not answer\n' "$image" >&2; exit 1; }
    printf '%-22s %s, scanned, /health 200\n' "$image" "$version"
done
