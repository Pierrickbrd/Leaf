# Changelog

Every visible change to Leaf, by release. Leaf follows [Semantic Versioning](https://semver.org/):
the server, the application and the API share one version.

## 1.1.0 — 2026-12-06

### Added

- The Android application, as an APK on each release, which checks for and installs the next
  one itself.
- Everything an action changes is updated by itself, on every device: a reading, a profile, a
  device linked or removed, a library scanned appear without being asked for, through
  `GET /changes`.
- AVIF pages are read: the server decodes them to resize them.
- A volume not yet opened says « Pas commencé » on the resume band.

### Changed

- A webtoon shows a percentage wherever a volume shows pages, and `/next` says each series' medium.
- The first opening of a series on the phone no longer stutters.

### Fixed

- A series' offer carries its own library, so a library changed meanwhile is not asked.

## 1.0.2 — 2026-12-06

### Added

- The server tells a device of a phone's kind from a computer's: it lets it see the list of
  the devices, keeps it from changing that list, and refuses it what writes the library.
- A restricted profile is given a birth month instead of a fixed age, and stops being
  restricted when it is old enough. The form asks for the month.
- A webtoon's chapter offers the next one for fifteen seconds at its foot, instead of six.

### Changed

- A personal library opens faster, and so does a series seen before: the page is drawn at
  once from what was seen, and its three lists are asked together.
- The server's commands and messages are in English, and an import may be a hundred files.

### Fixed

- A personal library answers its own search, reports its own scan and keeps what the scan
  finds, and what the archives of a personal library said is kept, sealed.
- A scan can be asked in a personal library, and any reader may ask for it.
- A webtoon is refused a reading direction by the server, which has none to give it.
- A root that cannot be read is never pruned from the index, and a root is checked through
  the same layer the scan reads it with.
- Closing the window from a personal library locks it on the server.
- The settings scroll to the control the keys reach.
- The note under the birth month, and the way the client compares a refused key, say what
  the server says.

## 1.0.1 — 2026-12-05

### Fixed

- A personal library on an installation made with the packages or `install.sh` was refused
  with an internal error: the folder its sealed files are kept in, beside the library, was
  never made. `install.sh` makes it, and the Debian and RPM packages make it when they are
  installed or upgraded, so an existing installation is repaired by the usual update.
- The step the packages run as root acts only in a folder nobody else can write in, and makes
  the folder without following a link.

## 1.0.0 — 2026-12-03

The first release.

### Library

- A library is universes, works and editions; an edition holds volumes and loose chapters,
  numbered by `number` and ordered by `position`, and arcs that are ranges of chapters.
- Metadata lives in `universe.json`, `work.json`, `edition.json` beside the archives and in
  `entry.json` inside each CBZ; `ComicInfo.xml` fills what they leave empty, so an untouched
  library is read as it is.
- The scan reports every folder it could not classify and every identity that disagrees with
  where its file sits, and refuses nothing.
- Universes carry named reading orders across their works.

### Server

- One program with SQLite compiled in, for Linux — a static binary that runs on any
  distribution, x86-64 and ARM64 — and for Windows, where it runs as a service. The index is
  rebuilt from the files, while reading progress, profiles and devices are kept in the
  database.
- Pages resized to the width asked, as WebP, cached; archives served whole for offline
  reading.
- Imports received from the application, checked before they reach the library: archives and
  cover images only.
- Profiles with their own progress, an optional age limit and an optional household code.
- Devices linked with a one-time code, a `leaf://` link and its QR code; each device keeps a
  key of its own, of which the server keeps a digest.
- https everywhere but the loopback, with a certificate the application pins; wrong keys
  throttled; silent connections cut.
- The common library can be sealed on disk (`leaf-server library encrypt`) and its key
  changed (`library rotate`); each profile can keep a personal library that opens with its
  own password.
- Once a day it asks GitHub which release is the latest, and says a later one to the
  principal profile (`LEAF_UPDATE_CHECK=off` never asks). Every answer names the version of
  the API it speaks, in the header `Leaf-Api`.

### Application

- For Linux and Windows, in French, English, German, Spanish, Italian, Dutch, Japanese and
  Portuguese (Brazil and Portugal).
- A shelf with search and filters, series pages with editions, arcs and what is missing.
- A reader for one page or two, left to right or right to left, and a continuous strip for
  webtoons, with automatic scrolling.
- An import that reads a folder before sending anything, proposes what each file is, and
  lets every title, number, credit and arc be corrected.
- Light and dark themes, which follow the system's on Windows, and keyboard navigation
  throughout.
- Settings › About says when a later release is out, and on Windows installs it; a server
  of another API is refused with the one of the two to update.

### Installation

- `install.sh server`, `client` or `all` installs on Debian 12, Ubuntu 22.04, Fedora,
  openSUSE and later, x86-64 and ARM64: it downloads the packages of the latest release,
  checks them against `SHA256SUMS`, installs them with `apt`, `dnf` or `zypper`, and
  registers Leaf's signed repository, from which the system's own updates bring the next
  release.
- The server as Debian and RPM packages, a static binary for any Linux, a container image
  (`ghcr.io/pierrickbrd/leaf-server`, with `compose.yaml`) and a Windows installer that sets
  it up as a service.
- The application as a Debian package for Ubuntu 24.04 or later, a Flatpak from Leaf's own
  repository for every Linux, and an unsigned Windows installer, per user, without
  administrator rights.
- The server runs as a dedicated `leaf` account under a hardened systemd unit; `--share-with`
  gives a person access to the library files.
- A client and a server on the same machine link themselves.
