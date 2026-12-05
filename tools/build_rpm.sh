#!/usr/bin/env bash
# Builds the server's RPM package, for Fedora, openSUSE and the distributions that install
# with dnf or zypper: the static binary, the documents and the same two hooks as the Debian
# package.
#
#   tools/build_rpm.sh <output-folder> <leaf-server>
#
# Writes <output-folder>/leaf-server-<version>-1.<arch>.rpm. The binary is the static one
# (musl) the Debian package and the other Linux carry, so the package requires nothing; the
# library, the account and the service are what install.sh asks and writes, as on Debian.
set -Eeuo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
out=$(realpath -m -- "${1:?usage: tools/build_rpm.sh <output-folder> <leaf-server>}")
binary=$(realpath -- "${2:?usage: tools/build_rpm.sh <output-folder> <leaf-server>}")
# LEAF_PACKAGE_VERSION gives the package another version than VERSION, and the binary is then
# not asked to agree: the way tools/updates_follow.sh makes the release after this one, to
# know that a machine with this one moves to it.
version=${LEAF_PACKAGE_VERSION:-$(tr -d '[:space:]' < "$root/VERSION")}
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git -C "$root" log -1 --format=%ct 2>/dev/null || date +%s)}

"$root/tools/is_static.sh" "$binary"
case "$(file -b -- "$binary")" in
    *x86-64*) arch=x86_64 ;;
    *aarch64*|*ARM\ aarch64*) arch=aarch64 ;;
    *) printf 'no RPM architecture for %s\n' "$binary" >&2; exit 1 ;;
esac
# Checked where it can run: a binary of the other architecture is checked on its own runner.
if [[ -z ${LEAF_PACKAGE_VERSION:-} ]] && said=$("$binary" --version 2>/dev/null) \
    && [[ "$said" != "leaf-server $version" ]]; then
    printf '%s reports %s, not %s\n' "$binary" "$said" "$version" >&2
    exit 1
fi

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work/SOURCES/licenses" "$out"
cp -- "$binary" "$work/SOURCES/leaf-server"
cp -- "$root/LICENSE" "$root/THIRD-PARTY-NOTICES.md" "$root/README.md" "$work/SOURCES/"
# The C library, linked in with the crates: its notice travels with every copy as theirs do.
cp -- "$root/packaging/licenses/musl.txt" "$work/SOURCES/licenses/"
# Run from inside the folder it writes, as the Debian package's build does.
mkdir -p "$work/SOURCES/licenses/server-crates"
(cd "$work/SOURCES/licenses/server-crates" && LEAF_TARGET="$arch-unknown-linux-musl" \
    python3 "$root/tools/crate_licenses.py")

cat > "$work/leaf-server.spec" <<EOF
Name:           leaf-server
Version:        $version
Release:        1
Summary:        Comics library server
License:        LicenseRef-Leaf
URL:            https://github.com/Pierrickbrd/Leaf
BuildArch:      $arch
AutoReqProv:    no

%description
The Leaf server reads a library of comics archives (CBZ), indexes it, and serves it to the
Leaf application: pages, reading progress, profiles and linked devices. Its library, account
and service are set up by install.sh, the installer attached to each release.

%install
install -D -m 0755 %{_sourcedir}/leaf-server %{buildroot}%{_bindir}/leaf-server
install -d -m 0755 %{buildroot}%{_docdir}/leaf-server
cp -a %{_sourcedir}/LICENSE %{_sourcedir}/THIRD-PARTY-NOTICES.md %{_sourcedir}/README.md \\
    %{_sourcedir}/licenses %{buildroot}%{_docdir}/leaf-server/

%files
%{_bindir}/leaf-server
%{_docdir}/leaf-server

# A newer server replacing the running one takes over at once; a server removed stops, and its
# service is disabled, as the Debian package does. The service is install.sh's: it may not exist.
%post
$(cat "$root/packaging/personal-folder.sh")
make_personal_folder
if [ "\$1" -ge 2 ] && [ -d /run/systemd/system ]; then
    systemctl try-restart leaf-server.service || :
fi

%preun
if [ "\$1" -eq 0 ] && [ -d /run/systemd/system ]; then
    systemctl disable --now leaf-server.service 2>/dev/null || :
fi
EOF

# Stripped already (release profile) and static: nothing for rpmbuild's own steps to do.
rpmbuild -bb --quiet \
    --define "_topdir $work" \
    --define "_build_id_links none" \
    --define "__strip /bin/true" \
    --define "debug_package %{nil}" \
    --define "use_source_date_epoch_as_buildtime 1" \
    --define "clamp_mtime_to_source_date_epoch 1" \
    "$work/leaf-server.spec"
cp -- "$work/RPMS/$arch/leaf-server-$version-1.$arch.rpm" "$out/"
printf '%s\n' "$out/leaf-server-$version-1.$arch.rpm"
