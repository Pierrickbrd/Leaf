"""release_notes.py: what a tag may publish, and the notes it publishes under."""

import pathlib
import tempfile
import unittest

import release_notes

CHANGELOG = """# Changelog

Intro.

## 1.1.0 — Unreleased

- Next.

## 1.0.0 — 2026-12-03

- First.
- Second.

## 0.1.0 — 2026-11-01

- Old.
"""


def tree(folder, version="1.0.0", changelog=CHANGELOG, listed=None):
    root = pathlib.Path(folder)
    (root / "VERSION").write_text(version + "\n")
    (root / "CHANGELOG.md").write_text(changelog)
    found = release_notes.section(changelog, version)
    listed = listed or (version, found[0] if found else "")
    metainfo = root / release_notes.METAINFO
    metainfo.parent.mkdir(parents=True)
    metainfo.write_text(
        '<component><releases><release version="%s" date="%s"/>'
        '<release version="0.1.0" date="2026-11-01"/></releases></component>' % listed)
    return root


class PrintsTheNotesOfTheVersion(unittest.TestCase):
    def test_the_section_is_printed_without_its_heading_or_the_next_one(self):
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(release_notes.main(["x", "v1.0.0"], tree(folder)), "- First.\n- Second.\n")

    def test_without_a_tag_only_the_notes_are_checked(self):
        with tempfile.TemporaryDirectory() as folder:
            self.assertIn("- Old.", release_notes.main(["x"], tree(folder, "0.1.0")))


class RefusesWhatCannotBePublished(unittest.TestCase):
    def refused(self, argv, **kwargs):
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(SystemExit) as caught:
                release_notes.main(argv, tree(folder, **kwargs))
        return str(caught.exception)

    def test_a_tag_that_is_not_the_version(self):
        self.assertIn("does not match", self.refused(["x", "v1.0.1"]))

    def test_a_tag_without_its_v(self):
        self.assertIn("does not match", self.refused(["x", "1.0.0"]))

    def test_a_version_that_is_not_semver(self):
        self.assertIn("not MAJOR.MINOR.PATCH", self.refused(["x"], version="1.0"))

    def test_a_version_the_changelog_does_not_name(self):
        self.assertIn("no section", self.refused(["x"], version="2.0.0"))

    def test_a_section_still_unreleased(self):
        self.assertIn("no release date", self.refused(["x"], version="1.1.0"))

    def test_a_metainfo_that_lists_another_version_last(self):
        self.assertIn("latest release listed is 0.9.0",
                      self.refused(["x"], listed=("0.9.0", "2026-12-03")))

    def test_a_metainfo_that_dates_it_otherwise(self):
        self.assertIn("of 2026-12-01", self.refused(["x"], listed=("1.0.0", "2026-12-01")))

    def test_an_empty_section(self):
        self.assertIn("is empty", self.refused(["x"], changelog="## 1.0.0 — 2026-12-03\n\n## 0.1.0 — x\n- a\n"))


class ReadsTheRealRepository(unittest.TestCase):
    def test_version_is_semver(self):
        self.assertRegex(release_notes.version(), release_notes.SEMVER)

    def test_the_repository_is_ready_to_release_its_version(self):
        release_notes.main(["x"])


if __name__ == "__main__":
    unittest.main()
