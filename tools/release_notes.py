#!/usr/bin/env python3
"""Checks that a release is ready to be published, and prints its notes.

A tag publishes what VERSION says, under the notes CHANGELOG.md gives that version. Either one
missing or disagreeing would publish a release nobody can trace back: a tag `v1.0.1` over
binaries that call themselves 1.0.0, or a release page with no word of what changed.

    python3 tools/release_notes.py [<tag>]

With a tag, refuses one that is not `v` followed by VERSION. Prints the CHANGELOG section of
that version, without its heading, and refuses a section that is missing, empty or still
marked as unreleased.
"""

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SEMVER = re.compile(r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$")


def version(root=ROOT):
    value = (root / "VERSION").read_text(encoding="utf-8").strip()
    if not SEMVER.match(value):
        raise SystemExit(f"VERSION holds {value!r}, which is not MAJOR.MINOR.PATCH")
    return value


def section(changelog, wanted):
    """The date and the lines of the `## <wanted> — <date>` section, up to the next heading,
    or None when the changelog has no such heading."""
    heading = re.compile(rf"^## {re.escape(wanted)}(?: — (.+))?$")
    lines = changelog.splitlines()
    for at, line in enumerate(lines):
        match = heading.match(line)
        if match:
            rest = lines[at + 1:]
            end = next((i for i, one in enumerate(rest) if one.startswith("## ")), len(rest))
            return match.group(1), rest[:end]
    return None


def notes(changelog, wanted):
    """The body of the `## <wanted> — <date>` section."""
    found = section(changelog, wanted)
    if found is None:
        raise SystemExit(f"CHANGELOG.md has no section for {wanted}")
    date, body = found
    if not date or date.strip().lower() == "unreleased":
        raise SystemExit(f"CHANGELOG.md: {wanted} has no release date")
    text = "\n".join(body).strip()
    if not text:
        raise SystemExit(f"CHANGELOG.md: the section for {wanted} is empty")
    return text + "\n"


def main(argv, root=ROOT):
    if len(argv) > 2:
        raise SystemExit("usage: tools/release_notes.py [<tag>]")
    current = version(root)
    if len(argv) == 2 and argv[1] != f"v{current}":
        raise SystemExit(f"tag {argv[1]} does not match VERSION {current}")
    return notes((root / "CHANGELOG.md").read_text(encoding="utf-8"), current)


if __name__ == "__main__":
    sys.stdout.write(main(sys.argv))
