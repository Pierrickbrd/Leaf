# Installing

Every option of `install.sh`, for the server and the application.

On Ubuntu 24.04 or later, install the server, the client, or both with one command. No
checkout is required:

```bash
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) server
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) client
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) all
```

The command downloads the latest published release into a temporary directory — the
packages `leaf-server_<version>_amd64.deb` and `leaf-desktop_<version>_amd64.deb`, and the
installer that goes with them — checks each file against the release's `SHA256SUMS` and
refuses it on any difference, installs the selected component's package with `apt`, and
removes the download afterwards. Nothing is compiled: what the programs need comes from
Ubuntu's own archive, named in each package's dependencies (for the client, the libraries it
links and the Qt plugins and QML modules of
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

The client command asks for nothing: the client opens on its own screen, from which it is
linked to a library, and opens `leaf://` links. `--address` and `--key-file` still write
`~/.config/Leaf/leaf.conf` (mode `0600`) for the scripts that pass them.

**On Windows**, the client alone is an installer, `Leaf-<version>-windows-x64.exe`, attached
to each release. It installs for the current user, without administrator rights,
registers `leaf://` links, and keeps its settings in `%LOCALAPPDATA%\Leaf\leaf.conf`, which
is refused when the file's access list names any account but yours, the system and the
administrators — the Windows form of the mode `0600` above. The installer is not signed:
Windows SmartScreen warns on the first run (« Informations complémentaires », then « Exécuter
quand même »). The server is Linux's alone. Notifications are the icon of the notification
area, and the light or dark theme follows the one Windows has chosen.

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
dpkg-query --show leaf-server leaf-desktop
```

Each installation also provides `leaf-install`. An update downloads the latest published
release, checks it the same way, and replaces only the component installed on that
machine:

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
