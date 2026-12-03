#!/usr/bin/env bash
# Assembles the Linux release bundle: the server and the client built in release mode, the
# installer that installs them without building anything, and the licences of what they
# carry. Built on the oldest Ubuntu the release supports, so that it runs on the later ones.
#
#   tools/bundle_linux.sh <output-folder>
#
# Writes <output-folder>/leaf-<version>-linux-<arch>.tar.gz and leaves the folder it was
# made from beside it.
set -Eeuo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
out=$(realpath -m -- "${1:?usage: tools/bundle_linux.sh <output-folder>}")
version=$(tr -d '[:space:]' < "$root/VERSION")
name="leaf-$version-linux-$(uname -m)"
stage="$out/$name"
build="$out/.client-build"

[[ ! -e "$stage" ]] || { printf '%s already exists\n' "$stage" >&2; exit 1; }
mkdir -p "$stage/bin" "$stage/licenses"

cargo build --locked --release --manifest-path "$root/server/Cargo.toml"
install -m 0755 "$root/server/target/release/leaf-server" "$stage/bin/leaf-server"

cmake -S "$root/desktop" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    ${CMAKE_CXX_COMPILER_LAUNCHER:+-DCMAKE_CXX_COMPILER_LAUNCHER="$CMAKE_CXX_COMPILER_LAUNCHER"}
cmake --build "$build" --target leaf-desktop
# Installed under a prefix of its own: install.sh copies this tree into /usr/local.
cmake --install "$build" --prefix "$stage/client" --strip

# What the installer reads besides itself.
install -m 0755 "$root/install.sh" "$stage/install.sh"
install -m 0644 "$root/VERSION" "$root/LICENSE" "$root/THIRD-PARTY-NOTICES.md" "$root/README.md" "$stage/"
install -D -m 0644 "$root/packaging/ubuntu/client-runtime.txt" "$stage/packaging/ubuntu/client-runtime.txt"

# The licences the notices point at, gathered in one place.
install -m 0644 "$root/assets/fonts/OFL-Inter.txt" "$root/assets/fonts/OFL-BarlowCondensed.txt" \
    "$root/desktop/qml/assets/icons/Apache-2.0-Material-Symbols.txt" \
    "$root/desktop/qml/assets/icons/MIT-Tabler.txt" "$stage/licenses/"
install -m 0644 "$root/desktop/third_party/qrcodegen/LICENSE" "$stage/licenses/MIT-qrcodegen.txt"
python3 "$root/tools/crate_licenses.py" "$stage/licenses/server-crates"

# Each program says the version it was built as: a bundle whose binaries disagree with its
# name is refused here rather than found out on someone's machine.
[[ "$("$stage/bin/leaf-server" --version)" == "leaf-server $version" ]] \
    || { printf 'leaf-server does not report %s\n' "$version" >&2; exit 1; }
[[ "$("$stage/client/bin/leaf-desktop" --version)" == "leaf-desktop $version" ]] \
    || { printf 'leaf-desktop does not report %s\n' "$version" >&2; exit 1; }

# The same sources give the same archive: fixed order, owner and dates.
epoch=${SOURCE_DATE_EPOCH:-$(git -C "$root" log -1 --format=%ct 2>/dev/null || date +%s)}
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime="@$epoch" \
    -C "$out" -czf "$out/$name.tar.gz" "$name"
printf '%s\n' "$out/$name.tar.gz"
