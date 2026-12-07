# Running a server

The server's commands, its configuration, and what to back up.

```bash
cd server && cargo build --release

LEAF_LIBRARY=/path/to/library ./target/release/leaf-server scan
LEAF_LIBRARY=/path/to/library ./target/release/leaf-server serve
```

`scan` analyses and exits with a report naming every folder it could not classify, every
required field missing and every file whose declared identity disagrees with where it sits.
It refuses nothing — it only stops pretending it found what it did not. `--no-dimensions`
skips measuring every page, which is most of a scan's cost.

`serve` scans in the background, so the server answers from its first second rather than
after the whole library has been read. `POST /scan` answers at once and `GET /scan` says
where it has got to. Nothing here is a durable queue: a scan lost to a restart costs
nothing, because the index is rebuildable from the files.

The binary depends only on `libc`, `libm`, `libgcc_s` and the linker — SQLite is compiled
in, so there is no runtime and no system library to install.

## Configuration

| Variable | Default | |
|---|---|---|
| `LEAF_LIBRARY` | `library` | the library folder, read and written |
| `LEAF_INBOX` | `../inbox` | transfers in flight — **same filesystem as the library** |
| `LEAF_CACHE` | `../cache` | resized pages, disposable |
| `LEAF_PERSONAL` | `../personal` | where each personal library keeps its sealed files, one folder per profile; copying it is a backup that opens with the password or the recovery key and with nothing else |
| `LEAF_SEALED` | `../sealed` | where the common library's sealed objects are once `library encrypt` has been run: the objects, `keys.leaf` beside them, and in `inbox/` what an import has received and the journals; copying it is a backup that opens with the recovery key |
| `LEAF_SEALED_CACHE_ON_DISK` | off | `1`, `true` or `yes`: where the system has no memory-backed folder (`/dev/shm`), keep a sealed library's rendered pages (its images, in the clear) in the temporary folder on the disk. Off, the common library is not started sealed and a personal library is not opened (503) |
| `LEAF_DB` | `data/leaf.sqlite` | the index **and** the devices and reading progress — back it up |
| `LEAF_KEYS` | none | `desktop:secret:read,import,delete  phone:secret:read` — rights are `read`, `import`, `delete` (`delete` erases from the disk, apart from `import`; a key written without it cannot), `read` when none is written; 16 characters minimum; a secret may itself contain `:`; optional now that devices link themselves, and the keys already there keep working. A secret under 16 characters stops the start; a line that has no name or no secret is skipped, and the start is refused only when no line is usable |
| `LEAF_HOST` · `LEAF_PORT` | `127.0.0.1` · `8081` | anywhere but the loopback, Leaf speaks https. A port that is not a number is ignored, the default is used and the startup log says so |
| `LEAF_PUBLIC_URL` | none | the address devices type to reach Leaf, behind a proxy or a tunnel as much as directly — what `device add` puts in its link |
| `LEAF_DROP` | none | a folder shared with an application on the same machine |
| `LEAF_MAX_UPLOAD_MB` | `2048` | ceiling on a single file, both upload paths. Not a number: ignored, the default is used and the startup log says so. `0` refuses every upload; more than `1048576` (one tebibyte) is taken for a typo: ignored, the default is used and the startup log says so |
| `LEAF_TRUST_PROXY` | off | read `X-Forwarded-For` — only behind **exactly one** proxy that sets it |
| `LEAF_TLS_CERT` · `_KEY` · `_HOSTS` | `tls/leaf.crt` · `tls/leaf.key` beside `LEAF_DB`, off the loopback | the certificate Leaf serves with — two PEM files, generated if the certificate is not there |
| `LEAF_IMAGE_QUALITY` | `0.75` | quality of resized pages, which are lossy WebP; `LEAF_JPEG_QUALITY` is ignored, and said so at startup |
| `LEAF_MAX_CACHE_MB` | `4096` | ceiling on resized pages, oldest read go first. Not a number, or more than `1048576`: the default is used |
| `LEAF_NO_SCAN` | | skip the scan on start. Set at all disables it, whatever the value: `0` and an empty value too (unset it to scan) |
| `LEAF_LOG` | `info` | the log filter, in `tracing` syntax (`warn`, `leaf_server=debug`) |
| `LEAF_ENV_FILE` | `/etc/leaf/server.env` | the file the device, profile and library commands read their settings from |
| `LEAF_UPDATE_CHECK` | on | once a day, ask GitHub which release is the latest — the request carries the server's version and nothing else; `off` never asks. A newer release is said to the principal profile in Settings › About |
| `LEAF_UPDATE_URL` | the latest release on GitHub | where that question goes, for a mirror: an address answering with a redirect to `…/v1.2.3` |

The inbox must sit on the same filesystem as the library: committing an import is a rename,
instant and atomic. On another volume it becomes a multi-gigabyte copy, and the server warns
at startup when it detects that.

**The database is no longer only an index.** It used to be rebuildable from the files and
nothing else; it now also holds the reading progress and the linked devices, which a rescan
cannot give back. Back up `LEAF_DB` (the folder that holds it, `tls/` included) the way you
back up the library.

It also remembers, for each archive an import rewrote, what it was made from: the size and
checksum of the file that was sent, and the rewrite it was asked for. That is only a memory
to compare against, so that the same folder announced again is recognised as already home —
and the same file announced with another `entry.json` is not. Leaf's own later writes into
such an archive (an edit, the stamp of a download) are followed; a change made by hand is
not, and makes the archive a replacement again. Losing it costs nothing but those archives
being sent again, and offered as replacements of the ones already there.

**A volume an import replaces is kept, and keeps its readers.** `POST /import/{id}/commit`
installs a file over a volume the library holds only where `replace` names it, and then
under the old file's name, so the volume stays the same one: every profile's place, its
read marks and the date it arrived survive, a place past the end of a shorter file coming
back to its last page. `reset` names the volumes the asking profile starts again from the
first page — only that profile. The old file is linked under `replaced/<id>/` in the inbox
and the commit answers where (`replaced`); the index records it too. A volume the index has
not read yet is not replaced — there would be no record of it — and stays pending until the
next scan. Abandoning a session cut in the middle of a replacement finishes it if the new file
is already in place and undoes it if the old one still is; if another import or another hand
replaced the volume in between, nothing is touched and the copy set aside stays under
`replaced/<id>/`, with no record in the index. Nothing lists, restores or empties that
folder.
