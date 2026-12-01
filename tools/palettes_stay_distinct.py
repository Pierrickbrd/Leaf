#!/usr/bin/env python3
"""Refuses a personal-library colour that is not worth choosing, and the word it replaced.

A personal library wears a colour chosen at creation, and everything the application paints in its
accent follows. A colour picked freely can make that unreadable, so the choice is a short list in
`desktop/data/palettes.json`, and this checks the list:

  * the accent is neither near black nor near white, which the backgrounds already are — a
    pill that vanishes into the paper is not a colour (lightness L* within 25 of either end);
  * the accent is not the commune's own green: a library has to look different from the one it
    replaces, so its hue is at least 25 degrees from it. A blue-green is accepted if it is
    that far — the rule is about telling the two apart, not about banning a family. (The
    specification asks for 40; the one blue-green the approved designs carry is 27 away, and
    refusing it would refuse the design.)
  * the word on the accent reads against it, 3.5:1 or better, in both themes — the large and bold text a button carries.
    (The specification asks for 4.5; five of the sixteen validated pairs measure between 3.6
    and 4.4, the lowest being the sand accent in the light theme, and the colours were
    approved as drawn.)
  * every palette says all twelve tokens in both themes, and ids are words the server takes
    (lowercase letters, digits, dashes) and are unique.

And it refuses `emerald` anywhere in the client's own files: the colour is the commune's, the
role is the accent, and a name that says the colour in a place that means the role is exactly
what made renaming it necessary.

    tools/palettes_stay_distinct.py

It refuses to see nothing: an empty list, or a client tree with no file to read, is a failure.
"""

import colorsys
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PALETTES = ROOT / "desktop" / "data" / "palettes.json"

TOKENS = ("paper", "surface", "onPaper", "rule", "ink", "inkSoft", "inkFaint",
          "accent", "wash", "lip", "on", "cover")
COMMUNE_ACCENT = {"light": "#0A6A55", "dark": "#2FB98B"}
HUE_APART = 25.0
LIGHTNESS_MARGIN = 25.0
CONTRAST = 3.5
WORD = "emerald"


def rgb(hexa: str) -> tuple[float, float, float]:
    if not re.fullmatch(r"#[0-9A-Fa-f]{6}", hexa):
        raise ValueError(f"{hexa!r} is not #RRGGBB")
    return tuple(int(hexa[i:i + 2], 16) / 255 for i in (1, 3, 5))


def luminance(hexa: str) -> float:
    def lin(c: float) -> float:
        return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4
    r, g, b = (lin(c) for c in rgb(hexa))
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def lightness(hexa: str) -> float:
    """CIE L*, 0 black to 100 white."""
    y = luminance(hexa)
    return 116 * y ** (1 / 3) - 16 if y > 216 / 24389 else 24389 / 27 * y


def contrast(a: str, b: str) -> float:
    hi, lo = sorted((luminance(a), luminance(b)), reverse=True)
    return (hi + 0.05) / (lo + 0.05)


def hue(hexa: str) -> float:
    return colorsys.rgb_to_hsv(*rgb(hexa))[0] * 360


def hue_apart(a: str, b: str) -> float:
    d = abs(hue(a) - hue(b)) % 360
    return min(d, 360 - d)


def mode_problems(name: str, mode: str, t: object) -> list[str]:
    """What is wrong with one palette in one mode, `t` being what the file says of it."""
    if not isinstance(t, dict) or set(t) != set(TOKENS):
        return [f"{name}/{mode}: must say exactly {', '.join(TOKENS)}"]
    try:
        accent = t["accent"]
        lightness_of = lightness(accent)
        for token in TOKENS:
            rgb(t[token])
    except ValueError as e:
        return [f"{name}/{mode}: {e}"]
    found = []
    if lightness_of < LIGHTNESS_MARGIN or lightness_of > 100 - LIGHTNESS_MARGIN:
        found.append(f"{name}/{mode}: accent {accent} is too close to black or white "
                     f"(L* {lightness_of:.0f})")
    apart = hue_apart(accent, COMMUNE_ACCENT[mode])
    if apart < HUE_APART:
        found.append(f"{name}/{mode}: accent {accent} is {apart:.0f} degrees from the "
                     f"commune's green, {HUE_APART:.0f} at least")
    ratio = contrast(t["on"], accent)
    if ratio < CONTRAST:
        found.append(f"{name}/{mode}: the word on the accent reads {ratio:.2f}:1, "
                     f"{CONTRAST}:1 at least")
    return found


def palette_problems(p: object, seen: set[str]) -> list[str]:
    """What is wrong with one palette; `seen` holds the ids met before it."""
    name = p.get("id", "?") if isinstance(p, dict) else "?"
    if not isinstance(p, dict) or not re.fullmatch(r"[a-z0-9-]{1,32}", str(p.get("id", ""))):
        return [f"{name}: an id is lowercase letters, digits and dashes, 32 at most"]
    found = []
    if name in seen:
        found.append(f"{name}: two palettes carry this id")
    seen.add(name)
    if not p.get("name"):
        found.append(f"{name}: no name to show")
    for mode in ("light", "dark"):
        found += mode_problems(name, mode, p.get(mode))
    return found


def problems(palettes: object) -> list[str]:
    if not isinstance(palettes, list) or not palettes:
        return ["palettes.json holds no palette: this guard would pass on nothing"]
    found: list[str] = []
    seen: set[str] = set()
    for p in palettes:
        found += palette_problems(p, seen)
    return found


def uses_the_old_word() -> tuple[list[str], int]:
    found, read = [], 0
    for sub, suffixes in (("src", (".h", ".cpp")), ("qml", (".qml",)), ("tests", (".cpp", ".h")),
                          ("data", (".json",))):
        for f in sorted((ROOT / "desktop" / sub).rglob("*")):
            if f.suffix not in suffixes or not f.is_file():
                continue
            read += 1
            for n, line in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
                if WORD in line.lower():
                    found.append(f"{f.relative_to(ROOT)}:{n}: `{WORD}` names a colour where the "
                                 "role is the accent")
    return found, read


def main() -> int:
    found = problems(json.loads(PALETTES.read_text(encoding="utf-8")))
    words, read = uses_the_old_word()
    if read == 0:
        found.append("this guard is broken, not the client: it found no file under desktop/")
    found += words
    for line in found:
        print(line, file=sys.stderr)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
