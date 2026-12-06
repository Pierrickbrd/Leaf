#!/usr/bin/env python3
"""Refuses a translation of the phone application that lacks a string the French one has.

Android falls back to the French source for a string a language does not have, silently:
a phone set to Japanese shows one sentence in French in the middle of the others, and
nothing fails. This is the failure `speaks_other_languages` guards on the desktop, one block
over — there the `.ts` files say « unfinished », here a missing `<string>` says nothing.

    values/strings.xml          the source, in French: every name it holds
    values-<lang>/strings.xml   a translation: must hold all of them, and none the source lacks

A string marked `translatable="false"` is the source's alone. Plurals are compared by name,
not by quantity, since the quantities a language needs are its own.

**It refuses to see nothing.** Fewer than two translations found is a guard that has stopped
matching its paths, and says so rather than passing.

    tools/android_speaks_every_language.py

Exits non-zero, listing every gap.
"""

import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / "android" / "app" / "src" / "main" / "res"


def names_of(file: Path) -> set[str]:
    found: set[str] = set()
    for node in ET.parse(file).getroot():
        if node.get("translatable") == "false":
            continue
        if node.tag in ("string", "plurals", "string-array") and node.get("name"):
            found.add(node.get("name"))
    return found


def gaps(res: Path) -> tuple[list[str], int]:
    """The lines to say, and how many translations were read."""
    source = names_of(res / "values" / "strings.xml")
    lines: list[str] = []
    read = 0
    for file in sorted(res.glob("values-*/strings.xml")):
        read += 1
        had = names_of(file)
        where = file.relative_to(res).parent
        for name in sorted(source - had):
            lines.append(f"✗ {where}: « {name} » is not translated")
        for name in sorted(had - source):
            lines.append(f"✗ {where}: « {name} » is not in the source")
    return lines, read


def main() -> int:
    lines, read = gaps(RES)
    if read < 2:
        print(
            "✗ this guard is broken, not the application: it found "
            f"{read} translation(s) under {RES}. Something moved, and a guard that sees "
            "nothing passes everything.",
            file=sys.stderr,
        )
        return 2
    if lines:
        print("\n".join(lines), file=sys.stderr)
        print(f"\n{len(lines)} gap(s). A phone in that language shows French there.",
              file=sys.stderr)
        return 1
    print(f"✓ {read} translations, each holding every string of the source")
    return 0


if __name__ == "__main__":
    sys.exit(main())
