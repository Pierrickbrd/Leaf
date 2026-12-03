"""crate_licenses.py, on a dependency graph made up here so that each rule is visible."""

import contextlib
import pathlib
import shutil
import tempfile
import unittest
from unittest import mock

import crate_licenses


def package(folder, name, licence="MIT", files=("LICENSE-MIT",)):
    source = pathlib.Path(folder, "registry", name)
    source.mkdir(parents=True)
    (source / "Cargo.toml").write_text("")
    (source / "src.rs").write_text("")
    for file in files:
        (source / file).write_text(f"{name} {file}\n")
    return {"id": name, "name": name, "version": "1.0.0", "license": licence,
            "manifest_path": str(source / "Cargo.toml")}


def edge(target, kind=None):
    return {"pkg": target, "dep_kinds": [{"kind": kind}]}


def graph(folder):
    """root links `a`, builds with `b`, tests with `c`; `a` links `d`."""
    packages = [package(folder, "root"), package(folder, "a"), package(folder, "b"),
                package(folder, "c"), package(folder, "d", files=())]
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
        self.assertIn("| d | 1.0.0 | MIT | none shipped with the crate |", index)

    def test_only_licence_files_are_copied(self):
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["packages"][1] = package(folder + "/x", "a", files=("COPYING", "NOTICE.txt", "README.md"))
            out = pathlib.Path(folder, "out")
            crate_licenses.collect(meta, out)
            copied = sorted(f.name for f in (out / "a-1.0.0").iterdir())
        self.assertEqual(copied, ["COPYING", "NOTICE.txt"])

    def test_a_graph_with_nothing_linked_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            meta = graph(folder)
            meta["resolve"]["nodes"][0]["deps"] = [edge("c", "dev")]
            with self.assertRaises(SystemExit):
                crate_licenses.collect(meta, pathlib.Path(folder, "out"))


class WritesOnlyWhereItIsRun(unittest.TestCase):
    def test_a_folder_inside_is_written(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.chdir(folder), \
                mock.patch.object(crate_licenses, "metadata", return_value=graph(folder)):
            with contextlib.redirect_stdout(None):
                crate_licenses.main(["x", "doc/crates"])
            self.assertTrue(pathlib.Path(folder, "doc", "crates", "README.md").is_file())

    def test_a_folder_above_is_refused(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.chdir(folder):
            with self.assertRaises(SystemExit) as refused:
                crate_licenses.main(["x", "../crates"])
            self.assertIn("is outside", str(refused.exception))
            self.assertFalse(pathlib.Path(folder).parent.joinpath("crates").exists())

    def test_an_absolute_folder_elsewhere_is_refused(self):
        with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryDirectory() as elsewhere, \
                contextlib.chdir(folder):
            with self.assertRaises(SystemExit):
                crate_licenses.main(["x", elsewhere])
            self.assertEqual(list(pathlib.Path(elsewhere).iterdir()), [])


@unittest.skipUnless(shutil.which("cargo"), "cargo reads the real dependency graph")
class ReadsTheRealServer(unittest.TestCase):
    def test_the_server_links_crates_and_each_has_a_licence(self):
        crates = crate_licenses.linked(crate_licenses.metadata())
        self.assertGreater(len(crates), 50)
        self.assertTrue(all(c.get("license") for c in crates), [c["name"] for c in crates if not c.get("license")])


if __name__ == "__main__":
    unittest.main()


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
