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

**A translation holds the arguments of the source.** `%1$s` missing from a translation formats
without the title it was meant to carry, and one the source lacks makes `String.format` throw
at the moment the screen is drawn: `formatted="false"` marks a string that is not a format.
Compared as the set of arguments (`%s` numbered in order, `%2$d` as written), over the whole
of a plural, whose quantities do not all name the number.

**It refuses to see nothing.** Fewer than two translations found is a guard that has stopped
matching its paths, and says so rather than passing; so does a `values-<language>` folder with
no `strings.xml` in it, which is a language the application ships and says nothing in, and a
count of translations read that is not the count of language folders there.

    tools/android_speaks_every_language.py

Exits non-zero, listing every gap.
"""

import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / "android" / "app" / "src" / "main" / "res"


# `values-de`, `values-pt-rBR`: a language. `values-night`, `values-v26` and `values-w600dp` are
# qualifiers of the same language and are not translations.
LANGUAGE = re.compile(r"values-[a-z]{2,3}(-r[A-Z]{2})?$")
SPECIFIER = re.compile(r"%(?:(\d+)\$)?[-#+ 0,(]*(?:[1-9]\d*)?(?:\.\d+)?[a-zA-Z]")


def entries_of(file: Path) -> dict[str, ET.Element]:
    found: dict[str, ET.Element] = {}
    for node in ET.parse(file).getroot():
        if node.get("translatable") == "false":
            continue
        if node.tag in ("string", "plurals", "string-array") and node.get("name"):
            found[node.get("name")] = node
    return found


def names_of(file: Path) -> set[str]:
    return set(entries_of(file))


def arguments(node: ET.Element) -> set[tuple[int, str]]:
    """The arguments a string formats: `(position, conversion)`, an unnumbered `%s` taking the
    next position in order. Every item of a plural or an array counts, and `%%` is no argument."""
    found: set[tuple[int, str]] = set()
    for text in ["".join(node.itertext())] if node.tag == "string" else ["".join(i.itertext()) for i in node]:
        following = 0
        for spec in SPECIFIER.finditer(text.replace("%%", "")):
            if spec.group(1):
                found.add((int(spec.group(1)), spec.group(0)[-1]))
            else:
                following += 1
                found.add((following, spec.group(0)[-1]))
    return found


def mismatched_arguments(source: dict[str, ET.Element], had: dict[str, ET.Element], where) -> list[str]:
    lines = []
    for name in sorted(set(source) & set(had)):
        if "false" in (source[name].get("formatted"), had[name].get("formatted")):
            continue
        wanted, found = arguments(source[name]), arguments(had[name])
        if wanted != found:
            lines.append(f"✗ {where}: « {name} » formats {sorted(found)}, the source {sorted(wanted)}")
    return lines


def gaps(res: Path) -> tuple[list[str], int]:
    """The lines to say, and how many translations were read."""
    entries = entries_of(res / "values" / "strings.xml")
    source = set(entries)
    lines: list[str] = []
    read = 0
    for folder in sorted(p for p in res.glob("values-*") if p.is_dir() and LANGUAGE.fullmatch(p.name)):
        file = folder / "strings.xml"
        if not file.is_file():
            lines.append(f"✗ {folder.name}: a language the application ships, with no strings.xml")
            continue
        read += 1
        translated = entries_of(file)
        had = set(translated)
        where = file.relative_to(res).parent
        for name in sorted(source - had):
            lines.append(f"✗ {where}: « {name} » is not translated")
        for name in sorted(had - source):
            lines.append(f"✗ {where}: « {name} » is not in the source")
        lines += mismatched_arguments(entries, translated, where)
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
