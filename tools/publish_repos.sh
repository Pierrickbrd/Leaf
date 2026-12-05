#!/usr/bin/env bash
# Adds a release's packages to the signed repositories served from GitHub Pages, so that a
# machine that installed Leaf once updates it with the rest of the system.
#
#   LEAF_GPG_KEY=<fingerprint> tools/publish_repos.sh <site> <packages>
#
# <site> is the Pages tree as it stands (the `gh-pages` branch, checked out), and is changed
# in place; <packages> holds what the release built: `*.deb`, `*.rpm`, `leaf-*.flatpak`. The
# key is already in gpg's keyring, without a passphrase: the release imports it from a secret.
#
#   leaf.asc             the public key, which every repository below is checked against
#   apt/                 `deb [signed-by=…] <pages>/apt stable main`, amd64 and arm64
#   rpm/<arch>/          dnf and zypper, packages and metadata both signed; rpm/leaf.repo
#   flatpak/repo/        an OSTree repository; flatpak/leaf.flatpakrepo and .flatpakref
#
# Pages has a ceiling on size, and a repository nobody prunes reaches it: only the last
# LEAF_KEEP versions of each package are kept (3 by default), and as many Flatpak commits.
set -Eeuo pipefail

site=$(realpath -m -- "${1:?usage: tools/publish_repos.sh <site> <packages>}")
packages=$(realpath -- "${2:?usage: tools/publish_repos.sh <site> <packages>}")
key=${LEAF_GPG_KEY:?LEAF_GPG_KEY names the signing key}
keep=${LEAF_KEEP:-3}
pages=${LEAF_PAGES_URL:-https://pierrickbrd.github.io/Leaf}
app=io.github.pierrickbrd.Leaf
branch=${LEAF_FLATPAK_BRANCH:-master}

mkdir -p "$site"
gpg --batch --armor --export "$key" > "$site/leaf.asc"
[[ -s "$site/leaf.asc" ]] || { printf 'no public key for %s\n' "$key" >&2; exit 1; }
sign=(gpg --batch --yes --pinentry-mode loopback --local-user "$key")

# The files of `folder` matching `pattern`, oldest version first, past the newest `keep`
# for each name and architecture: what pruning removes. A version is whatever sorts after the
# name, the way `sort -V` reads `1.0.10` after `1.0.9`.
beyond_the_last() {
    local folder=$1 pattern=$2
    find "$folder" -maxdepth 1 -name "$pattern" -printf '%f\n' | sort -V | awk -v keep="$keep" '
        {
            # leaf-server_1.0.0_amd64.deb → leaf-server amd64 ; leaf-server-1.0.0-1.x86_64.rpm → leaf-server x86_64
            name = $0; sub(/[_-][0-9][0-9.]*([-_].*)?$/, "", name)
            arch = $0
            if (sub(/\.rpm$/, "", arch)) sub(/.*\./, "", arch)
            else { sub(/\.deb$/, "", arch); sub(/.*_/, "", arch) }
            group = name " " arch
            files[group] = files[group] " " $0
            count[group]++
        }
        END {
            for (group in files) {
                n = split(substr(files[group], 2), each, " ")
                for (i = 1; i <= n - keep; i++) print each[i]
            }
        }'
}

publish_apt() {
    local apt=$site/apt
    compgen -G "$packages/*.deb" >/dev/null || return 0
    mkdir -p "$apt/pool"
    cp -- "$packages"/*.deb "$apt/pool/"
    beyond_the_last "$apt/pool" '*.deb' | while read -r old; do rm -f -- "$apt/pool/$old"; done

    rm -rf -- "$apt/dists"
    local arch
    for arch in amd64 arm64; do
        mkdir -p "$apt/dists/stable/main/binary-$arch"
        (cd "$apt" && apt-ftparchive --arch "$arch" packages pool) \
            > "$apt/dists/stable/main/binary-$arch/Packages"
        gzip -9nk "$apt/dists/stable/main/binary-$arch/Packages"
    done
    (cd "$apt/dists/stable" && apt-ftparchive \
        -o APT::FTPArchive::Release::Origin=Leaf \
        -o APT::FTPArchive::Release::Label=Leaf \
        -o APT::FTPArchive::Release::Suite=stable \
        -o APT::FTPArchive::Release::Codename=stable \
        -o APT::FTPArchive::Release::Architectures="amd64 arm64" \
        -o APT::FTPArchive::Release::Components=main \
        release .) > "$site/Release.tmp"
    mv -- "$site/Release.tmp" "$apt/dists/stable/Release"
    "${sign[@]}" --clearsign -o "$apt/dists/stable/InRelease" "$apt/dists/stable/Release"
    "${sign[@]}" --armor --detach-sign -o "$apt/dists/stable/Release.gpg" "$apt/dists/stable/Release"
}

publish_rpm() {
    compgen -G "$packages/*.rpm" >/dev/null || return 0
    local rpm arch folder
    for rpm in "$packages"/*.rpm; do
        arch=${rpm%.rpm}; arch=${arch##*.}
        mkdir -p "$site/rpm/$arch"
        cp -- "$rpm" "$site/rpm/$arch/"
        # The path given: Ubuntu's rpm looks for a `gpg` its own macros place elsewhere.
        rpmsign --define "_gpg_name $key" --define "__gpg $(command -v gpg)" \
            --addsign "$site/rpm/$arch/${rpm##*/}" >/dev/null
    done
    for folder in "$site"/rpm/*/; do
        beyond_the_last "$folder" '*.rpm' | while read -r old; do rm -f -- "$folder/$old"; done
        createrepo_c --quiet --update "$folder"
        "${sign[@]}" --armor --detach-sign -o "$folder/repodata/repomd.xml.asc" \
            "$folder/repodata/repomd.xml"
    done
    cat > "$site/rpm/leaf.repo" <<EOF
[leaf]
name=Leaf
baseurl=$pages/rpm/\$basearch
enabled=1
gpgcheck=1
repo_gpgcheck=1
gpgkey=$pages/leaf.asc
EOF
}

publish_flatpak() {
    compgen -G "$packages/leaf-*.flatpak" >/dev/null || return 0
    local repo=$site/flatpak/repo bundle armoured
    mkdir -p "$site/flatpak"
    [[ -d "$repo" ]] || ostree init --mode=archive-z2 --repo="$repo"
    # The repository comes back from the Pages branch, and git keeps no empty folder: the ones
    # `ostree init` made are gone, and `build-update-repo` stops on the first it cannot open
    # (`opendir(refs/remotes)`). That took the 1.0.1 repositories down after 1.0.0's, which was
    # built on a fresh repository and had every folder.
    mkdir -p "$repo"/{tmp,extensions,state,refs/remotes,refs/mirrors}
    for bundle in "$packages"/leaf-*.flatpak; do
        flatpak build-import-bundle --gpg-sign="$key" "$repo" "$bundle"
    done
    flatpak build-update-repo --gpg-sign="$key" --generate-static-deltas \
        --prune --prune-depth="$keep" --title=Leaf "$repo"
    armoured=$(gpg --batch --export "$key" | base64 -w0)
    cat > "$site/flatpak/leaf.flatpakrepo" <<EOF
[Flatpak Repo]
Title=Leaf
Url=$pages/flatpak/repo/
Homepage=https://github.com/Pierrickbrd/Leaf
GPGKey=$armoured
EOF
    cat > "$site/flatpak/$app.flatpakref" <<EOF
[Flatpak Ref]
Name=$app
Branch=$branch
Title=Leaf
Url=$pages/flatpak/repo/
RuntimeRepo=https://dl.flathub.org/repo/flathub.flatpakrepo
IsRuntime=false
GPGKey=$armoured
EOF
}

publish_apt
publish_rpm
publish_flatpak
# Pages runs Jekyll otherwise, which leaves out every folder whose name starts with `_`.
touch "$site/.nojekyll"
printf '%s\n' "$site"
