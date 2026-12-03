#!/usr/bin/env python3
"""Gathers the licences of the crates linked into the server, for a release to carry.

The server is one static binary: every crate it is built from travels inside it, and most
of their licences (MIT above all) ask for their notice to travel with every copy. This
copies each crate's licence files out of cargo's registry and writes an index of what was
copied, so that the leaf-server package can hold both.

Only the crates the binary links are listed — normal and build dependencies reachable from
the server, on the platform being built — never the ones only the tests use.

    python3 tools/crate_licenses.py <output-folder>

LEAF_TARGET names the platform the server is built for, when it is not this machine's: the
static build links mimalloc, which a glibc build does not, and Windows links its own crates.

The output folder must lie inside the folder the script is run from.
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
        capture_output=True, text=True, check=True,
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
        files = sorted(f for f in source.iterdir() if f.is_file() and LICENCE_FILE.match(f.name))
        if files:
            folder.mkdir(exist_ok=True)
            for file in files:
                shutil.copyfile(file, folder / file.name)
        names = ", ".join(f.name for f in files) or "none shipped with the crate"
        licence = crate.get("license") or "see the crate"
        lines.append(f"| {crate['name']} | {crate['version']} | {licence} | {names} |")
    (out / "README.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return len(crates)


def main(argv):
    if len(argv) != 2:
        raise SystemExit("usage: tools/crate_licenses.py <output-folder>")
    # Inside the folder it is run from, and nowhere else: the argument was taken as it came,
    # and `../..` or an absolute path wrote a README and a folder per crate wherever it
    # pointed. The analyser reported both writes as a path traversal.
    here = os.path.realpath(os.getcwd())
    out = os.path.realpath(os.path.join(here, argv[1]))
    if os.path.commonpath((here, out)) != here:
        raise SystemExit(f"crate_licenses: {argv[1]} is outside {here}")
    count = collect(metadata(), pathlib.Path(out))
    print(f"{count} crates")


if __name__ == "__main__":
    main(sys.argv)
