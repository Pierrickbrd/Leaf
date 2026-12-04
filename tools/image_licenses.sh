#!/usr/bin/env bash
# Writes, beside the binaries a container image is made from, the licences each one carries
# in: the crates linked into it (tools/crate_licenses.py) and the C library, musl.
#
#   tools/image_licenses.sh <image-folder> <amd64|arm64>...
#
# Writes <image-folder>/licenses-<arch>, which packaging/docker/Dockerfile copies in.
set -Eeuo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
folder=$(realpath -- "${1:?usage: tools/image_licenses.sh <image-folder> <amd64|arm64>...}")
shift
for arch in "$@"; do
    case "$arch" in
        amd64) target=x86_64-unknown-linux-musl ;;
        arm64) target=aarch64-unknown-linux-musl ;;
        *) printf 'no image architecture %s\n' "$arch" >&2; exit 2 ;;
    esac
    rm -rf -- "$folder/licenses-$arch"
    # Run from the folder it writes in, the one place the script may write.
    mkdir -p "$folder/licenses-$arch/server-crates"
    (cd "$folder/licenses-$arch/server-crates" && LEAF_TARGET=$target python3 "$root/tools/crate_licenses.py")
    install -m 0644 "$root/packaging/licenses/musl.txt" "$folder/licenses-$arch/"
done
