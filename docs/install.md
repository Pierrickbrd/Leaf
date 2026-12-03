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
bundle `leaf-<version>-linux-x86_64.tar.gz`, with the server and the client already built —
checks it against the release's `SHA256SUMS` and refuses it on any difference, installs the
selected component, and removes the download afterwards. Nothing is compiled: the client's
libraries come from Ubuntu's own packages, listed in
[`packaging/ubuntu/client-runtime.txt`](../packaging/ubuntu/client-runtime.txt). The server
command asks for the public
address of the server, the one devices type to reach it (through a proxy or a tunnel as
much as directly; leave it empty if you do not know it yet), writes it as `LEAF_PUBLIC_URL`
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
server`) where the client already is. The installer knows what it installed by what it
wrote — `/usr/local/bin/leaf-server` and its unit for the server,
`/usr/local/share/leaf/client.version` for the client — and enrolls the client of the person
running it, its key in `~/.config/Leaf/leaf.conf`. Only for a server on the loopback, which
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

**A server built elsewhere.** The release carries the server already built. To install one
built from the sources instead — another revision, another architecture — build it where the
toolchain is and hand the binary over:

```bash
cd server && cargo build --release
scp target/release/leaf-server server.example:/tmp/
sudo ./install.sh server --binary /tmp/leaf-server
```

The installer checks that the file is a `leaf-server` and records the version it reports.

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

Leaf has one version for the two components, written in `VERSION`. The server and the
client record their installed versions separately and both expose them:

```bash
leaf-server --version
leaf-desktop --version
cat /usr/local/share/leaf/server.version
cat /usr/local/share/leaf/client.version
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
build what they install from that checkout instead, which needs Rust for the server and the
packages of [`packaging/ubuntu/client-build.txt`](../packaging/ubuntu/client-build.txt) for
the client. `LEAF_INSTALL_REF=<branch or tag>` makes the one-command install fetch and build
the sources of that revision rather than the release. Release notes are kept in
[`CHANGELOG.md`](../CHANGELOG.md).
