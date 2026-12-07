# The library on disk

How Leaf understands a library: the model, the files it reads and writes, and how a folder is given its role.

## The rule that holds everything together

**A file stays the unit of reading, but stops being the unit of numbering.**

```
UNIVERSE          optional, a label rather than a container
└── WORK          the thing you name
    └── EDITION   optional; carries the chapters, the arcs and the progress
        ├── ENTRY   a file: a VOLUME or a standalone CHAPTER
        │   └── CHAPTER   a marker inside a volume, or an entry of its own
        └── ARC     a range of chapters, never a list of volumes
```

A chapter has two possible existences — an entry of its own, or a marker inside a volume —
and occupies a number in the edition either way. That is what lets a series switch from
volumes to loose chapters and back without a break, and what lets a standalone 45.5 read
between 45 and 46.

Two fields do two jobs that are usually confused: **number** identifies and is shared across
editions; **position** orders and belongs to the edition. A side story numbered −108 to −97
that reads at volume 36 sorts correctly on position and wrongly on number.

A "series" in the API is an **edition**. `/series` never answers with a universe or a work.

## The files on disk

The library *is* the truth; the SQLite index is derived and can be rebuilt by rescanning.
Five files carry the metadata, each holding only what belongs to its level:

| File | Where | Holds |
|---|---|---|
| `universe.json` | universe folder | a name, a default order, and named reading orders |
| `work.json` | work folder | title, medium, authors, artists, status, reading direction, genres, tags, summary, age rating, and the edition's own fields when the work has a single edition (publisher, collection, language, colour, volume count, format, chapter label, cover volume, arcs) |
| `edition.json` | edition folder | name, summary, medium, publisher, collection, reading direction, status, volume count, format, language, chapter label pattern (`Chap. {n}` when none is given; `{n:000}` pads the number with zeros, and a pattern without `{n}` is followed by it), colour, cover volume, arcs |
| `entry.json` | **inside the CBZ** | number, title, ISBN, publication date, summary, kind, the work and edition it belongs to, chapters, their start pages and the volume they came from, the page chosen as its cover, its own credits (`authors`, `artists`) |
| `oneshot.json` | **inside the CBZ** | a whole book that is its own work, edition and entry: title, medium, credits, publisher, collection, language, reading direction, genres, tags, summary, age rating, colour, ISBN, publication date |

`entry.json` lives inside the archive so a volume downloaded for offline reading carries its
own chapter markers — otherwise "jump to chapter 103" stops working on a plane.

**A sixth file, `volumes.json`, is written by the scan and not by hand**, beside the archives of
an edition: the identifier of each volume, by file name, with its size. A volume is a file and
nothing is written into a file to name it, so the folder keeps the identifiers instead — which
is what lets the index be thrown away, or rebuilt at every opening as a personal library's is,
without a single volume becoming another one. A volume renamed is followed to its new name by
its size when it is the only one of that size; two of a size are told apart by nothing, and the
second gets a new identifier. Delete the file and every volume is identified again by the index
alone, as before.

**A personal library also keeps what its archives said, sealed, in `readings.json`.** Its index
is rebuilt at every opening, and rebuilding meant opening every archive through the decryption
to read its page list and its sidecars again: 3.3 s for 300 volumes of 100 pages that are
unchanged, against 0.2 s for the same files in the clear, growing linearly with the library.
For each archive the file keeps the pages (name, media type, size, dimensions), the sidecars
read as text and the duplicate names, under the archive's size and modification date. An
archive whose size and date match is not opened; any other, and the whole file when it was
written by another version of the server, is read in full as before. It is a cache and never a
source: delete it and the next opening is slower and identical. Opening the same 300 volumes
again takes 0.18 s.

**The three folder files also carry the folder's identity**, under `id`. The scan writes one
the first time it meets a folder without one, creating the file if there is none, and never
touches it again. That is what makes a rename survivable: identifiers used to be the hash of
the absolute path, so renaming `Death Note` to `Death Note (VF)` gave every row a new
identity, the old ones were pruned, and the reading positions went with them — the one thing
a rescan cannot rebuild. A folder copied *without* its sidecars is therefore a new folder,
and two folders carrying the same `id` are reported rather than merged. A library mounted
read-only is indexed exactly as before, by path, and the scan report says so.

An entry has no identifier written anywhere: it is « this file, in this edition », so nothing
is rewritten inside thousands of archives for one field. Renaming a *file* is therefore a new
entry for the index, and the scan follows it by its size in bytes, which a rename does not
change: when exactly one volume of an edition has gone and exactly one new file of that size
has appeared, the reading position and the date of arrival move across. Two volumes of the
same size renamed together are not guessed, and a file renamed *and* modified is a new one —
its position is lost, and counted in `progressLost`.

**The sidecars decide what a folder is.** `Dragon Ball/{Perfect Edition, Original Edition}`
and `Terres d'Arran/{Elfes, Mages}` have exactly the same shape on disk and opposite
meanings: one is a work in two editions, the other a universe of two works. No heuristic can
tell them apart, which is what the level files are for. A folder that declares nothing and
holds only folders is a **shelf** — walked through, not recorded.

An archive carrying `oneshot.json` declares itself a whole book: it becomes a work, an
edition and an entry of its own, wherever it was dropped. Such a book may sit directly in a
universe folder, beside the universe's works, and belongs to that universe; any other archive
there belongs to no work, so the scan reports it rather than reading it.

A cover can be chosen rather than taken from page 0. For a volume, in order: the `coverPage`
its own `entry.json` names (a page of the archive, counted from 0 like `/entries/{id}/pages/{n}`,
set with `PATCH /entries/{id}`); otherwise an image beside the archive, `Tome 1.jpg` for
`Tome 1.cbz`; otherwise page 0 — except in a file whose pages are numbered from `001`
(`001.jpg`, `001.webp`…): numbered from `000`, the file opens on its cover; from `001`, it has
none, its first page is a page of the story, and it shows its series' cover instead. A file
named any other way keeps its page 0. For a series: the image sent by the client (below); otherwise
the volume its `coverVolume` names (a volume `number`, set with `PATCH /series/{id}`, `null` to
withdraw it), shown as that volume shows itself; otherwise an image named `cover`, `default`, `folder`, `poster` or `series` in the folder (`cover.jpg`; PNG, JPEG, WebP, GIF and `.tbn` are read), otherwise
its first volume's — when there is no cover anywhere, the first page of the first file.

A cover can also come from an image on the reader's own disk: `PUT /series/{id}/cover` or
`PUT /entries/{id}/cover` with the image as the body (edit right; JPEG, PNG or WebP, decoded in
full, 20 MB at most). The server never takes a path, and the two routes do not write the same thing.

- **A series**: the server writes the image itself, atomically, as `leaf-cover.png` in the series'
  folder, and that name is looked for **before** `cover.jpg`. A file placed by hand is never
  overwritten or removed, only outranked while the chosen image exists; `DELETE` removes the image
  the server wrote and nothing else, so the folder's own image or the first volume speaks again.
  Sending an image forgets the `coverVolume` chosen before it, choosing a volume removes the
  `leaf-cover.*` the server wrote (never a `cover.jpg` placed by hand), and `DELETE` forgets both,
  so the last choice made is the one shown.
- **A volume**: the image becomes the archive's own page `000`, written into the CBZ, and the
  volume's `coverPage` names it, so the cover travels with the file. A `Tome 1.leaf-cover.png`
  written beside the archive by an earlier version is taken back. An image placed beside the
  archive by hand, `Tome 1.jpg`, is read before the page and is not the server's to remove: while
  it is there the request is refused (400) rather than answered as done. `DELETE` forgets the page
  chosen and removes the image the server wrote.

Page 0 is right most of the time and wrong often enough to matter — a colour insert, a scanlation
credit — and overriding it should not mean editing the archive by hand.

`ComicInfo.xml` is read as a fallback, so the server runs on an untouched library.

### Universe reading orders

An order belongs to an universe and contains ordered **work segments**, not a flat list of
editions. The same work may appear more than once, so this can describe “work A, part 1;
work B, part 1; work A, part 2”.

```json
{
  "leaf": 1,
  "name": "An example universe",
  "defaultOrder": "recommended",
  "orders": [
    {
      "id": "recommended",
      "name": "Recommended order",
      "steps": [
        { "work": "Series A", "unit": "CHAPTER", "from": 1, "to": 120 },
        { "work": "Series B", "unit": "CHAPTER", "from": 1, "to": 55 },
        { "work": "Series A", "unit": "CHAPTER", "from": 121 }
      ]
    }
  ]
}
```

A whole work is a step without a range:

```json
{ "work": "Dragon Ball" }
```

A step may instead include another order of the same universe, whose steps are read in its
place:

```json
{ "include": "terres-d-arran" }
```

The included order is designated by its `id`, or, when no order has that `id`, by its
`name` (compared without case or accents). An order without an `id` is known by its name,
and failing that by its rank. An including step carries nothing else: `work`, `unit`,
`edition`, `from` and `to` next to `include` make it refused. A loop — an order that
includes itself, directly or through others — refuses every inclusion that closes it, in
every order of the loop, so that no order reads half a loop depending on where it is
entered. An order that would grow past 4096 steps once its inclusions are read in place, or
the orders of one universe past 16384 steps together, is kept without steps and the scan
says so; so are the orders of a universe past its first 1024.

The rules are:
- an order lists only works currently present in the universe; a future work is added to
  the order when it is imported, not predeclared as an unresolved step;

- `work` is the work-folder path relative to the universe, not its display title;
- ranges are inclusive; an omitted `from` means the start and an omitted `to` means the
  current and future end;
- chapter ranges are canonical because chapter numbers identify story content across
  differently divided editions;
- a `CHAPTER` step never names an edition;
- a `VOLUME` step names its `edition`, because “volumes 1–7” describes different
  content in a 42-volume edition and a 34-volume edition; a work that has a single edition
  needs no name for it (the one beside its archives has none), and the step is refused
  again as soon as a second edition appears;
- a reader's preferred edition is user state, not universe metadata, and progress remains
  attached to entries and editions;
- an universe may offer several named orders, with one optional `defaultOrder`;
- missing references and invalid ranges belong in the scan report and must not prevent
  unrelated content from being indexed.

`GET /universes` lists them with how many orders each declares, and
`GET /universes/{id}/orders` answers one universe's orders with their steps — two queries
whatever the answer holds.

A step that cannot be resolved is **left out and reported**, never guessed at: a work the
universe does not hold, a volume range naming no edition in a work that has several, a
chapter range naming one, a range running backwards. The scan report says which order and
which step, and everything else in the library is indexed regardless. An order that
reaches a client is therefore always walkable.

The rows are derived and rewritten whole at every scan — `universe.json` is the truth, and
a half-updated order is an order that reads wrong.

For Dragon Ball, the declaration can remain deliberately simple:

```json
{
  "defaultOrder": "main",
  "orders": [
    {
      "id": "main",
      "name": "Main order",
      "steps": [{ "work": "Dragon Ball" }]
    }
  ]
}
```

Search is an FTS5 index inside the same database — ranked by relevance, accents folded in
the tokenizer, and half-typed words already match. It searches titles, authors, artists,
genres, tags and summaries; hits are series, entries and chapters, never a universe or a
work, which are reached through the editions that carry them.
