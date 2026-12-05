#!/usr/bin/env bash
# Builds Leaf's Debian packages: leaf-server, the server alone, and leaf-desktop, the
# application, its launcher and its icon. Built on the oldest Ubuntu the release supports,
# so that they install on the later ones.
#
#   tools/build_debs.sh <output-folder> [server] [client]
#
# Both by default. Writes <output-folder>/leaf-server_<version>_<arch>.deb and
# leaf-desktop_<version>_<arch>.deb, and keeps the trees they were made from beside them.
#
# The server is the static binary (musl), the same one that ships for every other Linux: it
# links nothing from the system, so its package depends on nothing and installs on any Debian
# or Ubuntu of the architecture. LEAF_SERVER_BINARY names one already built; otherwise it is
# built here, which needs the musl target (`rustup target add`) and musl-tools.
#
# The packages carry the programs and nothing about one machine: the library, the account
# the server runs as and its service are what install.sh asks and writes.
set -Eeuo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
out=$(realpath -m -- "${1:?usage: tools/build_debs.sh <output-folder> [server] [client]}")
shift
(($#)) || set -- server client
# LEAF_PACKAGE_VERSION gives the package another version than VERSION, and the binary is then
# not asked to agree: the way tools/updates_follow.sh makes the release after this one, to
# know that a machine with this one moves to it.
version=${LEAF_PACKAGE_VERSION:-$(tr -d '[:space:]' < "$root/VERSION")}
arch=$(dpkg --print-architecture)
maintainer="Pierrick Breaud <149166886+Pierrickbrd@users.noreply.github.com>"
homepage=https://github.com/Pierrickbrd/Leaf
# The same sources give the same packages: dpkg-deb dates every file from this.
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git -C "$root" log -1 --format=%ct 2>/dev/null || date +%s)}

mkdir -p "$out"

# The libraries a program links, as dpkg-shlibdeps names them, with the oldest version
# that provides every symbol it uses: read off the binary, not written by hand.
linked_packages() {
    local binary=$1 work
    work=$(mktemp -d)
    mkdir "$work/debian"
    printf 'Source: leaf\n\nPackage: leaf\nArchitecture: any\n' > "$work/debian/control"
    # Qt's libraries took a `t64` suffix in 24.04 for the 64-bit time transition, and some
    # dropped it again later: 26.04 has libqt6dbus6 and no libqt6dbus6t64, and a package
    # naming only the 24.04 name could not be installed there. Either name is accepted.
    (cd "$work" && dpkg-shlibdeps -O "$binary") | sed -n 's/^shlibs:Depends=//p' \
        | sed -E 's/(libqt6[a-z0-9-]*6)t64( \([^)]*\))?/\1t64\2 | \1\2/g'
    rm -r -- "$work"
}

# The copyright file Debian expects, and the notices, in the package's documentation folder.
add_documents() {
    local stage=$1 package=$2 doc
    doc="$stage/usr/share/doc/$package"
    install -d -m 0755 "$doc/licenses"
    install -m 0644 "$root/LICENSE" "$doc/copyright"
    install -m 0644 "$root/THIRD-PARTY-NOTICES.md" "$root/README.md" "$doc/"
}

# Writes DEBIAN/control and makes the .deb; the size is what apt shows before installing.
make_package() {
    local stage=$1 package=$2 depends=$3 summary=$4 description=$5 size
    size=$(du -sk --exclude=DEBIAN "$stage" | cut -f1)
    install -d -m 0755 "$stage/DEBIAN"
    {
        printf 'Package: %s\n' "$package"
        printf 'Version: %s\n' "$version"
        printf 'Architecture: %s\n' "$arch"
        printf 'Maintainer: %s\n' "$maintainer"
        printf 'Installed-Size: %s\n' "$size"
        [[ -z "$depends" ]] || printf 'Depends: %s\n' "$depends"
        printf 'Section: misc\n'
        printf 'Priority: optional\n'
        printf 'Homepage: %s\n' "$homepage"
        printf 'Description: %s\n' "$summary"
        printf '%s\n' "$description" | fold -s -w 72 | sed 's/ *$//; s/^/ /'
    } > "$stage/DEBIAN/control"
    dpkg-deb --root-owner-group -Zxz --build "$stage" "$out/${package}_${version}_${arch}.deb" >/dev/null
    printf '%s\n' "$out/${package}_${version}_${arch}.deb"
}

# Each program says the version it was built as: a package whose binary disagrees with its
# name is refused here rather than found out on someone's machine.
check_version() {
    local binary=$1 name=$2
    [[ -z ${LEAF_PACKAGE_VERSION:-} ]] || return 0
    [[ "$("$binary" --version)" == "$name $version" ]] \
        || { printf '%s does not report %s\n' "$name" "$version" >&2; exit 1; }
}

build_server() {
    local stage="$out/leaf-server_${version}_${arch}"
    [[ ! -e "$stage" ]] || { printf '%s already exists\n' "$stage" >&2; exit 1; }
    local binary=${LEAF_SERVER_BINARY:-} target
    if [[ -z "$binary" ]]; then
        target=$(uname -m)-unknown-linux-musl
        cargo build --locked --release --target "$target" --manifest-path "$root/server/Cargo.toml"
        binary="$root/server/target/$target/release/leaf-server"
    fi
    "$root/tools/is_static.sh" "$binary"
    install -D -m 0755 -s "$binary" "$stage/usr/bin/leaf-server"
    check_version "$stage/usr/bin/leaf-server" leaf-server
    add_documents "$stage" leaf-server
    # Run from the folder it writes in, the one place the script may write.
    mkdir -p "$stage/usr/share/doc/leaf-server/licenses/server-crates"
    (cd "$stage/usr/share/doc/leaf-server/licenses/server-crates" \
        && LEAF_TARGET="$(uname -m)-unknown-linux-musl" python3 "$root/tools/crate_licenses.py")
    # The C library, linked in with the crates: its notice travels with every copy as theirs do.
    install -m 0644 "$root/packaging/licenses/musl.txt" "$stage/usr/share/doc/leaf-server/licenses/"

    # A newer server replacing the running one takes over at once. A server removed stops,
    # and its service is disabled: left enabled, it would fail at every boot on a program
    # that is gone. The service itself is install.sh's, so it may not exist: no error then.
    install -d -m 0755 "$stage/DEBIAN"
    {
        printf '#!/bin/sh\nset -e\n'
        cat "$root/packaging/personal-folder.sh"
        cat <<'EOF'
if [ "$1" = configure ]; then
    make_personal_folder
fi
if [ "$1" = configure ] && [ -d /run/systemd/system ]; then
    systemctl try-restart leaf-server.service || true
fi
EOF
    } > "$stage/DEBIAN/postinst"
    cat > "$stage/DEBIAN/prerm" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = remove ] && [ -d /run/systemd/system ]; then
    systemctl disable --now leaf-server.service 2>/dev/null || true
fi
EOF
    chmod 0755 "$stage/DEBIAN/postinst" "$stage/DEBIAN/prerm"

    make_package "$stage" leaf-server "" \
        "comics library server" \
        "The Leaf server reads a library of comics archives (CBZ), indexes it, and serves it to the Leaf application: pages, reading progress, profiles and linked devices. Its library, account and service are set up by install.sh, the installer attached to each release."
}

build_client() {
    local stage="$out/leaf-desktop_${version}_${arch}" build="$out/.client-build" depends
    [[ ! -e "$stage" ]] || { printf '%s already exists\n' "$stage" >&2; exit 1; }
    cmake -S "$root/desktop" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        ${CMAKE_CXX_COMPILER_LAUNCHER:+-DCMAKE_CXX_COMPILER_LAUNCHER="$CMAKE_CXX_COMPILER_LAUNCHER"}
    cmake --build "$build" --target leaf-desktop
    DESTDIR="$stage" cmake --install "$build" --strip
    check_version "$stage/usr/bin/leaf-desktop" leaf-desktop
    add_documents "$stage" leaf-desktop
    install -m 0644 "$root/assets/fonts/OFL-Inter.txt" "$root/assets/fonts/OFL-BarlowCondensed.txt" \
        "$root/desktop/qml/assets/icons/Apache-2.0-Material-Symbols.txt" \
        "$root/desktop/qml/assets/icons/MIT-Tabler.txt" "$stage/usr/share/doc/leaf-desktop/licenses/"
    install -m 0644 "$root/desktop/third_party/qrcodegen/LICENSE" \
        "$stage/usr/share/doc/leaf-desktop/licenses/MIT-qrcodegen.txt"

    # What the program links, then what Qt loads at run time and no linker sees: the
    # platform and image plugins and the QML modules.
    local name
    depends=$(linked_packages "$stage/usr/bin/leaf-desktop")
    while read -r name; do
        [[ ", $depends," == *", $name "* || ", $depends," == *", $name,"* ]] || depends+=", $name"
    done < <(grep -v -e '^#' -e '^[[:space:]]*$' "$root/packaging/ubuntu/client-runtime.txt")
    make_package "$stage" leaf-desktop "$depends" \
        "comics reader for a Leaf library" \
        "The Leaf application reads the comics of a Leaf server: the library by universe, work and edition, the reader, reading progress and downloads. It opens leaf:// links, which link it to a library."
}

for part in "$@"; do
    case "$part" in
        server) build_server ;;
        client) build_client ;;
        *) printf 'unknown part %s: server or client\n' "$part" >&2; exit 1 ;;
    esac
done
