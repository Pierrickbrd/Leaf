# Leaf

Leaf is a reading server for a comics, manga and book library, and the desktop application
that reads from it. The server runs on a Linux machine beside your files; the application
runs on Ubuntu and Windows, and reads over your network or the internet.

It is built around one idea that most reading servers get wrong: a file is what you open, but
it is not what carries a number. *Volume 1* and *chapter 1* do not collide, a series can move
from volumes to loose chapters and back, and a chapter 45.5 reads between 45 and 46.

## What it does

- **Keeps your files as the truth.** Metadata lives in small JSON files beside your archives
  (and one inside each CBZ); the server's index can always be rebuilt from them. A library
  with only `ComicInfo.xml` files works as it is.
- **Universes, works and editions.** A universe groups works and holds reading orders across
  them; a work can have several editions — a perfect edition, a colour one, another
  language — each with its own volumes, chapters and arcs.
- **A reader for every kind of book.** One page or two side by side, left to right or right
  to left, and a continuous strip for webtoons, with automatic scrolling. Reading progress
  follows you from one device to another.
- **Import that reads before it writes.** Drop a folder: the application reads every
  archive, proposes what each one is, lets you correct titles, credits, numbers and arcs, and
  writes Leaf's files where they belong.
- **Profiles.** Several people on one library, each with their own progress, an age limit
  where wanted, and an optional code.
- **Devices linked with a code.** No password to type: the server prints a link and a QR
  code, the application opens it, and the device keeps its own key.
- **Private by design.** Off the local machine Leaf speaks only https, with a certificate the
  application pins. The common library can be sealed — encrypted on disk, opened by
  the linked devices — and each profile can keep a personal library that opens with its own
  password.
- **In nine languages.** French, English, German, Spanish, Italian, Dutch, Japanese, and
  Portuguese for Brazil and Portugal.

## Platforms

| | Server | Application |
|---|---|---|
| Debian 12 and later, Ubuntu 22.04 and later — x86-64, ARM64 | package | package on Ubuntu 24.04 and later (x86-64), Flatpak otherwise |
| Fedora, openSUSE — x86-64, ARM64 | package | Flatpak |
| Any other Linux — x86-64, ARM64 | one static binary, or the container image | Flatpak |
| Windows 10 and 11, x64 | installer, as a service | installer |

The Android application (Android 12 and later) is an APK on each release, which updates itself from there.

## Installing

Every release is on the [Releases page](https://github.com/Pierrickbrd/Leaf/releases), with
`SHA256SUMS`, the checksums of every file attached to it. [docs/install.md](docs/install.md)
has every option; what follows is the shortest way on each system.

### Debian, Ubuntu, Fedora, openSUSE

One command installs the server, the application, or both, from the latest release:

```bash
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) server
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) client
bash <(curl -fsSL https://github.com/Pierrickbrd/Leaf/releases/latest/download/install.sh) all
```

The installer downloads the packages, checks them against `SHA256SUMS`, installs them with
`apt`, `dnf` or `zypper`, and registers Leaf's signed repository: from then on the system's own
updates bring each new release. It asks for `sudo`.

- `server` asks where the library goes (`/srv/leaf/library` by default) and the address
  devices will use to reach it, starts the `leaf` service, and ends with a first link and its
  QR code to link a device.
- `client` installs the application's package on Ubuntu 24.04 and later (x86-64); elsewhere,
  the Flatpak below.
- `all` installs both, and links the application to the server on the same machine.

To remove Leaf: `sudo apt remove leaf-desktop leaf-server` (or `dnf remove`, `zypper remove`),
which stops and disables the service. The library, `/etc/leaf` and the index in
`/var/lib/leaf` stay where they are.

### The application with Flatpak

On any Linux with Flatpak, from Leaf's own repository, which `flatpak update` then follows:

```bash
flatpak install --from https://pierrickbrd.github.io/Leaf/flatpak/io.github.pierrickbrd.Leaf.flatpakref
```

### The server with Docker

The image `ghcr.io/pierrickbrd/leaf-server` is published for x86-64 and ARM64. Copy
[`packaging/docker/compose.yaml`](packaging/docker/compose.yaml) into a folder, then:

```bash
docker compose up -d
docker compose exec leaf leaf-server device add --address https://leaf.example.net
```

The tag `1` follows every 1.x release: `docker compose pull && docker compose up -d` updates.

### Windows

- **The application:** run `Leaf-<version>-windows-x64.exe`. It installs for your account
  alone, without administrator rights, and opens `leaf://` links.
- **The server:** run `Leaf-Server-<version>-windows-x64.exe` as an administrator. It asks
  where the library goes and on which port it answers, installs the `Leaf` service, and keeps
  its settings in `%ProgramData%\Leaf\server.env`.

Neither installer is signed, so Windows SmartScreen warns on the first run: choose « More
info », then « Run anyway ».

### Staying up to date

| Installed with | Updated by |
|---|---|
| `install.sh` (apt, dnf, zypper) | the system's updates; `leaf-install update` also works |
| Flatpak | `flatpak update` |
| Docker | `docker compose pull && docker compose up -d` |
| Windows, the application | Settings › About, « Install », which checks and runs the new installer |
| Windows, the server | the new release's installer, run over the old one; the settings stay |
| The static binary | replacing the file |

The application says in Settings › About when a later release is out, and so does the server
there, to its principal profile. Both ask GitHub which release is the latest, nothing else;
`LEAF_UPDATE_CHECK=off` stops them asking.

### Checking a download

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

On Windows, `Get-FileHash .\Leaf-<version>-windows-x64.exe` prints the value to compare with
the line of `SHA256SUMS` that names the file.

## Getting started

1. Install the server on the machine that holds the files, and put a few CBZ archives in the
   library folder, one folder per series.
2. The server scans the library as it starts, and again on demand.
3. Install the application, open the link the server printed (or type its code), and read.

To link another device later, run `sudo leaf-server device add` on the server, or use
« Relier un autre appareil » in the application.

## Documentation

| | |
|---|---|
| [The library on disk](docs/library-format.md) | the model, every file Leaf reads and writes, and how folders are understood |
| [Installing](docs/install.md) | every option of `install.sh`: where the library goes, which account runs it, sharing, updates |
| [Running a server](docs/server.md) | the server's commands and every configuration variable |
| [Security](docs/security.md) | linking, https, sealed and personal libraries, running behind a proxy |
| [The API](docs/api.md) | the routes, profiles and keys; the contract is [contract/openapi.yaml](contract/openapi.yaml) |
| [Behaviour worth knowing](docs/behaviour.md) | the rules that surprise people, and why |
| [Changelog](CHANGELOG.md) | what changed in each release |
| [Contributing](CONTRIBUTING.md) | building from source, the tests, and how a release is made |

## Reporting a problem

Open an [issue](https://github.com/Pierrickbrd/Leaf/issues) with the version
(`leaf-server --version`, `leaf-desktop --version`), the platform, and what you did. For a
security problem, do not open a public issue: see [SECURITY.md](SECURITY.md).

## Licence

Copyright © 2026 Pierrick Breaud. Leaf is free to install and to use, from the releases
published here. Its source code is published for reading only: it may not be copied,
modified or reused, and the releases may not be redistributed. See [LICENSE](LICENSE). The fonts,
icons and libraries Leaf is built with keep their own licences, listed in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
