#!/usr/bin/env python3
"""Gathers the licences of the crates linked into the server, for a release to carry.

The server is one static binary: every crate it is built from travels inside it, and most
of their licences (MIT above all) ask for their notice to travel with every copy. This
copies each crate's licence files out of cargo's registry and writes an index of what was
copied, so that the leaf-server package can hold both.

Only the crates the binary links are listed — normal and build dependencies reachable from
the server, on the platform being built — never the ones only the tests use.

    (mkdir -p <folder> && cd <folder> && python3 …/tools/crate_licenses.py)

LEAF_TARGET names the platform the server is built for, when it is not this machine's: the
static build links mimalloc, which a glibc build does not, and Windows links its own crates.

It writes into the folder it is run from and takes no path: given one, it wrote wherever
`../..` or an absolute path pointed, and a check that the path stayed inside was still a path
read from the command line, which the analyser reported as a traversal at both writes.
"""

import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "server" / "Cargo.toml"
LICENCE_FILE = re.compile(r"^(licen[cs]e|copying|notice|copyright|unlicense)([-._].*)?$", re.I)


def target_triple():
    """The platform the binary is built for: LEAF_TARGET, or this machine's."""
    return os.environ.get("LEAF_TARGET") or host_triple()


def host_triple():
    out = subprocess.run(["rustc", "-vV"], capture_output=True, text=True, check=True).stdout
    return next(line.split(": ", 1)[1] for line in out.splitlines() if line.startswith("host: "))


def metadata():
    out = subprocess.run(
        ["cargo", "metadata", "--format-version", "1", "--locked",
         "--manifest-path", str(MANIFEST), "--filter-platform", target_triple()],
        # UTF-8 said outright: on Windows `text=True` decodes with the console's code page, and a
        # crate whose author is named with an accent made `cargo metadata` unreadable there.
        capture_output=True, text=True, encoding="utf-8", check=True,
    ).stdout
    return json.loads(out)


def linked(meta):
    """The packages the binary links: reachable from the root through dependencies that
    are not development-only."""
    resolve = meta["resolve"]
    nodes = {node["id"]: node for node in resolve["nodes"]}
    seen, todo = set(), [resolve["root"]]
    while todo:
        current = todo.pop()
        if current in seen:
            continue
        seen.add(current)
        for dep in nodes[current]["deps"]:
            if any(kind["kind"] in (None, "build") for kind in dep["dep_kinds"]):
                todo.append(dep["pkg"])
    seen.discard(resolve["root"])
    packages = {package["id"]: package for package in meta["packages"]}
    return sorted((packages[i] for i in seen), key=lambda p: (p["name"], p["version"]))


# Licences whose text must travel with the copy. A crate under one of these that ships no file of
# it is a notice the release would not carry, and said "none shipped with the crate" in a table
# nobody reads: `libwebp-sys` bundles libwebp (BSD) under `vendor/COPYING`, which a search of the
# crate's top folder never saw.
NEEDS_ITS_TEXT = re.compile(r"\b(MIT|BSD|Apache|ISC)", re.I)


def licence_files(source):
    """`(name to copy as, path)` for every licence file of a crate: those at its top, those of a
    `LICENSES/` folder (the REUSE layout), and those of the `vendor/` code it bundles — copied as
    `vendor-<name>`, since two folders can hold a `COPYING` each."""
    found = [(f.name, f) for f in sorted(source.iterdir()) if f.is_file() and LICENCE_FILE.match(f.name)]
    reuse = source / "LICENSES"
    if reuse.is_dir():
        found += [(f.name, f) for f in sorted(reuse.iterdir()) if f.is_file()]
    bundled = source / "vendor"
    if bundled.is_dir():
        found += [(f"vendor-{f.name}", f) for f in sorted(bundled.iterdir())
                  if f.is_file() and LICENCE_FILE.match(f.name)]
    return found


def is_a_macro(crate):
    """A crate that only runs while compiling: its code is not in the binary, only what it wrote."""
    return any("proc-macro" in target["kind"] for target in crate.get("targets", []))


def collect(meta, out):
    """Copies each linked crate's licence files under `out` and writes `out/README.md`.
    Returns the number of crates listed."""
    crates = linked(meta)
    if not crates:
        # Nothing reachable means the graph was read wrongly, not that the server links
        # nothing: an empty notice must not pass for a complete one.
        raise SystemExit("crate_licenses: no linked crate found; the metadata was misread")
    out.mkdir(parents=True, exist_ok=True)
    lines = [
        "# Crates linked into leaf-server",
        "",
        "Each crate below is compiled into the server binary. Its licence files are in the",
        "folder named after it.",
        "",
        "| Crate | Version | Licence | Files |",
        "|---|---|---|---|",
    ]
    for crate in crates:
        source = pathlib.Path(crate["manifest_path"]).parent
        folder = out / f"{crate['name']}-{crate['version']}"
        files = licence_files(source)
        licence = crate.get("license") or crate.get("license_file") or "see the crate"
        if files:
            folder.mkdir(exist_ok=True)
            for name, file in files:
                shutil.copyfile(file, folder / name)
        elif NEEDS_ITS_TEXT.search(licence) and not is_a_macro(crate):
            raise SystemExit(
                f"crate_licenses: {crate['name']} {crate['version']} is under {licence} and ships "
                "no licence file: its notice would not travel with the server. Name where it is."
            )
        names = ", ".join(name for name, _ in files) or (
            "none: a compile-time macro, nothing of it is linked" if is_a_macro(crate)
            else "none shipped with the crate")
        lines.append(f"| {crate['name']} | {crate['version']} | {licence} | {names} |")
    (out / "README.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return len(crates)


def main(argv):
    if len(argv) != 1:
        raise SystemExit("usage: tools/crate_licenses.py, run from the folder to write in")
    count = collect(metadata(), pathlib.Path.cwd())
    print(f"{count} crates")


if __name__ == "__main__":
    main(sys.argv)
