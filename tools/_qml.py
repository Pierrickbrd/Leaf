"""What the guards that read QML (and the C++ beside it) share: which files, and how to count
braces without being fooled.

Five guards counted `{` and `}` on whole lines of text. A brace inside a string
(`text: "{"`, `"%1 {0}"`) or a comment (`// closes the } above`) moved the count, and the block
a guard thought it was reading ended early or late: a `TapHandler` was judged by the lines of the
next one, a `Rectangle` by a `clip` that belonged to a sibling. Nothing failed; the guard was
simply wrong about which lines were whose. They count here instead, once.

`masked` keeps the length of the source and every newline, so an index or a line number found in
the masked text is the same in the original.
"""

from pathlib import Path


def qml_files(folder: Path) -> list[Path]:
    """Every `.qml` under the folder, sub-folders included: a `qml/components/` added later is
    read, not skipped by a glob that stopped at the first level."""
    return sorted(folder.rglob("*.qml"))


def masked(source: str) -> str:
    """The source with the inside of every string and every comment replaced by spaces."""
    out = list(source)
    i, size = 0, len(source)
    while i < size:
        two = source[i:i + 2]
        if two in ("//", "/*"):
            i = _blank(out, i, _comment_end(source, i, two))
        elif source[i] in "\"'`":
            end = _string_end(source, i)
            _blank(out, i + 1, min(end, size))
            i = end + 1
        else:
            i += 1
    return "".join(out)


def _comment_end(source: str, start: int, opening: str) -> int:
    """Where the comment begun at `start` stops: the end of the line, or past its `*/`."""
    size = len(source)
    if opening == "//":
        end = source.find("\n", start)
        return size if end == -1 else end
    end = source.find("*/", start + 2)
    return size if end == -1 else end + 2


def _string_end(source: str, start: int) -> int:
    """The index of the quote closing the string opened at `start`, or of the newline that ends a
    string never closed, so that one stray quote cannot blank the rest of the file."""
    quote, size = source[start], len(source)
    j = start + 1
    while j < size and source[j] != quote:
        # An escaped quote does not end it.
        if source[j] == "\\":
            j += 1
        elif source[j] == "\n" and quote != "`":
            break
        j += 1
    return j


def _blank(out: list[str], start: int, end: int) -> int:
    for k in range(start, end):
        if out[k] != "\n":
            out[k] = " "
    return end


def matching_brace(quiet: str, opening: int) -> int:
    """The index of the `}` that closes the `{` at `opening`, in masked text; the end of the
    text when it never closes."""
    depth = 0
    for at in range(opening, len(quiet)):
        if quiet[at] == "{":
            depth += 1
        elif quiet[at] == "}":
            depth -= 1
            if depth == 0:
                return at
    return len(quiet)
