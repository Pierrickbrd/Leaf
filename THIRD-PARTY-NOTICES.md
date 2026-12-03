# Third-party notices

Leaf's own code is under the licence in [LICENSE](LICENSE). The components below are not
Leaf's: each keeps its own licence, whose full text is in the repository beside it.

## In the source tree

| Component | Where | Licence | Text |
|---|---|---|---|
| Inter, by The Inter Project Authors | `assets/fonts/Inter_18pt-*.ttf` | SIL Open Font License 1.1 | `assets/fonts/OFL-Inter.txt` |
| Barlow Condensed, by The Barlow Project Authors | `assets/fonts/BarlowCondensed-*.ttf` | SIL Open Font License 1.1 | `assets/fonts/OFL-BarlowCondensed.txt` |
| Material Symbols Rounded, by Google | `desktop/qml/assets/icons/*.svg`, except `tabler-*` | Apache License 2.0 | `desktop/qml/assets/icons/Apache-2.0-Material-Symbols.txt` |
| Tabler Icons, by Paweł Kuna | `desktop/qml/assets/icons/tabler-*.svg` | MIT | `desktop/qml/assets/icons/MIT-Tabler.txt` |
| QR Code generator library, by Project Nayuki | `desktop/third_party/qrcodegen/` | MIT | `desktop/third_party/qrcodegen/LICENSE` |

The fonts and icons are compiled into the client's resources; the QR code library is
compiled into the client.

## Libraries the programs are built with

The server is linked statically with the Rust crates listed in `server/Cargo.lock`, each
under its own licence (mostly MIT, Apache-2.0, or both). The client is built with Qt 6
(LGPL-3.0), QtKeychain (BSD-3-Clause) and zlib (zlib licence), which it links dynamically.

## In a release

Each release carries the texts above beside the programs: on Linux, the packages install them
in `/usr/share/doc/leaf-desktop/` and `/usr/share/doc/leaf-server/`, with Leaf's own licence as
`copyright`. The `leaf-server` package adds `licenses/server-crates/`, one folder per crate
linked into the server with the licence files it ships, indexed in its `README.md`. The
Windows installer adds
`licenses/msys2/`, the licences of the libraries installed beside the client (Qt, the GCC
runtime, zlib, QtKeychain and what they depend on), named in `PACKAGES.txt`; on Linux those
libraries come from the distribution, under its own notices.
