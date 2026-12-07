# Behaviour worth knowing

The rules that surprise people before they read them, and why each one is so.

**A series above a restricted profile's age is a `404`, not a `403`.** « Forbidden » would say
that it exists. The same goes for its cover, its pages, its entries, its progress and its
search hits: they are not there. The age is read from `ageRating` at the scan, as its first
number (« Mature 17+ » is 17) or one of the usual words (`Teen`, `T`, `Tout public`), and a
series with no rating, or one that is not recognised, is hidden rather than guessed. A
restricted profile's age changes what it sees from its next request.

**At most a hundred imports are open at once.** The desktop opens one per series, so a hundred
series is the most one import takes, and the import screen says so. Past it the server answers `400`
(« 100 imports are already open ») and the series that did not fit fail. The limit is there so that a device allowed to import cannot open sessions without end, each holding
what the disk has left.

**A restricted profile can be given a birth month instead of an age, and then it is let go.**
`born` is `YYYY-MM`, never a day. The age is worked out each time the profile is read, so it
changes by itself. From 18 — or from the highest age any work of the library asks for, if that
is later — the profile reads as an ordinary reader, with no code to leave it and nothing hidden.
Nothing is written when that happens: a work rated above its age, added tomorrow, holds it again
for that work and for what it hides, and the code comes back with it. A profile with only a
fixed age stays restricted until someone changes it.

**A series' `work.json` names its default, and the series is credited with everyone its volumes
are.** A volume's `entry.json` may carry its own `authors` (the script) and `artists` (the
drawing); field by field, a volume without them is credited from the `Writer` and `Penciller` of
its `ComicInfo.xml` on a library never imported, and otherwise with what its series' `work.json`
declares (the former singular `author` counts). A volume that names someone replaces that
default, it does not join it, and `authorsInherited` and `artistsInherited` say which volumes
took it: changing the default changes them, and them alone. `PATCH /entries/{id}` with an empty
list takes a volume's own away and gives it back to the default. The series' `authors` and
`artists` are the union of what its volumes are credited with, in file order, each person once
(« Arleston » and « ARLESTON » are one, under the first spelling met), so a series whose script
changed hands is credited to all its writers; a series holding no volume is credited with its
declaration. `declaredAuthors` and `declaredArtists` carry the declaration alone, which is what
editing a series starts from. Credits are searchable like any other, and `artist=` filters on
the drawing as `author=` does on the script. A series whose credits are all in its volumes is
not reported as missing them. A book standing alone, lifted out of a folder, keeps its own and
does not credit the series it stood in.

**A device that must choose a profile gets `409` with `choose a profile`, on every route.**
That is what a device sees when the profile it sat on was deleted. Only `/health`,
`GET /profiles`, `PUT /profiles/active` and `POST /profiles/code/recover` answer it: a code
forgotten is found out on the very screen that asks who reads. Reading as the principal in the
meantime would open the whole library on a child's tablet whose profile was just deleted. If
the deleted profile was a restricted one, the device stays held on it: leaving that seat asks
the code.

**`GET /entries/{id}/file`, `GET /series/{id}/folders` and `GET /series/{id}/files/{index}` are
refused to a restricted profile**
(`403`), and its pages still served one by one: a file that leaves Leaf escapes the age and the
code.

**`?width=` is the width you want per page.** A landscape image is a double-page spread and
gets twice the requested width. Without the parameter the original bytes are served
untouched, and nothing is ever upscaled or returned larger than its source.
The width is rounded **up to a step of 200** first — 1001 and 1200 are one image under one
ETag — because every distinct width is a decode and a cache entry, and any key that can read
could otherwise ask a page at all 4096 of them.

**`GET /entries/{id}/file` writes before it serves.** It stamps the archive with its own
identity — work, edition, number — so the file can find its way home when it comes back. That
means a GET modifies something on disk, which no cache, proxy or client expects. Deliberate,
and the stamp has to be in the copy that leaves rather than the one that stays; worth knowing
before putting a caching proxy in front.

**Resized pages are lossy WebP**, quality 0.75, method 4. Measured on 177 pages of a real
library against the JPEG at 0.85 it replaced: the same PSNR to a tenth of a decibel and a
higher SSIM, for 0.56 of the bytes in the median. A resize that came out larger than its
WebP source — 32 % of them at 1000 wide, 54 % at 1200, as JPEG — now comes out larger for
none. The price is the encode, about ten times the JPEG's (84 ms against 8 at 1000 wide),
paid once per page and width and then served from the cache. A page too tall for a WebP at its width — a webtoon strip past 16 383 rows — is a JPEG instead, at the quality ten points up, which a WebP at 0.75 matches. Building the server needs a C
compiler for libwebp, which is linked in: nothing to install beside the binary.

**What a page becomes when a width is asked.** The resize path has one output format, so:

| source | asked at a width |
|---|---|
| JPEG, lossy WebP | decoded, shrunk, re-encoded as WebP — or **untouched** when the width is within a fifth of its own, or the result would be larger |
| PNG, BMP, GIF — and a lossless WebP cover file, whose bytes say so; inside an archive the index cannot tell it from a lossy one | **always** re-encoded as WebP, at its own width when the width asked is near or past it: a PNG scan is several megabytes where the WebP is a tenth — unless the result would be larger |
| anything with transparency | flattened onto **white** before encoding |

That last row was a defect once: dropping the alpha channel rather than compositing it left a
PNG saved with a transparent background carrying black under the clear part, so a page came
back with ink where a reader expects paper.

**The approximate search fallback is offered only when a series was among the levels asked
for.** A client that asked for chapters wants "no chapters", not "here is a series you might
have meant". It stays series-only because it has no index behind it and reads what it
compares, so what it reads has to stay bounded by the shelf.

**Importing a folder reads it before it sends anything.** The application opens each archive once
and reads its `entry.json` and its `ComicInfo.xml`, with a running count while it does, then
announces the folder with what it found. A field shows what it holds, and not where it was read:
a value from a sidecar of Leaf's, from a `ComicInfo.xml` or from a file name looks the same, and
only a required value nobody gave is marked, as missing. The check is a frame of four zones, a
tree, a list, a sheet and the filters, and the sheet follows the selection and opens on the
first thing worth looking at. A missing value never shows as a blank field; it shows as missing.

**It stops on what is missing or in doubt, and holds a series back on five things.** A number
read off a file name, or a title off a folder's, is shown and asks nothing; a role read from the
shape of the folders is still a question. A series
without a name, a volume without a number, two volumes claiming the same number, a series that
nobody is said to have written, one that nobody is said to have drawn, and one whose reading
direction nobody said: each holds its series back. « Next » then walks to the sheet of the first
of them instead of going on, and the footer counts the values still missing (« 2 values are
missing ») and says how many series wait. Every volume is written and drawn by someone: one
that names nobody is credited with its series' default, and it is the series that lacks a
credit, once, when one of its volumes is credited with nobody — « Scénario manquant pour 41
tomes » — and its sheet offers the field to type it in. The reading direction stops the import
because a series read the wrong way round goes unnoticed until page forty. Any other missing
field (genres, summary, publisher, language, ISBN, date) is shown and stops nothing, or no real
folder would ever pass.
A series aimed at one the library holds is asked none of the three: the library has them. A
folder where everything is said goes through without stopping and stays visible. Folders the server
already holds, byte for byte, are folded together with what they weigh.

**The same frame holds one series or fifty.** The sheet's list shows every series of the node
selected in the tree, scrolling rather than switching to another mode. A search field narrows
the drop by name or author, and the counters follow what is left. Series can be ticked, one by
one, by a range with the keys, or all at once; a reading direction, a language or a status
typed once is then applied to every ticked series that can still take it, through the same path
as a single correction, and the frame says how many changed and how many were left alone. A
walk through the series still to review goes from one to the next, and the tree opens folded.
A series the server refuses, or one that would land where another already is, stays in the frame
with its reason and a way to remove it; the others go on. **Import** sends what can go, without
waiting for what is still being read or completed. An application quit before the end leaves
announced sessions on the server; at its next start it deletes the empty ones it left, and never
one that may already hold a byte. A scan asked for while another runs is run again once the
first ends, so an import that lands during a scan is not left unindexed.

**A folder that says nothing is given a role in the import, never by the scan.** The scan stays
strict: it reads declarations and never a shape, so `Dragon Ball/{Perfect, Original}` and
`Terres d'Arran/{Elfes, Mages}` stay the same on disk. The import, which can ask, reads the names
and numbers of what was dropped (no archive is opened for it) and proposes a role for each folder
that declares none, marked **guessed**, with its confidence, the clues for it and against it, and
the other reading when there is one, with what each would create. A role is chosen from a menu
on each folder (series, edition, universe or shelf, and on an archive a volume or a book
standing alone); the roles the model cannot hold at that place are greyed with their reason, and
choosing one rearranges the tree under it. Nothing is applied by being guessed: a role becomes a
fact only when the card is confirmed, by the `universe.json`, `work.json` or `edition.json` that
is then written in the folder, so the next scan reads a declaration. Nothing is moved.

**An archive at the root of a universe is sent only as a book standing alone.** Only a
`oneshot.json` makes it one, and the import writes it (inside the archive, with the `rewrite`'s
`oneShotJson`) when the book role is chosen. An archive that no role reads is flagged on its line
and in the count of the confirmation, and is neither rewritten nor announced, since the server
would only report it.

**A `ComicInfo.xml` only fills a hole, and every one leaves.** It is read for what no Leaf file
says — not the volume's `entry.json`, nor, for its credits, the default of its series'
`work.json` — and a ComicInfo saying something else is ignored, neither written nor asked
about. A volume's number as a chapter file never comes from it. Every archive imported loses its
`ComicInfo.xml`, one nothing was taken from and one that cannot be read (malformed, huge, or
declaring a DTD) included: removing it needs no reading of it, and Leaf reads none after the
import. The archive is sent as it is, with the `rewrite` described above, and the server writes
the `entry.json` and drops the `ComicInfo.xml`; the application never writes an archive itself.
An archive that does not open at all is proposed too, its number taken from its name, with a
rewrite never asked for.

**Each Leaf file is written where it is true, by one rule.** For a `work.json`, an
`edition.json` or an `entry.json`: there and nothing changed, it is not written again — a
declaration travels with its original bytes, and a volume asks for no rewrite but its
ComicInfo's leaving; there and something typed or filled, it is completed, keeping every key it
had, known or not; not there, it is created, always, even for a volume nothing was read from.

**A series' credits are its default, and a volume says only how it differs.** The `Writer` and
`Penciller` of a `ComicInfo.xml` are lists separated by commas, as the server reads them, and
the import writes them as `authors` and `artists`. For a series that names nobody, the list
carried by more than half of its volumes — names compared as the search folds them, order
ignored, spelt as first met — goes into its `work.json`, and only the volumes that differ
write theirs into their `entry.json`; with no such majority, each volume writes its own. A
hundred identical ComicInfo were otherwise a hundred copies of one name in a hundred archives.
What an `entry.json` already says is never moved, though it counts in the majority, and a book
standing alone counts in none. The sheet of a series shows who its volumes are credited with,
the union the server will record, in file order and each person once. A series whose volumes
are credited with nobody for the writing, or nobody for the drawing, is held back until a name
is typed on it.

**Lists are edited as words.** Authors, artists, genres and tags are pills. Enter keeps the word
typed, under the library's spelling when it is the same word folded as the server folds it; ↓
and ↑ choose a suggestion instead; a word already there is not added twice.

**A universe's reading orders travel with it, and can be written in the import.** A
`universe.json` the import completes keeps every key it had, its orders included, and an order
nobody edited goes back as it was read. The sheet of a universe lists its orders; one that writes
again every step of another is opened with an inclusion of that order offered in their place,
which saving the order accepts. An order is written step by step, from the works of the drop and
the other orders of the universe: an inclusion that would loop is greyed with its reason; a
range running backwards, a chapter range naming an edition and a change that would take the
orders past what the scan reads are refused and said on their step; a volume range naming no
edition in a work of several holds the order back until one is chosen. A step naming a work the
drop does not hold is kept, since the server may hold it. An inclusion writes the first of the
order's `id`, its name and what the scan calls it (its folded name, or its rank) that the server
resolves to that order; an order none of them reaches, one under an `id` already taken, is
greyed.

**A reimport lands on what the library holds, under its names.** An import may carry a
`target` — a series, a universe, a volume or a chapter — and the folder is then laid on it
rather than beside it. Each archive is matched with the volumes of its edition by its kind
and its exact number, never by its name or its size: one that is already there byte for
byte is `SAME` and sent nowhere, one at a number the series holds lands on **that volume's
file name**, and one at a new number is added. Landing on the same name is what keeps the
volume the same entry, so every profile's place, its read marks and the date it arrived
survive the replacement. A file whose number cannot be read, or that two files of the drop
claim, stays out until a number is given. Without a target, an archive that says what it
is and arrives in the folder of an edition the library holds is compared the same way, so
a series dropped a second time replaces its volumes instead of doubling them; one that
says nothing lands at its path, as any import does.

**Nothing is removed by being left out.** What the target holds and the drop does not bring
is listed in the announcement (`absent`, and `absentSeries` for the series of a universe)
and stays where it is. A replacement happens only for the paths the commit names in
`replace`; the old file is set aside under `inbox/replaced/<session>/`, where nothing lists,
restores or empties it, and the replacement is recorded in the index with what became of
the places in it. `reset` sends the volume back to its first page for the profile that
commits it, and for nobody else.

**A universe's series are found by what they declare, then by name.** Each folder of a drop
onto a universe is matched with a work: by the identity its `work.json` carries, wherever
that work is; then, inside the universe, by its folder name, then by its title folded
without case or accents. « DBGT » declaring « Dragon Ball GT » lands in the universe's
« Dragon Ball GT » folder. A title two works share decides nothing, and the folder is a
creation. A folder matching a work outside any universe is announced as a move (`moves`,
`matched` saying how), made only if the commit names it in `move`. Without a target, a new
series whose folded title is one the library already holds is named in `resembles`: « blue
period » beside « Blue Period » is said before it becomes a second series. Two paths of
one drop that would land on the same file are refused, both named.

**A declaration differs, and the announcement says from what.** A sidecar arriving over one
the library holds is listed in `declarations` with the fields the two disagree about and
the library's own value for each (`present`); it is written over only when the commit names
it in `declare`. The identity is never among those fields: it stays the library's.

**A chapter is replaced inside its volume.** With a `CHAPTER` target and a `splice`, the
pages named of the file sent take the place of the chapter's — from its first page to the
page before the next chapter's — and the announcement gives the range of every chapter
that says where it starts, before and after, the pages the volume will have, and where the asking profile's place goes. The
volume keeps its name and its entry; the chapters after it, its cover and every reader's
place move by what the range gained or lost, and a place inside the range stays where it
was while it still fits. Every page is copied as it is, not re-encoded, and renamed in
reading order. A splice is refused when a chapter that does not say where it starts lies
in the range, and at the commit when the range is outside the file's pages or the volume's
chapters are no longer where they were at the announcement: nothing is touched and the file
stays in the session. The commit writes the whole new volume beside the old one before
renaming it over it, so the disk needs room for a second copy of that volume while it
runs.

**The application reimports from the menu of what it replaces.** « Réimporter… » sits on a
series, on a volume (« Réimporter ce tome… ») and on a universe's header, and « Remplacer un
chapitre… » on a volume that has chapters. The drop that follows is announced with that target
and opens the same frame as any import, titled after it, with the rail showing the path down to
the target. Each file is listed by what happens to it: added, replaced, identical (read and sent
nowhere), or at a number that cannot be read, which is offered a place and never refused. A drop
onto a universe lists its series the same way — added, changed, identical, kept because the drop
does not bring them — and offers to move a series the library holds elsewhere or to create a
second one, whichever the reader picks.

**What starts ticked, and what never travels.** Aimed at something, the volumes the server
matched as replaced or updated start ticked, and so do the declarations that differ; each is
unticked on its line, and a declaration's field can be kept as the library has it. Starting a
replaced volume again from its first page is a switch that starts off: the place and the read
status stay unless it is ticked. A move never starts ticked. What the target holds and the drop
does not bring is shown and never removed, and a drop that aims at nothing ticks nothing: a
folder dropped a second time onto a series it holds is met as that series (« Existe déjà »)
rather than created again. A chapter's range is proposed from the source's own declaration of
that chapter, or from the same pages when it declares none, and typed pages are counted from 1,
one more than the contract.

**The page prefetch reads forward.** Requesting pages in order therefore measures warm pages
dressed as cold ones.

## Image formats

**What a page may be.** JPEG, PNG, GIF, BMP, WebP and AVIF are read. A page of any of them is
decoded to measure it and, when a width is asked, to shrink it; the table above says what it
becomes. HEIC is not read. CBR, PDF and EPUB are not opened at all: only CBZ is.

**AVIF is decoded by the server, in software.** The image library Leaf is built on does not read
it, so a separate decoder does, with a limit of 100 million pixels a page: a larger one is
served as it is, and so is one that cannot be decoded, rather than failing the page. Without a
width, a page is always served untouched — an AVIF reaches the client as an AVIF, and whether it
can be shown is then the client's. Asking a width is how every client gets something it can
draw: the answer is a WebP, or a JPEG when the page is too tall for one. A decode is slower than a JPEG's by a
factor of several, paid once per page and width, then served from the cache; on an x86 machine
the decoder's assembly needs `nasm` to build, and an ARM one needs nothing.

## Live updates

**`GET /changes` says that something changed, never what.** It answers with one counter per
domain — the catalogue, the progress, the profiles, the devices, the libraries and the scan — and holds the request open, up to
`wait` seconds, until one of them differs from the `since` it was given. The client then asks
again for exactly what it shows. A change a screen does not show moves nothing it listens to.

**Each device has its own line.** A device that leaves a request open for `wait` seconds and a
second one that opens the same profile are two lines: a new request from a device replaces the
one it left open, so a client that reconnects never piles up held requests.

**The counters start at the second the server opens.** A restart therefore reads, to every
client, as "everything moved", and they ask again for all they show, instead of trusting
counters that restarted from zero and may equal the ones they hold. A personal library opened
or closed does not count as activity of the common one. A request carrying a key the server does not know, or one it
revoked, is a 401 like any other: the device unlinks itself.
