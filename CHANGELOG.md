# Changelog

Every visible change to Leaf, by release. Leaf follows [Semantic Versioning](https://semver.org/):
the server, the application and the API share one version.

## 1.0.1 — 2026-12-03

The server, the application and the API are those of 1.0.0. What changed is how a release is
made.

### Installation

- The licences of the server's crates, carried by the `leaf-server` package, are gathered
  only inside the package being built.
- A release is published only once SonarCloud has passed the commit it is built from.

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

- One Linux binary with SQLite compiled in; the index is rebuilt from the files, while
  reading progress, profiles and devices are kept in the database.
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

### Application

- For Ubuntu and Windows, in French, English, German, Spanish, Italian, Dutch, Japanese and
  Portuguese (Brazil and Portugal).
- A shelf with search and filters, series pages with editions, arcs and what is missing.
- A reader for one page or two, left to right or right to left, and a continuous strip for
  webtoons, with automatic scrolling.
- An import that reads a folder before sending anything, proposes what each file is, and
  lets every title, number, credit and arc be corrected.
- Light and dark themes, which follow the system's on Windows, and keyboard navigation
  throughout.

### Installation

- Debian packages for Ubuntu 24.04 or later, `leaf-server` and `leaf-desktop`; the
  application installs alone like any package, with `apt`.
- `install.sh server`, `client` or `all` downloads the packages of the latest release, checks
  them against `SHA256SUMS`, installs them with `apt` and builds nothing;
  `leaf-install update` brings an installation to the latest release.
- The server runs as a dedicated `leaf` account under a hardened systemd unit; `--share-with`
  gives a person access to the library files.
- A client and a server on the same machine link themselves.
- An unsigned installer for Windows, per user, without administrator rights.
