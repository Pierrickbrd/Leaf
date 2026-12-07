# The API

The contract lives in [contract/openapi.yaml](../contract/openapi.yaml): every route, every
shape, and what each one means. The summary below is the shape of it.

```
GET    /health                        answers without a key, and says what it is
POST   /link                          answers without a key: a code becomes a device's key
POST   /link/codes  ·  GET/DELETE /link/codes/{id}   make, follow or withdraw a code
PATCH  /device  ·  DELETE /device     the calling device renames itself, or leaves
GET    /profiles  ·  POST             who reads, and where this device sits; add a profile
PUT    /profiles/active               read as another profile on this device
PUT    /profiles/code  ·  DELETE      make, change or remove the one code
POST   /profiles/code/recovery      draw the recovery code, shown once (principal)
POST   /profiles/code/recover       a new code from the recovery code, from any device
PATCH  /profiles/{id}  ·  DELETE      change a profile, or delete it and its progress
GET    /profile/reading  ·  PUT       this profile's reading preferences, kept for the client
GET    /profile/export                this profile's shelf and places, as a JSON file to keep
GET    /devices                       every linked device and the profile it sits on
PATCH  /devices/{id}  ·  DELETE       seat a device on a profile, or remove it
GET    /libraries                     the libraries this caller may open (`X-Leaf-Library` names one)
POST   /libraries/common/unlock       open the sealed common library with its recovery key
POST   /libraries/personal  ·  /unlock  ·  /lock  ·  /recover
                                      make, open, close, or recover the personal library
PUT    /libraries/personal/password  ·  /color   its password, its colour
DELETE /libraries/personal/{profileId}   delete a profile's personal library
GET    /series                        a "series" is an edition
GET    /series?author=&artist=&genre=&medium=&status=&universe=&language=&publisher=&read=
                                      repeat a parameter to widen, add another to narrow
GET    /series?work=                  the other editions of this one
GET    /series?sort=&page=&size=      name | added | updated | volumes · 100 by default,
                                      size=0 for all; `total` always says how many match
GET    /filters                       the values worth offering, each with its count
GET    /universes  ·  /universes/{id}/orders   the universes, and the named ways through one
GET    /format                        the rules of the on-disk format, as the server applies them
GET    /series/{id}/entries           volumes and loose chapters, in reading order
GET    /series/{id}/chapters          the whole sequence, whatever the materialisation
GET    /series/{id}/arcs
GET    /series/{id}/cover?width=  ·  PUT an image  ·  DELETE back to the default (edit)
GET    /entries/{id}/chapters         a volume's markers
GET    /entries/{id}/pages
GET    /entries/{id}/pages/{number}?width=
GET    /entries/{id}/cover?width=  ·  PUT an image  ·  DELETE back to the default (edit)
GET    /entries/{id}/file             the original, stamped with its identity
GET    /series/{id}/folders           the folders with their sidecars, and the files a copy carries
GET    /series/{id}/files/{index}     one of those files, streamed (volumes stamped as above)
GET    /entries/{id}/progress   ·  PATCH  ·  DELETE
GET    /series/{id}/progress  ·  PATCH  ·  DELETE   every entry of a series, or all read / unread
PUT    /series/{id}/reading-direction this profile's choice of direction, null for the default
GET    /next                          what you are reading, then what follows it (each line says its series' `seriesMedium`)
GET    /changes?since=&wait=          held open until something a screen shows has changed (counters, not contents)
GET    /search?q=&kind=&limit=        ranked, accents folded, half-typed words match
GET    /scan                          where a running scan has got to
PATCH  /series/{id}  ·  /series/{id}/arcs  ·  /entries/{id}
DELETE /series/{id}  ·  /entries/{id}   take an edition, or one file, off the disk (`delete` right; no trash)
POST   /entries                       drop a file, the server proposes a destination
POST   /preflight                     hold a place and hear the proposal, before any byte
GET    /intake  ·  /intake/{id}       what waits for a decision; how much of one the server holds
DELETE /intake/{id}                   abandon a file that was offered
GET    /drop  ·  POST /drop           what waits in the shared folder; take one file from it
PUT    /intake/{id}/file              the bytes, from an offset — 409 says the right one
POST   /intake/{id}/file              you confirm, only then is it filed
GET    /import  ·  /import/{id}  ·  DELETE   the sessions open, how much of each file is held, abandon
PUT    /import/{id}/file              the bytes of one file, from an offset (409 says the right one, also when another request is writing it; 408 after a minute of silence)
POST   /import  ·  /import/{id}/commit   a whole folder, resumable
                                      an archive may ask to be rewritten on arrival (`rewrite`:
                                      the `entry.json` to put inside, the members to drop, and
                                      optionally a `oneshot.json`: a book standing alone)
                                      a `target` lays it on a series, a universe, a volume or
                                      a chapter the library holds (`splice`: the pages that
                                      replace that chapter); the commit replaces, rewrites a
                                      declaration, moves a series or resets a place only
                                      where `replace`, `declare`, `move` and `reset` name it
POST   /works/{id}/move               a series into a universe, or back out to the root
POST   /cleanup  ·  /scan             delete named files (principal); start a scan
DELETE /cache                         empty the cache of resized pages and covers (principal)
POST   /series/{id}/rescan  ·  /entries/{id}/rescan   read one work again from its files
```

`/health` answers without a key — and so does `POST /link`, which is where a device without
one gets its own — and says what it is. `linked` is whether the library is closed to anyone
without a key:

```json
{ "status": "ok", "api": 1, "format": 1, "library": 12, "linked": true }
```

To a key it recognises, and to nobody else, it adds `"relay": true | false`: whether another
device can reach the server, which decides what the client's **Bond** tab offers. A key
tried there is counted against the throttle like anywhere else.

`api` is what a client checks on connecting, so a client carrying last month's build says
"update the application" instead of failing obscurely three screens later. There is no `/v1`
prefix on purpose. `format` is the version of the files on disk; migrations of the index are
tracked by SQLite's own `PRAGMA user_version`, which holds the number of the last migration
applied. Each runs once, in order, in one transaction, a failure stopping the start rather
than leaving a half-migrated schema behind without a word. A server older than its index
refuses to open it instead of running on a schema it does not know.

That refusal only works from here on. A build from before this numbering reads the number
as a count of entries, so started on an index that has moved to the new scheme it replays
migrations it has already run, among them one that resets every volume read several times
to once. The way back from a newer server is the backup taken before updating, never an
older binary on the same file.

## Two ways in

Both end the same way: the server proposes a destination, and nothing is filed until you
confirm.

**Over the network** — `POST /entries` with the file as the body, resumable in bulk through
`/import` for a whole folder.

A file announced to `/import` may carry a `rewrite`, `{ "entryJson": "…", "remove": ["…"] }`,
when it is a `.cbz` or `.zip`: the archive is sent as it is, and the server installs it with
that `entry.json` inside and every member of those names dropped, in any folder of the archive
and whatever its case. `size` and `checksum` describe what was sent, so a folder announced
again is not asked for twice. A `rewrite` may add `"oneShotJson": "…"`, a `oneshot.json` put in
the archive beside the `entry.json`: the archive is then a book standing alone, which is the
only kind the scan reads at the root of a universe. It is part of what was asked, so another
`oneShotJson` sends the file again. An import is refused before a byte moves when a `rewrite`
is not honourable (not an archive, an `entryJson` or `oneShotJson` that is not a JSON object, a
name empty or holding `/`, `\` or `..`), when a sidecar is not a JSON object, or when a folder
holds two of `universe.json`, `work.json` and `edition.json`, or when a declaration sits where
the model has no room for it (a universe below a universe, a series or an edition; a series
below a series or an edition; anything below an edition), among the folders the announcement
declares, or when a `universe.json` of the announcement holds a reading order that includes an
order the file does not hold, an including step that carries anything besides `include`, or
inclusions that close a loop (the answer names the file, the order and the step). Two orders
under one identifier, and a step naming a work the announcement does not carry, are not
refused. A folder declaring a universe may hold archives directly: whether each one is a book
of that universe is said by the `oneshot.json` inside it, so the scan decides, and reports
those that carry none. The announcement itself is limited to 32 MiB; the files travel apart.

**Through a shared folder**, when the application and the server are on the same machine. Set
`LEAF_DROP`, have the application put the file there, and `POST /drop` with its name: the
server renames it into the library. Nine gigabytes already on the disk are not written a
second time, and nothing crosses the loopback. The folder has to sit inside the same mount as
the library, or the rename becomes a copy and the point is lost.

## Profiles

A profile is « who reads », not an account: no identifier, no password per person, no sign-in
screen. Each device sits on one, which the server keeps, and each profile has its own reading
progress and its own reading preferences (the desktop client keeps the page layout, the fit, the
backdrop, the page motion and lines-or-covers there; the window, the appearance and the
notifications stay on the machine). There are three kinds:

| | Principal | Reader | Restricted |
|---|---|---|---|
| How many | exactly one, `default` | any | any |
| Series seen | all | all | rated up to its age |
| Import, edit, delete | yes | the rights the principal ticked, none at first | no |
| Whole file of a volume (`/entries/{id}/file`) | yes | yes | no, pages one by one only |
| Switch to a reader or restricted profile | free | free | the code |
| Switch to the principal | free | the code, if it guards everything | the code |
| Add a reader | yes | yes, with the code if it guards everything; no rights | no |
| Add a restricted profile, restrict a reader, fix an age | yes | no | no |
| Rename itself, change its colour | yes | yes | no, the principal does it |
| Change or delete another profile, tick rights, make or change the code | yes | no | no |
| Link a device, see and seat the devices | yes | no | no |

The principal is the first profile, the one that existed before profiles did: the reading
progress already there stays with it. The library's address is the principal's
alone, whatever rights a reader has been given. The server enforces all of it; a client only
declines to show what it would refuse.

**There is one code in the whole of Leaf, the principal's.** Four to eight characters, any
kind, typed twice, kept as a slow digest. It is optional until a profile is restricted, and
cannot be removed while one is (`409`). Changing it, and removing it, ask the code it is now
(`currentCode`): the principal's profile proves nothing about knowing it, since a device that
keeps the principal opens on it with no code. The first one asks nothing. `PUT /profiles/code`
also says what it is for:
`restricted`, to leave a restricted profile, or `everything`, which also guards the way back
to the principal and the addition of a profile by a reader. A wrong code counts against a
brake of its own, per device and apart from the one on keys: ten in five minutes, and every
route that takes the code answers `429` for fifteen. A device that keeps the principal opens
on it without the code; that is the principal's choice. One merely left on the principal,
without « Retenir », asks the code to stay there like any other device.

A forgotten code is recovered with the **recovery code**, which needs no terminal and so
works whatever machine the server runs on. When the principal makes the code, the client asks
the server for one (`POST /profiles/code/recovery`): sixteen characters in four groups, shown
**once**, to be written down and kept apart from the device, of which the server keeps only a
slow digest. On the screen that asks the code, « Code oublié ? » takes it and a new code typed
twice (`POST /profiles/code/recover`), from any device, even one that cannot read yet. The
recovery code is spent by it and replaced by the next, shown once in its turn; drawing another
revokes the one before, which is what mends one that leaked, and asks the current code, like changing it: a recovery code is a code replaced without the old one. A wrong one counts on the brake of
the code, and a household that never drew one answers as for a wrong one.

If the recovery code is lost too, on the server's terminal:

```bash
sudo leaf-server profile reset-code    # asks twice, shows nothing, keeps what the code is for
```

It replaces the code rather than erasing it, because erasing it would let every restricted
profile out, and it revokes the recovery code, which a reset must not leave standing (draw a new
one from the settings). A mismatch or a length outside 4 to 8 changes nothing and exits non-zero.
