#!/usr/bin/env python3
"""Refuses a debugging line left in any of the four blocks.

A debugging line is written to be read once and deleted the same minute. One was not: it was
added to find why a QML binding evaluated to false, the removal missed it because the lines
around it had moved, and it was committed, built, and printed into the terminal of the person
running the application — where it read as something the program had to say.

    qml: SONDE stage -> 1 moving -> false

What this refuses, and what it leaves alone, is the whole of the rule:

    qml       console.log, console.warn, console.debug, anything on console
    desktop   qDebug, qInfo, qCDebug, std::cout/cerr/clog, printf, fprintf, puts — outside main.cpp
    server    dbg!, print!/println!/eprint!/eprintln! and io::stdout()/stderr() — outside main.rs
              and the password prompt of cli/profile.rs
    android   Log.*, println, printStackTrace

**`qWarning` and `qCritical` stay.** They are how this client says a singleton could not be
resolved or an answer could not be read — diagnostics the program means to emit, written for
somebody reading a journal. A rule that swept them away would be a rule with exceptions, and
a rule with exceptions is a judgement somebody has to make every time.

`println!` is the same distinction one language over: `main.rs` is a command-line program and
says its version, its usage and what a scan found. Nowhere else has a terminal to write to. The
other spellings of the same line are refused with it (`print!`, `eprint!`, a handle taken on
`io::stderr()`): a rule that lists one macro is passed by writing the next one. `desktop/src/main.cpp`
likewise prints the version.

**Only the shipped code is read.** The server's `tests/` and `examples/` print tables of timings
and of what a conversion gave, on purpose, when asked with `--nocapture` or run by hand; what
they print reaches nobody running the application.

**It refuses to see nothing.** Each of the four blocks must yield files; a path that stopped
matching would otherwise pass in silence and go on passing — which is what
`client_knows_the_contract.py` was doing the first time its own regex was renamed out from
under it.

**Both jobs reach it.** `ctest` runs it in `desktop-coverage`, and the `tools` job
runs `tools/test_guards.py`, whose last case is this guard against the real
tree — so a `dbg!` added in a server-only pull request is refused by that job
rather than waiting for somebody to touch the client.

    tools/nothing_talks_to_the_console.py

Exits non-zero, listing every place with its line.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class Block:
    """One block, the files it is read from, and what it may not say."""

    def __init__(self, name: str, where: Path, suffixes: tuple[str, ...], speaks: re.Pattern,
                 spared: tuple[str, ...] = ()):
        """`spared` are paths relative to `where`, not file names: a second `main.rs` deeper
        down is not the command line."""
        self.name = name
        self.where = where
        self.suffixes = suffixes
        self.speaks = speaks
        self.spared = spared

    def files(self) -> list[Path]:
        found = [f for s in self.suffixes for f in self.where.rglob(f"*{s}")]
        return sorted(f for f in found if f.relative_to(self.where).as_posix() not in self.spared)


BLOCKS = [
    # The object and not one of its methods: `log`, `warn`, `debug`, `trace` and whatever Qt
    # adds next are the same mistake, and listing them by name lets the next one through.
    Block("qml", ROOT / "desktop" / "qml", (".qml",), re.compile(r"\bconsole\s*\.")),
    # `qWarning` and `qCritical` are not here, as the docstring says; the C and C++ streams are,
    # because `std::cout << x` is the same line as `qDebug() << x` to whoever runs the program.
    Block("desktop", ROOT / "desktop" / "src", (".cpp", ".h"),
          re.compile(r"\bq(?:C?Debug|Info)\s*\(|\bstd::c(?:out|err|log)\b|\b(?:f?printf|puts)\s*\("),
          spared=("main.cpp",)),
    # `main.rs` is a command-line program: it says its version, its usage, and what a scan
    # found. Nothing else in the server has a terminal to write to.
    Block("server", ROOT / "server" / "src", (".rs",),
          re.compile(r"\bdbg!|\b(?:e?print(?:ln)?)!|\bio::std(?:out|err)\s*\("),
          # The one prompt of the administration commands, written to stderr so that a pipe on
          # stdout carries only the answer.
          spared=("main.rs", "cli/profile.rs")),
    # The phone's own log is read by whoever plugs it in, and `printStackTrace` writes to it
    # without a tag: nothing in the application has anything to say there.
    Block("android", ROOT / "android" / "app" / "src" / "main", (".kt",),
          re.compile(r"\bLog\s*\.|\bprintln\s*\(|\.printStackTrace\s*\(")),
]


def said(block: Block) -> list[tuple[Path, int, str]]:
    found: list[tuple[Path, int, str]] = []
    for file in block.files():
        for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), 1):
            if block.speaks.search(line):
                found.append((file, number, line.strip()))
    return found


def main() -> int:
    blind = [b.name for b in BLOCKS if not b.files()]
    if blind:
        print(
            "✗ this guard is broken, not the client: it read no file at all for "
            f"{', '.join(blind)}. Something moved, and a guard that sees nothing passes "
            "everything.",
            file=sys.stderr,
        )
        return 2

    spoke: list[tuple[Path, int, str]] = []
    read = 0
    for block in BLOCKS:
        read += len(block.files())
        spoke += said(block)

    if not spoke:
        print(f"✓ {read} file(s) across four blocks — none of them talks to the console")
        return 0

    for file, number, line in spoke:
        print(f"✗ {file.relative_to(ROOT)}:{number} — {line}", file=sys.stderr)
    print(
        f"\n{len(spoke)} debugging line(s). One of these reached the terminal of somebody "
        "running the application, where it read as something the program had to say.",
        file=sys.stderr,
    )
    return 1


if __name__ == "__main__":
    sys.exit(main())
