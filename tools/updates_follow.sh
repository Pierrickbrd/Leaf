#!/usr/bin/env bash
# Whether a machine that installed this release moves to the next one by its own updates.
#
#   tools/updates_follow.sh <leaf-server> <image>...
#
# The 1.1 cannot be waited for to learn whether 1.0 updates. So this makes both: the packages
# of VERSION from the static <leaf-server>, and the same binary packaged as the next patch
# (LEAF_PACKAGE_VERSION). A key is made for the run, the first release is published into the
# repositories with tools/publish_repos.sh and served on the loopback, and in each <image>
# (Debian, Ubuntu, Fedora, openSUSE) the release is installed the way install.sh installs it —
# its own functions, sourced, not a copy of them: the package from the release's files, then
# the repository registered with the key that came beside it. The next release is published,
# and the system's update — apt, dnf, zypper, and nothing of Leaf's — has to bring it.
#
# Needs docker, gpg, apt-ftparchive, createrepo_c, rpm and rpmsign; runs on x86_64 or aarch64.
set -Eeuo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
binary=$(realpath -- "${1:?usage: tools/updates_follow.sh <leaf-server> <image>...}")
shift
(($#)) || { printf 'usage: tools/updates_follow.sh <leaf-server> <image>...\n' >&2; exit 2; }
first=$(tr -d '[:space:]' < "$root/VERSION")
IFS=. read -r major minor patch <<< "$first"
next="$major.$minor.$((patch + 1))"
port=${LEAF_UPDATES_PORT:-8765}

work=$(mktemp -d)
server=
containers=()
cleanup() {
    [[ -z "$server" ]] || kill "$server" 2>/dev/null || true
    ((${#containers[@]} == 0)) || docker rm -f "${containers[@]}" >/dev/null 2>&1 || true
    rm -rf -- "$work"
}
trap cleanup EXIT

export GNUPGHOME="$work/gnupg"
mkdir -m 700 "$GNUPGHOME"
gpg --batch --quiet --passphrase '' --quick-gen-key "Leaf updates test <test@example.invalid>" ed25519 sign never
LEAF_GPG_KEY=$(gpg --batch --with-colons --list-keys | awk -F: '/^fpr:/ {print $10; exit}')
export LEAF_GPG_KEY

# Each release's packages, in a folder of its own: the folder install.sh is given holds one
# package per name and the key, as a downloaded release does.
release() {
    local version=$1 into="$work/$1"
    mkdir -p "$into/deb" "$into/rpm"
    LEAF_PACKAGE_VERSION=$version LEAF_SERVER_BINARY="$binary" \
        "$root/tools/build_debs.sh" "$into/built" server >/dev/null
    LEAF_PACKAGE_VERSION=$version "$root/tools/build_rpm.sh" "$into/built" "$binary" >/dev/null
    cp -- "$into"/built/*.deb "$into/deb/"
    cp -- "$into"/built/*.rpm "$into/rpm/"
    gpg --batch --armor --export "$LEAF_GPG_KEY" | tee "$into/deb/leaf.asc" > "$into/rpm/leaf.asc"
}

publish() {
    local version=$1
    mkdir -p "$work/drop"
    rm -f -- "$work"/drop/*
    cp -- "$work/$version"/deb/*.deb "$work/$version"/rpm/*.rpm "$work/drop/"
    LEAF_PAGES_URL="http://127.0.0.1:$port" "$root/tools/publish_repos.sh" "$work/site" "$work/drop" >/dev/null
}

release "$first"
release "$next"
publish "$first"
python3 -m http.server "$port" --bind 127.0.0.1 --directory "$work/site" >/dev/null 2>&1 &
server=$!
for _ in $(seq 1 50); do
    curl -fsS -o /dev/null "http://127.0.0.1:$port/leaf.asc" && break
    sleep 0.2
done

# Inside each image: what install.sh does with a downloaded release, through its functions.
installed_as_a_release() {
    cat <<EOF
set -euo pipefail
export LEAF_INSTALL_SOURCE_ONLY=1 LEAF_PAGES_URL=http://127.0.0.1:$port
source /leaf/install.sh
LEAF_TMP=\$(mktemp -d)
format=\$(package_format)
packages_dir=/release/\$format packages_given= with_dependencies=1
install_package "\$(package_file leaf-server)" >/dev/null
register_repository
package_version leaf-server
EOF
}

update() {
    local kind=$1
    case "$kind" in
        deb) echo 'apt-get update -q >/dev/null && apt-get install -yq --only-upgrade leaf-server >/dev/null' ;;
        rpm) echo 'if command -v dnf >/dev/null; then dnf -yq upgrade leaf-server; else zypper -q --non-interactive update leaf-server; fi >/dev/null' ;;
        *) printf 'no package format %s\n' "$kind" >&2; return 2 ;;
    esac
}

failed=0
for image in "$@"; do
    name="leaf-updates-$$-${#containers[@]}"
    docker run -d --name "$name" --network host \
        -v "$root/install.sh:/leaf/install.sh:ro" -v "$work/$first:/release:ro" \
        "$image" sleep infinity >/dev/null
    containers+=("$name")
    format=$(docker exec "$name" sh -c 'command -v apt-get >/dev/null && echo deb || echo rpm')
    if ! had=$(docker exec "$name" bash -c "$(installed_as_a_release)" | tail -n1) || [[ "$had" != "$first" ]]; then
        printf '%s: the release %s did not install (%s)\n' "$image" "$first" "${had:-nothing}" >&2
        failed=1
        continue
    fi
    printf '%s: %s installed, repository registered\n' "$image" "$had"
done

publish "$next"
for name in "${containers[@]}"; do
    image=$(docker inspect -f '{{.Config.Image}}' "$name")
    format=$(docker exec "$name" sh -c 'command -v apt-get >/dev/null && echo deb || echo rpm')
    docker exec "$name" bash -c "$(update "$format")" || true
    now=$(docker exec "$name" bash -c \
        'rpm -q --queryformat "%{VERSION}" leaf-server 2>/dev/null || dpkg-query --show --showformat="\${Version}" leaf-server')
    if [[ "$now" == "$next" ]]; then
        printf '%s: %s → %s by the system'"'"'s own update\n' "$image" "$first" "$now"
    else
        printf '%s: still %s after the update, not %s\n' "$image" "$now" "$next" >&2
        failed=1
    fi
done
exit "$failed"
