"""`check_sums.sh`: a downloaded release file is trusted only if the sums name it."""

import hashlib
import pathlib
import subprocess
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).resolve().parent / "check_sums.sh"


def a_folder(folder, files, listed=None):
    """Writes `files` and a SHA256SUMS naming `listed` (all of them by default)."""
    root = pathlib.Path(folder)
    for name, content in files.items():
        (root / name).write_bytes(content)
    lines = [
        f"{hashlib.sha256(files[name]).hexdigest()}  {name}"
        for name in (files if listed is None else listed)
    ]
    (root / "SHA256SUMS").write_text("\n".join(lines) + "\n")
    return root


def check(folder):
    return subprocess.run([str(SCRIPT), str(folder)], capture_output=True, text=True, check=False)


class ChecksTheDownloads(unittest.TestCase):
    def test_files_that_match_their_sums_pass(self):
        with tempfile.TemporaryDirectory() as folder:
            a_folder(folder, {"a.deb": b"one", "b.rpm": b"two"})
            self.assertEqual(check(folder).returncode, 0)

    def test_a_file_the_sums_do_not_name_is_refused(self):
        # The old `--ignore-missing` run passed: it only verified what the list named.
        with tempfile.TemporaryDirectory() as folder:
            a_folder(folder, {"a.deb": b"one", "late.deb": b"added by hand"}, listed=["a.deb"])
            result = check(folder)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("late.deb is not in SHA256SUMS", result.stderr)

    def test_a_file_that_differs_from_its_sum_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            root = a_folder(folder, {"a.deb": b"one"})
            (root / "a.deb").write_bytes(b"tampered")
            self.assertNotEqual(check(folder).returncode, 0)

    def test_a_folder_with_only_the_sums_is_refused(self):
        # A download that fetched nothing matched every pattern of an empty list.
        with tempfile.TemporaryDirectory() as folder:
            a_folder(folder, {})
            self.assertNotEqual(check(folder).returncode, 0)

    def test_a_folder_without_sums_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            (pathlib.Path(folder) / "a.deb").write_bytes(b"one")
            self.assertNotEqual(check(folder).returncode, 0)


if __name__ == "__main__":
    unittest.main()
