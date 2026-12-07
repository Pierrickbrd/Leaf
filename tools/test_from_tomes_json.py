"""The converter, tested without a prepared library.

Every case here is a shape the real tree actually took: a work with one edition and a work
with two, a universe above them, a one-shot that is not volume 7, and a chapter whose
number is a word.

    python3 -m unittest discover -s tools -p 'test_*.py'
"""

import contextlib
import io
import json
import pathlib
import tempfile
import unittest
import zipfile

from from_tomes_json import (
    arcs_of,
    colour_of,
    edition_of,
    main,
    a_folder_name,
    inside,
    under,
    build,
    chapter_label,
    entry_of,
    images_of,
    natural_key,
    reading_direction,
    split_names,
    work_of,
)

TOMES = {
    "content_type": "Manga",
    "Manga": "YesAndRightToLeft",
    "Writer": "Tsugumi Ohba",
    "Summary": "Un carnet, et ce qu'il coûte.",
    "Genre": "Thriller, Surnaturel , ",
    "Publisher": "Kana",
    "LanguageISO": "fr",
    "Format": "Black Edition",
    "main_series_count": 6,
    "Count": 7,
    "chapter_name_template": "Chapitre {number} : {title}",
    "chapter_number_width": 3,
    "story_arcs": {
        "b": {"name": "Yotsuba", "name_fr": "Yotsuba", "chapter_start": 60, "chapter_end": 90},
        "a": {"name": "Kira", "chapter_start": 1, "chapter_end": 59},
        "x": {"name": "Sans bornes", "chapter_start": None, "chapter_end": 4},
    },
    "volumes": {
        "2": {
            "path": "One-Shot",
            "output": "One-Shot.cbz",
            "type": "oneshot",
            "canonical_number": 99,
            "title": "C-Kira",
            "chapters": [{"number": 108, "title": "C-Kira", "start_page": 0}],
        },
        "1": {
            "path": "Tome 1",
            "output": "Tome 1.cbz",
            "canonical_number": 1,
            "title": "Ennui",
            "gtin": "9782505011224",
            "release_date_fr": "2011-01-07",
            "summary_fr": "Light trouve un carnet.",
            "chapters": [
                {"number": 1, "title": "Ennui", "start_page": 3},
                {"number": "bonus", "title": "Pages préliminaires"},
            ],
        },
    },
}


def prepared(root: pathlib.Path, tomes: dict = None) -> pathlib.Path:
    """A source tree: the file, and one image per volume folder."""
    source = root / "Death Note" / "Black Edition"
    source.mkdir(parents=True)
    (source / "tomes.json").write_text(
        json.dumps(tomes if tomes is not None else TOMES), encoding="utf-8"
    )
    for volume in (tomes if tomes is not None else TOMES)["volumes"].values():
        folder = source / volume["path"] / "Chapitre 001"
        folder.mkdir(parents=True)
        for name in ("010.jpg", "9.jpg"):
            (folder / name).write_bytes(b"\xff\xd8\xff")
    return source


def written(source: pathlib.Path, destination: pathlib.Path, **overrides) -> None:
    arguments = {
        "dry_run": False,
        "status": "completed",
        "work_name": "Death Note",
        "edition_name": "Black Edition",
        "universe_name": None,
    }
    arguments.update(overrides)
    with contextlib.redirect_stdout(io.StringIO()):
        build(source, destination, **arguments)


class ReadsThePreparedFile(unittest.TestCase):
    def test_numbers_in_a_name_compare_as_numbers(self):
        self.assertEqual(sorted(["10.jpg", "9.jpg", "1.jpg"], key=natural_key),
                         ["1.jpg", "9.jpg", "10.jpg"])

    def test_a_label_keeps_only_what_comes_before_the_title(self):
        self.assertEqual(chapter_label("Chapitre {number} : {title}", 3), "Chapitre {n:000}")
        self.assertEqual(chapter_label("Chapitre {number} — {title}", None), "Chapitre {n}")
        self.assertEqual(chapter_label("Chapitre {number}", 1), "Chapitre {n}")

    def test_a_template_naming_no_number_is_no_label(self):
        self.assertIsNone(chapter_label("{title}", 3))
        self.assertIsNone(chapter_label(None, 3))

    def test_the_direction_is_read_from_one_word(self):
        self.assertEqual(reading_direction("YesAndRightToLeft"), "RIGHT_TO_LEFT")
        self.assertEqual(reading_direction("Yes"), "LEFT_TO_RIGHT")
        self.assertEqual(reading_direction(None), "LEFT_TO_RIGHT")

    def test_a_semicolon_separated_field_splits_on_semicolons(self):
        # Les Terres d'Arran : Elfes, as it really is prepared.
        self.assertEqual(
            split_names("Jean-Luc Istin; Nicolas Jarry; Zang"),
            ["Jean-Luc Istin", "Nicolas Jarry", "Zang"],
        )

    def test_a_comma_separated_field_splits_on_commas(self):
        # Les Terres d'Arran : Mages, the same kind of field, prepared differently.
        self.assertEqual(
            split_names("Nicolas Jarry, Diego Aguirre"),
            ["Nicolas Jarry", "Diego Aguirre"],
        )

    def test_a_single_name_has_no_separator_to_choose_between(self):
        self.assertEqual(split_names("Tsugumi Ohba"), ["Tsugumi Ohba"])

    def test_a_field_carrying_both_separators_is_refused_rather_than_guessed(self):
        # Splitting on "," here would break "Jean-Luc Istin" apart; splitting on ";" would
        # leave "Nicolas Jarry, Diego Aguirre" as one name. Neither is the truth, so this
        # stops rather than picking one silently.
        with self.assertRaises(SystemExit):
            split_names("Jean-Luc Istin; Nicolas Jarry, Diego Aguirre")

    def test_an_empty_or_missing_field_is_no_names_at_all(self):
        self.assertEqual(split_names(None), [])
        self.assertEqual(split_names(""), [])

    def test_black_and_white_yes_is_colour_false(self):
        self.assertFalse(colour_of("Yes"))

    def test_black_and_white_no_is_colour_true(self):
        self.assertTrue(colour_of("No"))

    def test_black_and_white_unknown_or_absent_says_nothing(self):
        self.assertIsNone(colour_of("Unknown"))
        self.assertIsNone(colour_of(None))
        self.assertIsNone(colour_of(""))

    def test_an_arc_without_both_ends_is_not_an_arc(self):
        arcs = arcs_of(TOMES)
        self.assertEqual([a["name"] for a in arcs], ["Kira", "Yotsuba"])
        self.assertEqual(arcs[0], {"name": "Kira", "unit": "CHAPTER", "from": 1, "to": 59})

    def test_images_are_ordered_across_the_whole_volume(self):
        with tempfile.TemporaryDirectory() as root:
            source = prepared(pathlib.Path(root))
            self.assertEqual([p.name for p in images_of(source / "Tome 1")],
                             ["9.jpg", "010.jpg"])

    def test_two_images_sharing_a_name_stop_the_run(self):
        with tempfile.TemporaryDirectory() as root:
            source = prepared(pathlib.Path(root))
            second = source / "Tome 1" / "Chapitre 002"
            second.mkdir()
            (second / "9.jpg").write_bytes(b"\xff\xd8\xff")
            with self.assertRaises(SystemExit) as refused:
                images_of(source / "Tome 1")
            self.assertIn("9.jpg", str(refused.exception))


class WritesTheWorkAndEdition(unittest.TestCase):
    def test_writer_and_penciller_become_authors_and_artists(self):
        source = dict(TOMES, Writer="Tsugumi Ohba", Penciller="Takeshi Obata")
        work = work_of(source, "Death Note", "completed")
        self.assertEqual(work["authors"], ["Tsugumi Ohba"])
        self.assertEqual(work["artists"], ["Takeshi Obata"])

    def test_several_writers_stay_separate_names(self):
        source = dict(TOMES, Writer="Jean-Luc Istin; Nicolas Jarry; Zang")
        work = work_of(source, "Les Terres d'Arran", "ongoing")
        self.assertEqual(work["authors"], ["Jean-Luc Istin", "Nicolas Jarry", "Zang"])

    def test_no_writer_or_penciller_leaves_the_fields_out(self):
        source = dict(TOMES)
        del source["Writer"]
        work = work_of(source, "Death Note", "completed")
        self.assertNotIn("authors", work)
        self.assertNotIn("artists", work)

    def test_tags_stay_beside_genres_never_merged_into_them(self):
        source = dict(TOMES, Tags="Enquête, Surnaturel")
        work = work_of(source, "Death Note", "completed")
        self.assertEqual(work["genres"], ["Thriller", "Surnaturel"])
        self.assertEqual(work["tags"], ["Enquête", "Surnaturel"])

    def test_age_rating_is_the_free_string_the_source_carries(self):
        source = dict(TOMES, AgeRating="16+")
        self.assertEqual(work_of(source, "Death Note", "completed")["ageRating"], "16+")

    def test_collection_is_a_sibling_of_publisher(self):
        source = dict(TOMES, Collection="Dark Kana")
        edition = edition_of(source, "Black Edition", "completed")
        self.assertEqual(edition["publisher"], "Kana")
        self.assertEqual(edition["collection"], "Dark Kana")

    def test_black_and_white_yes_becomes_colour_false_on_the_edition(self):
        source = dict(TOMES, BlackAndWhite="Yes")
        edition = edition_of(source, "Black Edition", "completed")
        self.assertFalse(edition["colour"])

    def test_no_black_and_white_field_leaves_colour_out(self):
        edition = edition_of(TOMES, "Black Edition", "completed")
        self.assertNotIn("colour", edition)


class WritesOneEntry(unittest.TestCase):
    def test_a_volume_carries_its_number_and_its_chapters(self):
        written, highest = entry_of(TOMES["volumes"]["1"], "Death Note", "Black Edition", None)
        self.assertEqual(written["type"], "VOLUME")
        self.assertEqual(written["number"], 1)
        self.assertEqual(written["isbn"], "9782505011224")
        self.assertEqual(written["publishedOn"], "2011-01-07")
        self.assertEqual(written["chapters"][0],
                         {"title": "Ennui", "number": 1, "startPage": 3})
        self.assertEqual(highest, 1)

    def test_a_chapter_whose_number_is_a_word_is_anchored_rather_than_invented(self):
        written, _ = entry_of(TOMES["volumes"]["1"], "Death Note", "Black Edition", None)
        self.assertEqual(written["chapters"][1],
                         {"title": "Pages préliminaires", "after": 1, "label": ""})

    def test_the_first_chapter_of_all_anchors_at_zero(self):
        volume = {"chapters": [{"number": "bonus", "title": "Avant tout"}]}
        written, highest = entry_of(volume, "Death Note", None, None)
        self.assertEqual(written["chapters"][0]["after"], 0)
        self.assertIsNone(highest)

    def test_a_one_shot_is_a_chapter_and_takes_no_volume_number(self):
        written, _ = entry_of(TOMES["volumes"]["2"], "Death Note", "Black Edition", 1)
        self.assertEqual(written["type"], "CHAPTER")
        self.assertNotIn("number", written)
        # The whole file is the chapter, so no page inside it starts one.
        self.assertNotIn("startPage", written["chapters"][0])


class StaysInsideTheLibrary(unittest.TestCase):
    def test_a_folder_name_comes_back_as_it_went_in(self):
        self.assertEqual(a_folder_name("Black Edition", "edition"), "Black Edition")
        self.assertEqual(inside(pathlib.Path("/a"), "b.cbz"), pathlib.Path("/a/b.cbz"))

    def test_a_name_that_is_a_path_is_refused(self):
        for name in ("..", "../etc", "a/b", "", ".", "/etc"):
            with self.assertRaises(SystemExit, msg=name):
                a_folder_name(name, "work")

    def test_a_path_under_the_library_comes_back_resolved(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            self.assertEqual(under(root, root / "a" / "b"), root / "a" / "b")
            self.assertEqual(under(root, root), root)

    def test_a_symlink_pointing_out_of_the_library_is_refused(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            (root / "library").mkdir()
            (root / "elsewhere").mkdir()
            (root / "library" / "away").symlink_to(root / "elsewhere")
            with self.assertRaises(SystemExit):
                under(root / "library", root / "library" / "away" / "work.json")

    def test_a_volume_named_upwards_never_reaches_the_disk(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            tomes = json.loads(json.dumps(TOMES))
            tomes["volumes"]["1"]["output"] = "../../escaped.cbz"
            source = prepared(root, tomes)
            with self.assertRaises(SystemExit):
                written(source, root / "library")
            # Anywhere under the temporary folder, and not in its parent: `../../escaped.cbz` out of
            # an edition lands in the library or beside it, and the parent of the folder was a
            # place the file could never have reached, so the assertion held whatever the code did.
            self.assertEqual([], list(root.rglob("escaped.cbz")))
            self.assertFalse((root.parent / "escaped.cbz").exists())


class WritesTheTree(unittest.TestCase):
    def test_a_work_with_a_named_edition_keeps_them_apart(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            source = prepared(root)
            written(source, root / "library")

            work = json.loads((root / "library/Death Note/work.json").read_text())
            self.assertEqual(work["medium"], "manga")
            self.assertEqual(work["readingDirection"], "RIGHT_TO_LEFT")
            self.assertEqual(work["status"], "completed")
            self.assertEqual(work["authors"], ["Tsugumi Ohba"])
            self.assertEqual(work["genres"], ["Thriller", "Surnaturel"])
            self.assertNotIn("volumeCount", work)

            edition = json.loads(
                (root / "library/Death Note/Black Edition/edition.json").read_text()
            )
            self.assertEqual(edition["name"], "Black Edition")
            # The numbered volumes, not the one-shot beside them.
            self.assertEqual(edition["volumeCount"], 6)
            self.assertEqual(edition["chapterLabel"], "Chapitre {n:000}")
            self.assertEqual(edition["language"], "fr")
            self.assertEqual(len(edition["arcs"]), 2)

    def test_an_archive_holds_the_pages_in_order_and_its_own_entry_json(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            written(prepared(root), root / "library")

            path = root / "library/Death Note/Black Edition/Tome 1.cbz"
            with zipfile.ZipFile(path) as archive:
                self.assertEqual(archive.namelist(), ["9.jpg", "010.jpg", "entry.json"])
                entry = json.loads(archive.read("entry.json"))
            self.assertEqual(entry["work"], "Death Note")
            self.assertEqual(entry["edition"], "Black Edition")
            self.assertEqual(entry["title"], "Ennui")

    def test_a_work_with_one_edition_has_no_folder_for_it(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            written(prepared(root), root / "library", edition_name=None)

            work = json.loads((root / "library/Death Note/work.json").read_text())
            # Everything the edition would have said, said here instead.
            self.assertEqual(work["volumeCount"], 6)
            self.assertEqual(work["chapterLabel"], "Chapitre {n:000}")
            self.assertNotIn("name", work)
            self.assertFalse((root / "library/Death Note/edition.json").exists())
            self.assertTrue((root / "library/Death Note/Tome 1.cbz").is_file())

    def test_a_universe_gets_a_file_and_a_folder_above_the_work(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            written(prepared(root), root / "library", universe_name="Parasite")

            universe = json.loads((root / "library/Parasite/universe.json").read_text())
            self.assertEqual(universe["name"], "Parasite")
            self.assertTrue((root / "library/Parasite/Death Note/work.json").is_file())

    def test_a_second_edition_leaves_the_first_ones_work_json_alone(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            source = prepared(root)
            written(source, root / "library")
            written(source, root / "library", status="ongoing", edition_name="Poche")

            work = json.loads((root / "library/Death Note/work.json").read_text())
            self.assertEqual(work["status"], "completed")
            self.assertTrue((root / "library/Death Note/Poche/edition.json").is_file())

    def test_a_dry_run_writes_nothing_at_all(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            written(prepared(root), root / "library", dry_run=True, universe_name="Parasite")
            self.assertFalse((root / "library").exists())

    def test_a_volume_whose_folder_is_missing_is_said_and_skipped(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            source = prepared(root)
            for image in (source / "One-Shot").rglob("*.jpg"):
                image.unlink()
            (source / "One-Shot" / "Chapitre 001").rmdir()
            (source / "One-Shot").rmdir()

            said = io.StringIO()
            with contextlib.redirect_stdout(said):
                build(source, root / "library", False, "completed", "Death Note",
                      "Black Edition", None)
            self.assertIn("One-Shot: no such folder, skipped", said.getvalue())
            self.assertFalse((root / "library/Death Note/Black Edition/One-Shot.cbz").exists())


class RunsFromTheCommandLine(unittest.TestCase):
    def run_it(self, *argv):
        said = io.StringIO()
        with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
            return main(list(argv)), said.getvalue()

    def test_a_source_without_a_tomes_json_is_refused_before_anything(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            code, said = self.run_it(str(root), str(root / "library"))
            self.assertEqual(code, 1)
            self.assertIn("no tomes.json", said)
            self.assertFalse((root / "library").exists())

    def test_the_names_default_to_the_folders_they_sit_in(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            source = prepared(root)
            code, _ = self.run_it(str(source), str(root / "library"), "--status", "completed")
            self.assertEqual(code, 0)
            # The work from the parent folder, the edition from the source folder.
            self.assertTrue((root / "library/Death Note/Black Edition/edition.json").is_file())

    def test_an_empty_edition_means_the_work_has_only_one(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            code, _ = self.run_it(str(prepared(root)), str(root / "library"), "--edition", "")
            self.assertEqual(code, 0)
            self.assertTrue((root / "library/Death Note/Tome 1.cbz").is_file())
            self.assertFalse((root / "library/Death Note/Black Edition").exists())

    def test_an_existing_work_json_is_left_alone_and_the_run_says_so(self):
        # It always was left alone; the saying was the half that was missing, and only for a
        # work with a single edition. A series reconverted after the format grew rewrote its
        # archives, kept its old fields, and announced a work.json it had not written.
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            source, library = str(prepared(root)), str(root / "library")
            self.assertEqual(self.run_it(source, library, "--edition", "")[0], 0)
            work = root / "library/Death Note/work.json"
            work.write_text('{"leaf": 1, "title": "changed by hand"}', encoding="utf-8")

            code, out = self.run_it(source, library, "--edition", "")
            self.assertEqual(code, 0)
            self.assertIn("left alone", out)
            self.assertIn("changed by hand", work.read_text(encoding="utf-8"))

    def test_refresh_rewrites_the_work_it_would_otherwise_keep(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            source, library = str(prepared(root)), str(root / "library")
            self.assertEqual(self.run_it(source, library, "--edition", "")[0], 0)
            work = root / "library/Death Note/work.json"
            work.write_text('{"leaf": 1, "title": "changed by hand"}', encoding="utf-8")

            code, out = self.run_it(source, library, "--edition", "", "--refresh")
            self.assertEqual(code, 0)
            self.assertNotIn("left alone", out)
            self.assertNotIn("changed by hand", work.read_text(encoding="utf-8"))

    def test_the_names_can_be_given_instead(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            code, _ = self.run_it(str(prepared(root)), str(root / "library"),
                                  "--work", "Death Note", "--edition", "Poche",
                                  "--universe", "Shonen")
            self.assertEqual(code, 0)
            self.assertTrue((root / "library/Shonen/universe.json").is_file())
            self.assertTrue((root / "library/Shonen/Death Note/Poche/edition.json").is_file())

    def test_a_dry_run_says_so_and_writes_nothing(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            code, said = self.run_it(str(prepared(root)), str(root / "library"), "--dry-run")
            self.assertEqual(code, 0)
            self.assertIn("(dry run)", said)
            self.assertFalse((root / "library").exists())

    def test_a_name_that_is_a_path_stops_it_at_the_command_line(self):
        with tempfile.TemporaryDirectory() as root:
            root = pathlib.Path(root)
            source = prepared(root)
            with self.assertRaises(SystemExit):
                self.run_it(str(source), str(root / "library"), "--work", "../../escaped")
            self.assertFalse((root.parent / "escaped").exists())


if __name__ == "__main__":
    unittest.main()
