"""crate_licenses.py, on a dependency graph made up here so that each rule is visible."""

import contextlib
import pathlib
import shutil
import tempfile
import unittest
from unittest import mock

import crate_licenses


def package(folder, name, licence="MIT", files=("LICENSE-MIT",), macro=False):
    source = pathlib.Path(folder, "registry", name)
    source.mkdir(parents=True)
    (source / "Cargo.toml").write_text("")
    (source / "src.rs").write_text("")
    for file in files:
        (source / file).parent.mkdir(parents=True, exist_ok=True)
        (source / file).write_text(f"{name} {file}\n")
    return {"id": name, "name": name, "version": "1.0.0", "license": licence,
            "manifest_path": str(source / "Cargo.toml"),
            "targets": [{"kind": ["proc-macro" if macro else "lib"]}]}


def edge(target, kind=None):
    return {"pkg": target, "dep_kinds": [{"kind": kind}]}


def graph(folder):
    """root links `a`, builds with `b`, tests with `c`; `a` links `d`."""
    packages = [package(folder, "root"), package(folder, "a"), package(folder, "b"),
                package(folder, "c"), package(folder, "d", licence="CC0-1.0", files=())]
    nodes = [
        {"id": "root", "deps": [edge("a"), edge("b", "build"), edge("c", "dev")]},
        {"id": "a", "deps": [edge("d")]},
        {"id": "b", "deps": []},
        {"id": "c", "deps": []},
        {"id": "d", "deps": []},
    ]
    return {"packages": packages, "resolve": {"root": "root", "nodes": nodes}}


class ListsWhatTheBinaryLinks(unittest.TestCase):
    def test_development_only_crates_are_left_out(self):
        with tempfile.TemporaryDirectory() as folder:
            names = [p["name"] for p in crate_licenses.linked(graph(folder))]
        self.assertEqual(names, ["a", "b", "d"])

    def test_licence_files_are_copied_beside_an_index(self):
        with tempfile.TemporaryDirectory() as folder:
            out = pathlib.Path(folder, "out")
            self.assertEqual(crate_licenses.collect(graph(folder), out), 3)
            self.assertEqual((out / "a-1.0.0" / "LICENSE-MIT").read_text(), "a LICENSE-MIT\n")
            self.assertFalse((out / "c-1.0.0").exists())
            index = (out / "README.md").read_text()
        self.assertIn("| a | 1.0.0 | MIT | LICENSE-MIT |", index)
        self.assertIn("| d | 1.0.0 | CC0-1.0 | none shipped with the crate |", index)

    def test_only_licence_files_are_copied(self):
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["packages"][1] = package(folder + "/x", "a", files=("COPYING", "NOTICE.txt", "README.md"))
            out = pathlib.Path(folder, "out")
            crate_licenses.collect(meta, out)
            copied = sorted(f.name for f in (out / "a-1.0.0").iterdir())
        self.assertEqual(copied, ["COPYING", "NOTICE.txt"])

    def test_a_crate_that_needs_its_text_and_ships_none_stops_the_release(self):
        # "none shipped with the crate" in a table nobody reads let an MIT or BSD notice go missing.
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["packages"][4]["license"] = "MIT/Apache-2.0"
            with self.assertRaises(SystemExit) as refused:
                crate_licenses.collect(meta, pathlib.Path(folder, "out"))
        self.assertIn("d 1.0.0 is under MIT/Apache-2.0 and ships no licence file", str(refused.exception))

    def test_a_macro_that_runs_only_while_compiling_may_ship_none(self):
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["packages"][4] = package(folder + "/m", "d", files=(), macro=True)
            crate_licenses.collect(meta, pathlib.Path(folder, "out"))
            index = pathlib.Path(folder, "out", "README.md").read_text()
        self.assertIn("a compile-time macro, nothing of it is linked", index)

    def test_the_licence_of_the_code_a_crate_bundles_travels_too(self):
        # `libwebp-sys` holds libwebp (BSD) in `vendor/COPYING`, and its own folder holds none.
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["packages"][4] = package(folder + "/w", "d", files=("vendor/COPYING", "vendor/main.c"))
            out = pathlib.Path(folder, "out")
            crate_licenses.collect(meta, out)
            copied = sorted(f.name for f in (out / "d-1.0.0").iterdir())
        self.assertEqual(copied, ["vendor-COPYING"])

    def test_the_licences_folder_of_the_reuse_layout_is_copied(self):
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["packages"][4] = package(folder + "/r", "d", files=("LICENSES/MIT.txt", "LICENSES/Apache-2.0.txt"))
            out = pathlib.Path(folder, "out")
            crate_licenses.collect(meta, out)
            copied = sorted(f.name for f in (out / "d-1.0.0").iterdir())
        self.assertEqual(copied, ["Apache-2.0.txt", "MIT.txt"])

    def test_a_graph_with_nothing_linked_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["resolve"]["nodes"][0]["deps"] = [edge("c", "dev")]
            with self.assertRaises(SystemExit):
                crate_licenses.collect(meta, pathlib.Path(folder, "out"))


class WritesOnlyWhereItIsRun(unittest.TestCase):
    def test_the_folder_it_is_run_from_is_written(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.chdir(folder), \
                mock.patch.object(crate_licenses, "metadata", return_value=graph(folder)):
            with contextlib.redirect_stdout(None):
                crate_licenses.main(["x"])
            self.assertTrue(pathlib.Path(folder, "README.md").is_file())

    def test_a_path_is_refused_and_nothing_is_written(self):
        with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryDirectory() as elsewhere, \
                contextlib.chdir(folder):
            with self.assertRaises(SystemExit):
                crate_licenses.main(["x", elsewhere])
            self.assertEqual(list(pathlib.Path(elsewhere).iterdir()), [])
            self.assertEqual(list(pathlib.Path(folder).iterdir()), [])


@unittest.skipUnless(shutil.which("cargo"), "cargo reads the real dependency graph")
class ReadsTheRealServer(unittest.TestCase):
    def test_the_server_links_crates_and_each_has_a_licence(self):
        crates = crate_licenses.linked(crate_licenses.metadata())
        self.assertGreater(len(crates), 50)
        # A crate may name its licence by a file only (`license-file`): it is a licence all the same.
        self.assertTrue(all(c.get("license") or c.get("license_file") for c in crates),
                        [c["name"] for c in crates if not (c.get("license") or c.get("license_file"))])

    def test_every_crate_the_server_links_ships_a_notice_or_runs_only_while_compiling(self):
        # The collection itself, on the real graph: it raises on the first crate that breaks the rule.
        with tempfile.TemporaryDirectory() as folder:
            count = crate_licenses.collect(crate_licenses.metadata(), pathlib.Path(folder))
        self.assertGreater(count, 50)


class TheTargetIsTheBuildsNotTheMachines(unittest.TestCase):
    """The static server links mimalloc and the Windows one `windows-sys`: listed for this
    machine's platform, a glibc host, both were left out of the notices that ship with them."""

    def test_leaf_target_names_the_platform(self):
        with mock.patch.dict("os.environ", {"LEAF_TARGET": "aarch64-unknown-linux-musl"}):
            self.assertEqual(crate_licenses.target_triple(), "aarch64-unknown-linux-musl")

    def test_without_it_the_platform_is_this_machines(self):
        with mock.patch.dict("os.environ", {}, clear=True), \
                mock.patch.object(crate_licenses, "host_triple", return_value="x86_64-unknown-linux-gnu"):
            self.assertEqual(crate_licenses.target_triple(), "x86_64-unknown-linux-gnu")


if __name__ == "__main__":
    unittest.main()
