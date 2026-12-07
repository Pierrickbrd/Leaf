#!/usr/bin/env python3
"""Checks that the desktop client still knows every field the contract declares.

`conformance.py` checks a running server against the contract. This checks the other side,
and without running anything: the contract says what a Series is, and `desktop/src/Api.cpp`
says what the client reads. Nothing keeps those two in step on its own.

The types are hand-written rather than generated — twenty fields did not justify a code
generator in the build. This is the price of that decision, and it is a cheap one: add a
field to the contract without teaching the client, and CI says so by name.

Two kinds of schema, because the client's interest in them differs:

  whole  every property must be read. These are the ones the client owns end to end, so a
         new field is a new fact somebody meant to show and the client is now hiding.
  part   the client takes a slice on purpose — the resume band wants three things out of an
         Entry, not its ISBN. Nothing fails; what is unread is listed, so the slice stays a
         decision rather than a drift.

    tools/client_knows_the_contract.py

Exits non-zero on the first schema that has fallen behind.
"""

import re
import sys
from pathlib import Path

import yaml

from _qml import masked, matching_brace

# Schema -> (depth, the functions allowed to satisfy it).
#
# Scoped to functions on purpose. Searching the whole file would count `Chapter.number` as
# read because `Entry.number` is, three lines away — a guard a name collision can fool is
# not a guard.
WATCHED = {
    "Series": ("whole", ["series"]),
    "SeriesPage": ("whole", ["page"]),
    "Facets": ("whole", ["facets"]),
    "Facet": ("whole", ["facetsUnder"]),
    "UpNext": ("whole", ["upNext"]),
    # Added the day a search answer grew six fields and nobody noticed: the client parsed
    # hits, this guard did not watch them, and the contract described neither.
    "SearchHit": ("whole", ["hit"]),
    "SearchPage": ("whole", ["hits"]),
    # The settings screen is the first thing to read either of these, and the first thing
    # that would silently stop reading a field the server grew.
    "Health": ("whole", ["health"]),
    # What the live loop reads to know that something moved: a counter the client stopped
    # reading is a domain that no longer refreshes, and nothing fails when it does.
    "Changes": ("whole", ["changes"]),
    "ScanStatus": ("whole", ["scanStatus"]),
    # The import. A file crosses the seam three times — proposed, sent, filed — and each
    # crossing is a shape the client has to read whole.
    "Proposal": ("whole", ["proposal"]),
    "Reserved": ("whole", ["reserved"]),
    "Staged": ("whole", ["staged"]),
    "Waiting": ("whole", ["waiting"]),
    "Filed": ("whole", ["filed"]),
    "Collision": ("whole", ["collision"]),
    # And the bulk path, which crosses it four more times: announced, sent, followed,
    # committed.
    "ImportOpened": ("whole", ["opened"]),
    "Creation": ("whole", ["creation"]),
    "Relocation": ("whole", ["relocation"]),
    # What a reimport says of the volumes it meets. `whole`: each is a fact a reader decides
    # on — a number, a page count, a place in the volume — and one the client stopped reading
    # is a replacement shown with less than the server knew.
    "TargetPlace": ("whole", ["targetPlace"]),
    "TrailStep": ("whole", ["trailStep"]),
    "HeldVolume": ("whole", ["heldVolume"]),
    "Arriving": ("whole", ["arriving"]),
    "VolumeMatch": ("whole", ["volumeMatch"]),
    "AbsentSeries": ("whole", ["absentSeries"]),
    "Resemblance": ("whole", ["resemblance"]),
    # Where the server will file each volume, and under which name: the screen that says so
    # before sending is only as true as these four fields.
    "Landing": ("whole", ["landing"]),
    "NamesMeet": ("whole", ["namesMeet"]),
    "Reshelved": ("whole", ["reshelved"]),
    "NeedsAName": ("whole", ["needsAName"]),
    "NameProblem": ("whole", ["nameProblem"]),
    "SpliceOutcome": ("whole", ["spliceOutcome"]),
    "ChapterSplice": ("whole", ["chapterSplice"]),
    "ReplacedFile": ("whole", ["replacedFile"]),
    "Received": ("whole", ["received"]),
    "BadOffset": ("whole", ["badOffset"]),
    "ImportState": ("whole", ["session"]),
    "ImportResult": ("whole", ["installed"]),
    "FileReading": ("part", ["readingIn"]),
    # The series page is the first screen to read any of these four, which is why they join
    # the watch only now. `whole` for all of them: nothing in an arc or a way through a
    # universe is a field a screen takes a slice of — a range with no `to` is not a range,
    # and a step whose edition went is a step pointing at the wrong volumes.
    "Arc": ("whole", ["arc"]),
    "ReadingStep": ("whole", ["readingStep"]),
    "ReadingOrder": ("whole", ["readingOrder"]),
    "Universe": ("whole", ["universe"]),
    # What a deletion took. `whole`, and `refused` is the reason: a file that would not go is
    # the one thing this answer exists to say, and a client reading the two counts and not
    # the list would report a clean deletion over a library that still holds the file.
    "Erased": ("whole", ["erased"]),
    # Linking. `whole`, all four: a key, a device, a code and its state are each read for
    # every field they carry — the key is stored, the name shown, the code put in a link, its
    # expiry counted down, and the name of the device that used it said on screen.
    "Linked": ("whole", ["linked"]),
    "Device": ("whole", ["device"]),
    "IssuedCode": ("whole", ["issuedCode"]),
    "CodeState": ("whole", ["codeState"]),
    # Who reads. `whole`: every field of a profile is shown or decides what a screen offers —
    # a right the client stopped reading is a button that stays on for someone who may not.
    "Profile": ("whole", ["profile"]),
    "ProfileRights": ("whole", ["rights"]),
    "Profiles": ("whole", ["seating"]),
    "DeviceEntry": ("whole", ["deviceSeat"]),
    "Devices": ("whole", ["deviceSeats"]),
    # The libraries. `whole`: the state decides whether a screen opens a library or asks for its
    # password, and the recovery key is the one thing shown once — a client that stopped
    # reading it would say « notez-la » over nothing.
    "Library": ("whole", ["library"]),
    "Libraries": ("whole", ["libraries"]),
    "RecoveryKey": ("whole", ["recoveryKey"]),
    "Entry": ("part", ["upNext", "entry"]),
    "Progress": ("part", ["upNext", "progress"]),
    # `raw` (what the file said) and `position` (order inside the entry) stay unread on
    # purpose: the server answers in order and settles the wording in `label`, so the reader
    # has no use for either.
    "Chapter": ("part", ["upNext", "chapter"]),
    # The reader lays pages out from these; a field the server grows about a page is a fact
    # about how to draw it.
    "Page": ("whole", ["pageInfo"]),
    # What a replacement is, the declarations an import makes, the folders and files of an
    # export, and what a scan counted and found. They were read by `Api.cpp` and watched by
    # nobody, so a field the server grew in any of them was dropped with the build green.
    "Replacement": ("whole", ["replacement"]),
    "Declaration": ("whole", ["declaration"]),
    "Folder": ("whole", ["exportedFolder"]),
    "ExportFile": ("whole", ["exportedFile"]),
    "ScanCounts": ("whole", ["scanStatus"]),
    "ScanFindings": ("whole", ["scanStatus"]),
    "ScanFinding": ("whole", ["scanStatus"]),
}

# Every other schema of the contract, and why the client does not read it field by field. A new
# schema is in neither list until somebody says which it is: `main` refuses one that is, because
# nothing else would — the day a search answer grew six fields, the schema they were in was not
# watched, and nothing said it had to be.
REQUEST = "a request body: the client writes it, and the server is what reads it"
SLICE = "an answer the client reads by one key or in part, to tell what happened"
IGNORED = {
    **{name: REQUEST for name in (
        "ArcInput", "ArchiveRewrite", "CleanupRequest", "CodeChange", "CommitRequest",
        "CurrentCode", "DeviceRename", "DropRequest", "EntryPatch", "FileRequest",
        "FoundInFile", "ImportRequest", "ImportTarget", "LinkRequest", "ManifestFile",
        "ManifestMember", "ManifestSidecar", "MoveRequest", "NewPersonalLibrary",
        "NewPersonalPassword", "NewProfile", "PersonalLibraryColor", "PersonalPassword",
        "Placement", "PreflightRequest", "ProfilePatch", "ProgressPatch", "ReadingChoice",
        "Recover", "RecoverPersonalLibrary", "Seat", "SeriesPatch", "SeriesProgressPatch",
        "Splice", "UnlockCommonLibrary",
    )},
    **{name: SLICE for name in (
        "DropListing", "Error", "Format", "Moved", "NameTaken", "Open", "ReadingExport",
        "ReadingPreferences", "RecoveryCode",
    )},
}

ROOT = Path(__file__).resolve().parent.parent
CONTRACT = ROOT / "contract" / "openapi.yaml"
SOURCE = ROOT / "desktop" / "src" / "Api.cpp"

# `field.text(u"workId"_s)` and friends. The name is what sits inside the quotes, and it is
# the only thing here that has to match the contract.
#
# The spelling has changed three times: `_L1`, then `_ascii`, now `u"…"_s` — the client went
# to UTF-16 everywhere so that no literal has to be judged ASCII by a human. The first time,
# this line was not renamed with it: the guard went on running and quietly matched nothing, so
# every field looked read. The second and third times it said so itself, which is the whole
# point of `body_of` refusing a function it reads nothing out of. A guard that can silently
# see nothing is worth no more than no guard.
#
# Only a literal handed over as an argument counts as a field read — `.text(u"x"_s)`,
# `facetsUnder(from, u"x"_s)` — not one assigned or compared. Every `u"x"_s` of the body did, a
# label or a message included, and a field whose name something else repeated was reported read.
READS = re.compile(r'[(,]\s*u"([A-Za-z][A-Za-z0-9]*)"_s')


def body_of(source: str, name: str) -> str:
    """The braces of one function, found by counting them from its opening one."""
    starts = list(re.finditer(rf"\b{re.escape(name)}\s*\([^)]*\)\s*\n?\{{", source))
    if not starts:
        raise SystemExit(f"cannot find {name}() in {SOURCE} — this guard needs updating")
    if len(starts) > 1:
        # The first one would be read and the others never: the fields of an overload would
        # count as read or unread by whichever came first.
        raise SystemExit(f"{name}() is defined {len(starts)} times in {SOURCE} — say which this guard reads")
    start = starts[0]
    # Counted on the source without its strings and comments: a `"{"` in a message moved the count.
    quiet = masked(source)
    end = matching_brace(quiet, start.end() - 1)
    if end >= len(quiet):
        raise SystemExit(f"{name}() has unbalanced braces")
    return source[start.end():end]


def unsorted_schemas(schemas: dict) -> list[str]:
    """Contract schemas that are neither watched nor ignored, and listed names that are gone."""
    known = set(WATCHED) | set(IGNORED)
    return sorted(
        [f"{name} — in the contract, watched nowhere and ignored nowhere" for name in schemas if name not in known]
        + [f"{name} — ignored here, and the contract no longer has it" for name in IGNORED if name not in schemas]
        + [f"{name} — both watched and ignored" for name in set(WATCHED) & set(IGNORED)]
    )


def judge(name: str, depth: str, schema, read: set) -> tuple[bool, str]:
    """(behind, the line to print) for one watched schema."""
    if schema is None:
        return True, f"✗ {name} — the contract no longer has this schema"
    declared = list((schema.get("properties") or {}).keys())
    if not declared:
        # `allOf` or a `$ref` has no `properties` of its own: "all 0 fields read" in green
        # was what this printed for a schema it could not see into.
        return True, f"✗ {name} — declares no properties of its own, so this guard sees no field to check"
    unread = [field for field in declared if field not in read]
    if depth == "whole":
        if unread:
            return True, f"✗ {name} — declared but never read: {', '.join(unread)}"
        return False, f"✓ {name} — all {len(declared)} fields read"
    taken = len(declared) - len(unread)
    return False, (f"· {name} — {taken}/{len(declared)} read on purpose"
                   + (f", left: {', '.join(unread)}" if unread else ""))


def main() -> int:
    contract = yaml.safe_load(CONTRACT.read_text(encoding="utf-8"))
    schemas = contract["components"]["schemas"]
    # `Api.cpp` and, beside it, `ApiImport.cpp` — the reader of an import is a file of its own,
    # and a guard that read only the first would call every import field unread.
    source = "\n".join(path.read_text(encoding="utf-8")
                       for path in (SOURCE, SOURCE.with_name("ApiImport.cpp")) if path.exists())
    within = {fn: set(READS.findall(body_of(source, fn)))
              for fn in {fn for _, fns in WATCHED.values() for fn in fns}}

    # A function that parses a schema reads at least one field out of it. None at all does not
    # mean the client forgot everything — it means this script stopped recognising how fields
    # are written, and is about to report every schema as broken for the wrong reason.
    blind = sorted(fn for fn, names in within.items() if not names)
    if blind:
        print(f"✗ this guard is broken, not the client: it read no field at all out of "
              f"{', '.join(blind)}.\n  {READS.pattern} no longer matches how Api.cpp names "
              f"a field.")
        return 2

    behind = False
    for name, (depth, functions) in WATCHED.items():
        read = set().union(*(within[fn] for fn in functions))
        failed, line = judge(name, depth, schemas.get(name), read)
        behind = behind or failed
        print(line)

    for line in unsorted_schemas(schemas):
        print(f"✗ {line}")
        behind = True

    if behind:
        print("\nThe contract moved and the client did not. Teach Api.cpp the new fields, or"
              "\nmove the schema to `part` here and say in a comment why the slice is right;"
              "\na schema the client does not read goes in IGNORED, with the reason.")
        return 1

    print("\nThe client knows the contract.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
