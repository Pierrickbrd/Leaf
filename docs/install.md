# Installing

Every way Leaf is installed, and every option of `install.sh`.

- [Debian, Ubuntu, Fedora, openSUSE: `install.sh`](#debian-ubuntu-fedora-opensuse-installsh)
- [The application with Flatpak](#the-application-with-flatpak)
- [The server with Docker](#the-server-with-docker)
- [The server as one static binary](#the-server-as-one-static-binary)
- [Windows](#windows)
- [Android](#android)
- [Updates](#updates)

## Debian, Ubuntu, Fedora, openSUSE: `install.sh`

On Debian 12, Ubuntu 22.04, Fedora, openSUSE or later, x86-64 or ARM64, install the server,
the client, or both with one command. No checkout is required:

```bash
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) server
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) client
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) all
```

The command downloads the latest published release into a temporary directory — the
packages `leaf-server_<version>_<arch>.deb` or `leaf-server-<version>-1.<arch>.rpm`,
`leaf-desktop_<version>_amd64.deb`, the public key `leaf.asc` and the installer that goes
with them — checks each file against the release's `SHA256SUMS` and refuses it on any
difference, installs the selected component's package with `apt`, `dnf` or `zypper`, and
removes the download afterwards. Nothing is compiled: the server is one static binary that
needs nothing, and what the application needs comes from Ubuntu's own archive, named in its
package's dependencies (the libraries it links and the Qt plugins and QML modules of
[`packaging/ubuntu/client-runtime.txt`](../packaging/ubuntu/client-runtime.txt)). The
programs go where packages put them, `/usr/bin/leaf-server` and `/usr/bin/leaf-desktop`; the
installer itself is kept as `/usr/local/bin/leaf-install`. An installation made before the
packages, in `/usr/local`, is removed as the package replaces it.

The server command asks for the public address of the server, the one devices type to reach
it (through a proxy or a tunnel as much as directly; leave it empty if you do not know it
yet), writes it as `LEAF_PUBLIC_URL`
in `/etc/leaf/server.env` (mode `0600`), starts the service and ends with a first
`leaf://` link and its QR code, made by `leaf-server device add`: open it on the device to
link, or type its code there. It is valid ten minutes, once; run
`sudo leaf-server device add` again for the next device. On `127.0.0.1` without a public
address there is no link to give, and the command says so. No key is written into
`LEAF_KEYS` any more; the keys already there keep working.

**The repository.** The key that came with the release, checked against its sums, is
installed as `/etc/apt/keyrings/leaf.asc` with the source
`/etc/apt/sources.list.d/leaf.sources`, or as `/etc/pki/rpm-gpg/RPM-GPG-KEY-leaf` with
`/etc/yum.repos.d/leaf.repo` (dnf) or `/etc/zypp/repos.d/leaf.repo` (zypper). The repository,
<https://pierrickbrd.github.io/Leaf>, signs its lists and its packages with that key; `apt
upgrade`, `dnf upgrade` and `zypper update` bring each later release from it. Packages handed
over with `--packages` or built from a checkout register nothing: nothing says they are the
release's.

The client command asks for nothing: the client opens on its own screen, from which it is
linked to a library, and opens `leaf://` links. `--address` and `--key-file` still write
`~/.config/Leaf/leaf.conf` (mode `0600`) for the scripts that pass them. Its package is built
for Ubuntu 24.04 and later on x86-64; on Fedora and openSUSE the command refuses and gives
the Flatpak one.

**A client and a server on one machine link themselves**, with no code, in whichever order
they are installed: `all`, `client` where the server already is, or `server` (and `update
server`) where the client already is. The installer knows what is installed from the
packages — `leaf-server` with the unit it wrote for it, `leaf-desktop` — and enrolls the
client of the person running it, its key in `~/.config/Leaf/leaf.conf`. Only for a server on the loopback, which
that client reaches at `http://127.0.0.1` with no certificate to pin; a server on the
network is linked from the link `device add` prints. A client that already holds a key keeps
it, one that linked itself from its own screen is left alone, and a run that fails after
enrolling takes the device back.

**Where the library goes.** `--library` chooses it. Without the option the server command
asks at a terminal and otherwise takes `/srv/leaf/library`; an update keeps the one already
installed. Its inbox and drop folders are created beside it, in the same parent. Paths under
`/home`, `/root` and `/run/user` are refused: the service cannot see them, and a library it
cannot see is an empty one, whose scan would prune the reading progress. Every folder above
the library must belong to root alone, with no group write and no ACL granting write:
root creates and shares folders there, and any other account able to write in it could
swap one for a link first. On a disk mounted as a person's, `sudo chown root:root` the
mount point, or put the library elsewhere.

**Which account runs it.** A new installation runs the server as `leaf`, a system account
created on the spot with no password, no shell and no home, so that a flaw in the server
reaches the library and nothing else the machine holds. `--user` names another account. An
update keeps the account the installed service already runs as.

**Sharing the files with a person.** `--share-with alice` adds `alice` to the `leaf` group
and gives the folders the installer creates an ACL, the default one included, so that what
she copies in and what the server writes stay writable by both. It covers the library
files, not the index nor the keys. `all` shares with the person running it. The installer
never changes the permissions of a library that already exists: it prints the `chown` and
`setfacl` commands to run instead.

```bash
sudo ./install.sh server --library /data/comics/library --share-with alice
```

**Packages built elsewhere.** The release carries the packages already built. To install
ones built from the sources instead — another revision, say — build them where the toolchain
is and hand them over:

```bash
tools/build_debs.sh dist server
scp dist/leaf-server_*.deb server.example:/tmp/packages/
sudo ./install.sh server --packages /tmp/packages
```

The installer takes the one `leaf-server` package (or `leaf-desktop`, for the client) the
folder holds for this machine's architecture, and refuses a folder holding two.

The safe default listens only on `127.0.0.1`. For a remote server, bind Leaf to a private
network address reachable from the client; anywhere but the loopback Leaf speaks only
https, with a certificate whose fingerprint the link carries:

```bash
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) server --host 192.0.2.10
```

For a public hostname, put Leaf behind a TLS reverse proxy and give the public URL at the
question, or with `--address https://leaf.example.net`. An update adds `LEAF_PUBLIC_URL` to
an existing `server.env` only when the line is missing and there is a terminal to ask, or
the option gives it; it never rewrites the rest.

Leaf has one version for the two components, written in `VERSION`. The programs report
it, and so does the package manager:

```bash
leaf-server --version
leaf-desktop --version
dpkg-query --show leaf-server leaf-desktop     # or: rpm -q leaf-server
```

Each installation also provides `leaf-install`. Beside the system's own updates, it
downloads the latest published release, checks it the same way, and replaces only the
component installed on that machine:

```bash
leaf-install update server
leaf-install update client
leaf-install update all
```

From a source checkout, `./install.sh server`, `./install.sh client` and `./install.sh all`
build the packages they install from that checkout instead (`tools/build_debs.sh`), which
needs Rust for the server, the packages of
[`packaging/ubuntu/client-build.txt`](../packaging/ubuntu/client-build.txt) for the client,
and `dpkg-dev`. `LEAF_INSTALL_REF=<branch or tag>` makes the one-command install fetch and build
the sources of that revision rather than the release. Release notes are kept in
[`CHANGELOG.md`](../CHANGELOG.md).

## The application with Flatpak

On any Linux with Flatpak — and on ARM64, where there is no Debian package of the
application — install it from Leaf's own repository:

```bash
flatpak install --from https://pierrickbrd.github.io/Leaf/flatpak/io.github.pierrickbrd.Leaf.flatpakref
```

The reference adds Leaf's repository as a remote, signed with the same key as the packages,
and the KDE runtime the application needs comes from Flathub. `flatpak update` brings each later release. Each release
also carries the bundles `leaf-<version>-x86_64.flatpak` and `leaf-<version>-aarch64.flatpak`,
for a machine with no network: `flatpak install ./leaf-<version>-x86_64.flatpak`.

## The server with Docker

The image `ghcr.io/pierrickbrd/leaf-server` holds the same static binary as the packages, for
x86-64 and ARM64, tagged with each version (`1.0.0`), its minor (`1.0`), its major (`1`) and
`latest`. [`packaging/docker/compose.yaml`](../packaging/docker/compose.yaml) runs it:

```bash
mkdir leaf && cd leaf
curl -fsSLO https://raw.githubusercontent.com/Pierrickbrd/Leaf/main/packaging/docker/compose.yaml
mkdir library data && sudo chown 1000:1000 library data
docker compose up -d
docker compose exec leaf leaf-server device add --address https://leaf.example.net
```

The server runs as uid 1000 and keeps everything it writes in `data/`: the index, the cache,
the keys and the personal libraries. It answers on port 8081 in https, with its own
certificate, whose fingerprint the link `device add` prints carries; set `LEAF_PUBLIC_URL` in
`compose.yaml` to the address devices type. `shm_size` gives the pages of a personal library
the memory they are rendered in. `docker compose pull && docker compose up -d` updates to the
latest release of the tag the file names.

The library and `data/` are two mounts, and a rename does not cross a mount point even when both
come from one disk: the inbox is in `data/`, so committing an import **copies** each volume into
the library rather than renaming it, as it does when the two folders are not on one filesystem
([docs/server.md](server.md)). That costs time and a second copy of the file while it lands, and
nothing else. To keep the rename, mount one folder holding both and name the folders in the
environment (`LEAF_LIBRARY=/srv/library`, `LEAF_INBOX=/srv/inbox` under one `/srv` mount).

## The server as one static binary

Every release carries the server linked statically, `leaf-server-<version>-linux-x86_64` and
`leaf-server-<version>-linux-aarch64`: one file that runs on any Linux, with nothing to
install beside it. Check it against `SHA256SUMS`, put it on the `PATH`, and run it with its
settings in the environment ([docs/server.md](server.md) lists them):

```bash
sudo install -m 0755 leaf-server-<version>-linux-x86_64 /usr/local/bin/leaf-server
LEAF_LIBRARY=/srv/leaf/library leaf-server serve
```

Starting it at boot, the account it runs as and the folders it may write are left to the
machine; `install.sh` does all three on the systems it knows. Updating is replacing the file.

## Windows

**The application.** `Leaf-<version>-windows-x64.exe` installs it for the current user,
without administrator rights, registers `leaf://` links, and keeps its settings in
`%LOCALAPPDATA%\Leaf\leaf.conf`, which is refused when the file's access list names any
account but yours, the system and the administrators — the Windows form of the mode `0600`
above. Notifications are the icon of the notification area, and the light or dark theme
follows the one Windows has chosen.

**The server.** `Leaf-Server-<version>-windows-x64.exe`, run as an administrator, asks where
the library goes (by default in `%ProgramData%\Leaf\library`), the port and the public address
(empty, or starting with `https://`), and whether the firewall opens that port to the
network — a question asked on a first installation only. It installs the program in `%ProgramFiles%\Leaf Server`, adds it to the
`PATH` for the administration commands, and registers the service `Leaf`, started at boot and
restarted when it stops on an error. Its settings are `%ProgramData%\Leaf\server.env`, written
once and kept by every update; `%ProgramData%\Leaf`, which holds the index, the keys, the cache,
the inbox and the drop folder and, in `personal` and `sealed`, the personal libraries and the
sealed common library, is closed to everybody but the system and the administrators. The
service runs as the system: a library chosen in a folder every local user can write to would
let any of them plant a link that the service then follows with the system's rights. In an
administrator's terminal:

```powershell
leaf-server device add --address https://leaf.example.net
```

Windows has no folder in memory for the pages of a sealed library, so the installer sets
`LEAF_SEALED_CACHE_ON_DISK=1`: they are rendered in the temporary folder on the disk. The
uninstaller stops the service and waits for it, removes it and the program, takes its folder
out of the `PATH`, and leaves the library and `%ProgramData%\Leaf`.

Neither installer is signed: Windows SmartScreen warns on the first run (« More info », then
« Run anyway »).

## Android

`Leaf-<version>-android.apk`, on each release, for Android 12 and later. Opening the file
asks once for the permission to install applications from the source it was opened from.
The APK is signed with the project's key, and the application checks the next one against
the release's `SHA256SUMS` before it hands it to the system; Android refuses an update
signed with another key. The application needs a server to talk to and has none of its own:
link it with a code from `leaf-server device add`, as any other device.

## Updates

Each way of installing updates the way the system it is on updates:

| Installed with | Updated by |
|---|---|
| `install.sh` | `apt upgrade`, `dnf upgrade`, `zypper update`; or `leaf-install update` |
| Flatpak | `flatpak update` |
| Docker | `docker compose pull && docker compose up -d` |
| Windows, the application | Settings › About, « Install » |
| Android | Settings › About, « Install » — the APK of the release, checked against `SHA256SUMS` |
| Windows, the server | the new release's installer, run over the old one |
| The static binary | replacing the file |

**The notice.** The application asks GitHub which release is the latest when Settings › About
opens, and says so there when a later one is out, with how it arrives on that system. On
Windows it also offers to install it: it downloads the release's installer and `SHA256SUMS`,
refuses an installer whose sum differs, runs it silently and reopens once it is done. The
server asks once a day and says a later release to its principal profile, in the same
screen. Neither sends anything but the request itself; it reads the address GitHub redirects
`/releases/latest` to, which names the version.

| Variable | For | |
|---|---|---|
| `LEAF_UPDATE_CHECK` | the server and the application | `off`, `0`, `false` or `no`: never ask |
| `LEAF_UPDATE_URL` | the server and the application | ask this address instead of `https://github.com/Pierrickbrd/Leaf/releases/latest` — a mirror, or a test |

**One API at a time.** Every answer of the server says the version of the API it speaks, in
the header `Leaf-Api`. An application that meets a server of another version refuses it and
says which of the two to update, rather than misreading what it is sent; linking a device to
such a server stops before its code is sent.

