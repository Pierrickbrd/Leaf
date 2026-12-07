"""The three guards that stand between the client and the contract, and the client and its
own French, tested as functions.

They run under ctest as well, as whole programs. That is where they earn their keep and it
is also why nothing measured them: a subprocess is invisible to coverage, so a guard's lines
read as lines nobody exercises.

    python3 -m unittest discover -s tools -p 'test_*.py'
"""

import contextlib
import io
import json
import pathlib
import tempfile
import unittest
import unittest.mock

import yaml

import _qml
import bytes_stay_utf8
import client_knows_the_contract as contract
import covers_stay_round
import android_speaks_every_language as phone_words
import nothing_talks_to_the_console as console
import one_file_owns_it as owns
import palettes_stay_distinct as palettes
import requests_stay_on_http1 as http1
import taps_stay_where_they_land as taps
import tests_stay_off_the_bus as bus
import text_stays_plain as plain
import words_stay_french


def in_a_file(text: str, suffix: str = ".cpp"):
    """`text` written to a temporary file, and the file's path."""
    handle = tempfile.NamedTemporaryFile("w", suffix=suffix, encoding="utf-8", delete=False)
    handle.write(text)
    handle.close()
    return pathlib.Path(handle.name)


class RequestsStayOnHttp1(unittest.TestCase):
    def made(self, line: str) -> list:
        path = in_a_file(line)
        try:
            return [number for number, _ in http1.made_here(path)]
        finally:
            path.unlink()

    def test_every_way_of_making_a_request_is_caught(self):
        for line in ("QNetworkRequest request(url);", "QNetworkRequest request{url};",
                     "QNetworkRequest carried = request;", "QNetworkRequest blank;",
                     "m_network.get(QNetworkRequest(url));", "get(QNetworkRequest{url});"):
            self.assertEqual(self.made(line), [1], line)

    def test_the_helper_a_parameter_and_an_attribute_go_through(self):
        for line in ("QNetworkRequest request = Pinning::request(url);",
                     "QNetworkRequest r = Pinning::request(handed);",
                     "QNetworkReply *create(const QNetworkRequest &request);",
                     "reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);",
                     "// QNetworkRequest request(url); said in a comment"):
            self.assertEqual(self.made(line), [], line)

    def test_the_client_as_it_stands_has_none(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(http1.main(), 0)


class RefusesLatin1(unittest.TestCase):
    def named(self, line: str) -> list:
        path = in_a_file(line)
        try:
            return [word for _, word, _ in bytes_stay_utf8.asks_for_latin1(path)]
        finally:
            path.unlink()

    def test_every_spelling_of_the_name_is_caught(self):
        for line, word in (
            ('auto a = QLatin1String("é");', "QLatin1String"),
            ('auto b = name.toLatin1();', "toLatin1"),
            ('QStringDecoder(QStringConverter::Latin1);', "Latin1"),
            ('auto c = u"é"_L1;', "_L1"),
            ('QLatin1StringView field;', "QLatin1StringView"),
        ):
            self.assertEqual(self.named(line), [word], line)

    def test_a_parameter_type_is_no_longer_an_excuse(self):
        # The client is UTF-16 throughout, so the rule has no exceptions left to make.
        self.assertEqual(self.named("int read(QLatin1StringView name, int n);"),
                         ["QLatin1StringView"])

    def test_what_is_not_latin1_goes_through(self):
        for line in ('auto a = u"Haikyū"_s;', "int n = _L1x;", "QStringView name;",
                     "// nothing here", 'auto b = name.toUtf8();'):
            self.assertEqual(self.named(line), [], line)

    def test_it_reads_the_client_and_nothing_else(self):
        suffixes = {p.suffix for p in bytes_stay_utf8.files_to_read()}
        self.assertTrue(suffixes)
        self.assertTrue(suffixes <= {".h", ".cpp", ".qml", ".kt", ".java"}, suffixes)

    def test_a_place_that_is_not_there_is_walked_past_by_the_reader(self):
        was = bytes_stay_utf8.LOOKED_AT
        try:
            bytes_stay_utf8.LOOKED_AT = [pathlib.Path("/no/such/folder/anywhere")]
            self.assertEqual(list(bytes_stay_utf8.files_to_read()), [])
        finally:
            bytes_stay_utf8.LOOKED_AT = was

    def test_a_place_that_is_not_there_is_a_broken_guard_not_a_clean_client(self):
        # A renamed folder printed "Latin-1 appears nowhere" over an empty list.
        was = bytes_stay_utf8.LOOKED_AT
        try:
            bytes_stay_utf8.LOOKED_AT = [bytes_stay_utf8.ROOT / "no" / "such" / "folder"]
            with contextlib.redirect_stdout(io.StringIO()) as said:
                self.assertEqual(bytes_stay_utf8.main(), 1)
            self.assertIn("this guard is broken", said.getvalue())
            self.assertNotIn("nowhere", said.getvalue())
        finally:
            bytes_stay_utf8.LOOKED_AT = was

    def test_a_folder_with_no_source_file_is_a_broken_guard_too(self):
        with tempfile.TemporaryDirectory() as root:
            was = (bytes_stay_utf8.LOOKED_AT, bytes_stay_utf8.ROOT)
            try:
                bytes_stay_utf8.ROOT = pathlib.Path(root)
                bytes_stay_utf8.LOOKED_AT = [pathlib.Path(root)]
                with contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(bytes_stay_utf8.main(), 1)
            finally:
                bytes_stay_utf8.LOOKED_AT, bytes_stay_utf8.ROOT = was

    def test_the_phone_application_is_read_too(self):
        # `Charsets.ISO_8859_1` is the Kotlin spelling and has no "Latin1" in it.
        self.assertTrue(any("android" in p.parts for p in bytes_stay_utf8.LOOKED_AT))
        self.assertEqual(self.named("val bytes = text.toByteArray(Charsets.ISO_8859_1)"), ["ISO_8859_1"])
        self.assertEqual(self.named("val bytes = text.toByteArray(Charsets.UTF_8)"), [])

    def test_the_client_as_it_stands_has_none(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(bytes_stay_utf8.main(), 0)
        self.assertIn("nowhere", said.getvalue())

    def test_a_client_that_had_some_would_be_refused(self):
        with tempfile.TemporaryDirectory() as root:
            path = pathlib.Path(root) / "Api.cpp"
            path.write_text('QLatin1String("é");', encoding="utf-8")
            was = (bytes_stay_utf8.files_to_read, bytes_stay_utf8.ROOT)
            try:
                bytes_stay_utf8.files_to_read = lambda: [path]
                bytes_stay_utf8.ROOT = pathlib.Path(root)
                with contextlib.redirect_stdout(io.StringIO()) as said:
                    self.assertEqual(bytes_stay_utf8.main(), 1)
                self.assertIn("QLatin1String", said.getvalue())
                self.assertIn("1 place(s) asking for Latin-1", said.getvalue())
            finally:
                bytes_stay_utf8.files_to_read, bytes_stay_utf8.ROOT = was


class KnowsTheContract(unittest.TestCase):
    SOURCE = """
Read<Series> series(const QJsonObject &from)
{
    one.id = field.text(u"id"_s);
    if (broken) { return {}; }
    one.work = field.text(u"work"_s);
}

Read<Page> page(const QJsonObject &from)
{
    some.total = field.whole(u"total"_s);
}
"""

    def test_a_body_is_found_by_counting_its_braces(self):
        body = contract.body_of(self.SOURCE, "series")
        self.assertIn('u"work"_s', body)
        # Not the next function's, which a naive search to the first closing brace would take.
        self.assertNotIn('u"total"_s', body)

    def test_the_field_names_come_out_of_the_body(self):
        found = set(contract.READS.findall(contract.body_of(self.SOURCE, "series")))
        self.assertEqual(found, {"id", "work"})

    def test_a_function_that_is_not_there_stops_the_run(self):
        with self.assertRaises(SystemExit) as refused:
            contract.body_of(self.SOURCE, "facets")
        self.assertIn("this guard needs updating", str(refused.exception))

    def test_unbalanced_braces_stop_the_run(self):
        with self.assertRaises(SystemExit) as refused:
            contract.body_of("void series()\n{\n  int a = 1;\n", "series")
        self.assertIn("unbalanced", str(refused.exception))

    def test_every_watched_schema_names_a_reader(self):
        # A schema whose reader is not in Api.cpp would make the guard raise, not report.
        self.assertTrue(contract.WATCHED)
        for _, (depth, functions) in contract.WATCHED.items():
            self.assertIn(depth, ("whole", "part"))
            self.assertTrue(functions)

    def against(self, source: str, schemas: dict, watched: dict, ignored: dict = None):
        """`main`, reading a contract and a client written for the occasion."""
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            (folder / "openapi.yaml").write_text(
                json.dumps({"components": {"schemas": schemas}}), encoding="utf-8"
            )
            (folder / "Api.cpp").write_text(source, encoding="utf-8")
            was = (contract.CONTRACT, contract.SOURCE, contract.WATCHED, contract.IGNORED)
            try:
                contract.CONTRACT = folder / "openapi.yaml"
                contract.SOURCE = folder / "Api.cpp"
                contract.WATCHED = watched
                contract.IGNORED = ignored or {}
                said = io.StringIO()
                with contextlib.redirect_stdout(said):
                    return contract.main(), said.getvalue()
            finally:
                contract.CONTRACT, contract.SOURCE, contract.WATCHED, contract.IGNORED = was

    def test_a_guard_that_reads_no_field_says_so_about_itself(self):
        # The one failure that must never be reported as the client's. A rename of how
        # Api.cpp names a field once left this matching nothing, and every schema looked
        # perfectly read.
        code, said = self.against(
            'Read<Series> series(const QJsonObject &from)\n{\n    nothing_here();\n}\n',
            {"Series": {"properties": {"id": {}}}},
            {"Series": ("whole", ["series"])},
        )
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken, not the client", said)

    def test_a_schema_the_contract_no_longer_has(self):
        code, said = self.against(
            self.SOURCE, {"Page": {"properties": {"total": {}}}},
            {"Series": ("whole", ["series"]), "Page": ("whole", ["page"])},
        )
        self.assertEqual(code, 1)
        self.assertIn("the contract no longer has this schema", said)
        self.assertIn("The contract moved and the client did not", said)

    def test_a_field_declared_and_never_read(self):
        code, said = self.against(
            self.SOURCE,
            {"Series": {"properties": {"id": {}, "work": {}, "universe": {}}}},
            {"Series": ("whole", ["series"])},
        )
        self.assertEqual(code, 1)
        self.assertIn("declared but never read: universe", said)

    def test_a_schema_read_in_part_says_what_it_left(self):
        code, said = self.against(
            self.SOURCE,
            {"Series": {"properties": {"id": {}, "work": {}, "universe": {}}}},
            {"Series": ("part", ["series"])},
        )
        self.assertEqual(code, 0)
        self.assertIn("2/3 read on purpose, left: universe", said)

    def test_the_client_as_it_stands_knows_it(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(contract.main(), 0)
        self.assertIn("The client knows the contract.", said.getvalue())

    def test_a_schema_with_no_properties_of_its_own_is_not_called_read(self):
        # `allOf` and `$ref` schemas have none: "all 0 fields read" in green was the answer.
        code, said = self.against(
            self.SOURCE, {"Series": {"allOf": [{"$ref": "#/components/schemas/Other"}]}, "Other": {}},
            {"Series": ("whole", ["series"])}, ignored={"Other": "a request"},
        )
        self.assertEqual(code, 1)
        self.assertIn("declares no properties of its own", said)
        self.assertNotIn("all 0 fields read", said)

    def test_a_schema_the_contract_gained_is_refused_until_it_is_sorted(self):
        # Nothing else made a new schema enter the watch.
        code, said = self.against(
            self.SOURCE,
            {"Series": {"properties": {"id": {}, "work": {}}}, "Brand": {"properties": {"a": {}}}},
            {"Series": ("whole", ["series"])},
        )
        self.assertEqual(code, 1)
        self.assertIn("Brand — in the contract, watched nowhere and ignored nowhere", said)

    def test_an_ignored_schema_that_is_gone_or_also_watched_is_refused(self):
        code, said = self.against(
            self.SOURCE, {"Series": {"properties": {"id": {}, "work": {}}}},
            {"Series": ("whole", ["series"])}, ignored={"Gone": "a request", "Series": "a request"},
        )
        self.assertEqual(code, 1)
        self.assertIn("Gone — ignored here, and the contract no longer has it", said)
        self.assertIn("Series — both watched and ignored", said)

    def test_the_contract_as_it_stands_leaves_no_schema_unsorted(self):
        schemas = yaml.safe_load(contract.CONTRACT.read_text(encoding="utf-8"))["components"]["schemas"]
        self.assertEqual(contract.unsorted_schemas(schemas), [])
        for name, reason in contract.IGNORED.items():
            self.assertTrue(reason, name)

    def test_a_name_inside_a_message_is_not_a_field_read(self):
        source = """
Read<Series> series(const QJsonObject &from)
{
    one.id = field.text(u"id"_s);
    qWarning() << u"work"_s;
    const QString label = u"universe"_s;
}
"""
        found = set(contract.READS.findall(contract.body_of(source, "series")))
        self.assertEqual(found, {"id"})

    def test_a_function_defined_twice_is_not_read_by_its_first_definition_alone(self):
        source = ("Read<A> series(const QJsonObject &from)\n{\n a(u\"id\"_s);\n}\n"
                  "Read<A> series(const QJsonObject &one)\n{\n a(u\"work\"_s);\n}\n")
        with self.assertRaises(SystemExit) as refused:
            contract.body_of(source, "series")
        self.assertIn("defined 2 times", str(refused.exception))


class KeepsFrenchTypography(unittest.TestCase):
    # A header promising one separator, and the function keeping it: what every case below
    # stands on unless it is about the promise itself.
    HEADER = ("/// « a · b ». The space before « · » does not break.\n"
              "QString promised(const QString &a, const QString &b);\n")
    KEPT = '\nQString promised(const QString &a, const QString &b)\n{\n' \
           '    return a + Nbsp + u"· "_s + b;\n}\n'

    def against(self, source: str, beside: dict[str, str] | None = None,
                header: str | None = None, alone: bool = False, qml: dict[str, str] | None = None):
        """`main`, reading a `Words.cpp` written for the occasion — with the function the
        default header promises, unless `header` is given — its `Words.h`, and the other
        sources `beside` names, by file name: one innocuous source unless `alone`."""
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            (folder / "Words.cpp").write_text(source + (self.KEPT if header is None else ""),
                                              encoding="utf-8")
            (folder / "Words.h").write_text(self.HEADER if header is None else header,
                                            encoding="utf-8")
            screens = folder / "qml"
            screens.mkdir()
            if not alone:
                (folder / "Other.cpp").write_text('auto k = u"key"_s;\n', encoding="utf-8")
                (screens / "Fine.qml").write_text('Text { text: "ok" }\n', encoding="utf-8")
            for name, text in (beside or {}).items():
                (folder / name).write_text(text, encoding="utf-8")
            for name, text in (qml or {}).items():
                (screens / name).write_text(text, encoding="utf-8")
            was = (words_stay_french.SOURCE, words_stay_french.ROOT, words_stay_french.QML)
            try:
                words_stay_french.SOURCE = folder / "Words.cpp"
                words_stay_french.ROOT = folder
                words_stay_french.QML = screens
                said = io.StringIO()
                with contextlib.redirect_stdout(said):
                    return words_stay_french.main(), said.getvalue()
            finally:
                words_stay_french.SOURCE, words_stay_french.ROOT, words_stay_french.QML = was

    def test_a_sentence_given_to_say_is_read_like_a_literal(self):
        # `say("…")` is how a sentence reaches a catalogue: a plain narrow literal that
        # `lupdate` reads as `tr`. A guard that read only `u"…"_s` would have gone blind the
        # day the first sentence moved there.
        code, said = self.against('auto a = say("c\'est prêt");\n')
        self.assertEqual(code, 1)
        self.assertIn("a straight apostrophe", said)

    def test_a_word_ending_in_u_before_a_quote_is_not_the_start_of_a_literal(self):
        # `say("Inconnu")` ends in a `u` that touches the closing quote: read as `u"…"` it
        # swallowed everything up to the next quote and reported sixteen literals joined to
        # nothing, when the file was correct.
        code, said = self.against('auto a = say("Inconnu");\nauto b = say("Menu");\n')
        self.assertEqual(code, 0, said)

    def test_a_straight_apostrophe_is_refused(self):
        code, said = self.against('auto a = u"c\'est prêt"_s;\n')
        self.assertEqual(code, 1)
        self.assertIn("a straight apostrophe", said)

    def test_an_ordinary_space_before_the_colon_is_refused(self):
        code, said = self.against('auto a = u"Titre : Sous-titre"_s;\n')
        self.assertEqual(code, 1)
        self.assertIn("an ordinary space before : ; ! ?", said)

    def test_the_composition_that_starts_the_literal_on_the_sign_goes_through(self):
        # `label + Words::Nbsp + u": valeur"_s` is the idiom Words.cpp actually uses: the
        # non-breaking space lives outside the literal, so the literal itself starts on the
        # colon and never has a space of its own in front of it to catch.
        code, said = self.against('auto a = label + Nbsp + u": valeur"_s;\n')
        self.assertEqual(code, 0, said)

    def test_a_guillemet_with_no_non_breaking_space_is_refused(self):
        code, said = self.against('auto a = u"« Elfes » trouvé"_s;\n')
        self.assertEqual(code, 1)
        self.assertIn("« or » without its non-breaking space", said)

    def test_a_guillemet_with_its_non_breaking_space_goes_through(self):
        code, said = self.against('auto a = u"« Elfes » trouvé"_s;\n')
        self.assertEqual(code, 0, said)

    def test_a_fault_in_the_first_fragment_of_a_split_literal_is_refused(self):
        # A literal spread across several adjacent `u"…"` tokens, with only the last one
        # carrying `_s`, is one string once the compiler concatenates them in translation
        # phase 6 — the same shape `noSeriesForThisFile()` and `verifyingMeans()` are built
        # from. A straight apostrophe sitting in the first fragment is exactly what an
        # earlier version of this guard, matching only the suffixed token, could not see.
        code, said = self.against('auto a = u"c\'est "\n          u"prêt"_s;\n')
        self.assertEqual(code, 1)
        self.assertIn("a straight apostrophe", said)

    def test_a_well_composed_literal_split_across_tokens_goes_through(self):
        code, said = self.against('auto a = u"Ceci "\n          u"est prêt."_s;\n')
        self.assertEqual(code, 0, said)

    def test_a_guillemet_split_across_the_seam_is_read_as_one_literal(self):
        # A « ending one fragment with its own content starting the next is invisible to a
        # rule that checks each fragment alone; recombining the run before checking the
        # rule is what makes the seam itself checkable.
        code, said = self.against('auto a = u"«"\n          u" Elfes » trouvé"_s;\n')
        self.assertEqual(code, 0, said)
        code, said = self.against('auto a = u"«"\n          u"Elfes » trouvé"_s;\n')
        self.assertEqual(code, 1)
        self.assertIn("« or » without its non-breaking space", said)

    def test_a_guard_that_recombines_no_literal_says_so_about_itself(self):
        # The one failure that must never be reported as Words.cpp's. The shape of a literal
        # in this client has already been rewritten three times (`_L1` → `_ascii` →
        # `u"…"_s`); the first time, a guard's pattern was not renamed with it and matched
        # nothing while reporting everything as fine. This is that case, caught before it
        # can repeat.
        code, said = self.against('QString empty() { return QString(); }\n',
                                  header=self.HEADER)
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken, not", said)

    def test_a_raw_token_left_out_of_every_run_says_the_guard_is_broken(self):
        # The narrower form of the same blind-pattern failure: not every literal missed,
        # just a fragment of one — an ordinary space before `;` hid exactly this way, in a
        # fragment with no `_s` of its own, in `noSeriesForThisFile()` and
        # `verifyingMeans()`, until this check existed to catch a leftover token rather
        # than silently drop it.
        code, said = self.against(
            'auto ok = u"fine"_s;\n'
            'auto bad = u"c\'est "\n'
            '           u"cassé"_ascii;\n'
        )
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken, not", said)
        self.assertIn("joined no literal ending in `_s`", said)

    def test_a_separator_drawn_outside_words_is_refused(self):
        # The line that shipped: a file's detail in the checking frame, written in
        # `Review.cpp` with an ordinary space before the separator.
        code, said = self.against('auto a = u"fine"_s;\n',
                                  {"Review.cpp": 'auto d = u"%1 · %2"_s.arg(a, b);\n'})
        self.assertEqual(code, 1)
        self.assertIn("Review.cpp:1", said)
        self.assertIn("drawn outside Words.cpp", said)

    def test_what_is_not_drawn_outside_words_goes_through(self):
        code, said = self.against('auto a = u"Tome · 1"_s;\n',
                                  {"Review.cpp": 'auto k = u"readingDirection"_s;\n',
                                   "Review.h": '// « un · commentaire »\n'})
        self.assertEqual(code, 0, said)

    def test_a_separator_drawn_in_a_screen_is_refused(self):
        # `" · "` between a state and a count, in `VolumeTile.qml`: an ordinary space on the
        # separator that must not break, in a folder this guard did not read.
        code, said = self.against(
            'auto a = u"fine"_s;\n',
            qml={"VolumeTile.qml": 'Text {\n    text: word + " · " + pages\n}\n'},
        )
        self.assertEqual(code, 1)
        self.assertIn("VolumeTile.qml:2", said)
        self.assertIn("drawn outside Words.cpp", said)

    def test_a_separator_in_single_quotes_is_refused_too(self):
        # QML strings are as often written between `'`; the guard looked at `"` only.
        code, said = self.against(
            'auto a = u"fine"_s;\n',
            qml={"Row.qml": "Text {\n    text: word + ' · ' + pages\n}\n"},
        )
        self.assertEqual(code, 1, said)
        self.assertIn("Row.qml:2", said)

    def test_a_separator_in_a_screens_comment_is_not_drawn(self):
        code, said = self.against(
            'auto a = u"fine"_s;\n',
            qml={"Note.qml": '// « un · commentaire » "a · b"\nText { text: "ok" }\n'},
        )
        self.assertEqual(code, 0, said)

    def test_a_screen_in_a_sub_folder_is_read_too(self):
        with tempfile.TemporaryDirectory() as folder:
            qml = pathlib.Path(folder)
            (qml / "parts").mkdir()
            (qml / "parts" / "Tile.qml").write_text('Text { text: "a · b" }\n', encoding="utf-8")
            found, read = words_stay_french.separators_in_qml(qml)
        self.assertEqual((len(found), read), (1, 1))

    def test_a_guard_that_reads_no_screen_says_so_about_itself(self):
        # Sources beside Words.cpp, and no .qml at all: the separators of the screens went unread.
        code, said = self.against('auto a = u"fine"_s;\n', beside={"Other.cpp": 'auto k = u"key"_s;\n'},
                                  alone=True)
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken, not the client", said)

    def test_a_guard_that_reads_no_other_source_says_so_about_itself(self):
        # Moved or renamed, the folder holds Words.cpp alone, every separator outside it
        # goes unread, and a guard that said nothing would read as a client that has none.
        code, said = self.against('auto a = u"fine"_s;\n', alone=True)
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken, not the client", said)

    def test_an_ordinary_space_before_a_promised_separator_is_refused(self):
        code, said = self.against(
            'auto a = u"fine"_s;\n',
            header=self.HEADER,
        )
        self.assertEqual(code, 2)  # the promise names a function Words.cpp lacks
        code, said = self.against(
            'auto a = u"fine"_s;\n'
            'QString promised(const QString &a, const QString &b)\n{\n'
            '    return u"%1 · %2"_s.arg(a, b);\n}\n',
            header=self.HEADER,
        )
        self.assertEqual(code, 1)
        self.assertIn("promised()", said)
        self.assertIn("does not break", said)

    def test_a_separator_nothing_promises_is_left_alone(self):
        code, said = self.against('auto a = u"Tome · 1"_s;\n')
        self.assertEqual(code, 0, said)

    def test_a_header_promising_nothing_says_the_guard_is_broken(self):
        code, said = self.against('auto a = u"fine"_s;\n', header="QString nothing();\n")
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken", said)

    def test_the_client_as_it_stands_keeps_its_french_typography(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(words_stay_french.main(), 0)
        self.assertIn("keeps its French typography", said.getvalue())


class TextStaysPlain(unittest.TestCase):
    """The guard that exists because a title typed as markup was read as markup."""

    def test_a_text_with_no_format_is_refused_with_its_line(self):
        source = "Item {\n    Text {\n        text: title\n    }\n}\n"
        self.assertEqual([(2, "Text")], plain.unformatted(source))

    def test_a_text_that_says_how_it_is_read_is_left_alone(self):
        for format_ in ("Text.PlainText", "Text.StyledText", "Text.RichText"):
            source = f"Text {{\n    textFormat: {format_}\n    text: title\n}}\n"
            self.assertEqual([], plain.unformatted(source), format_)

    def test_a_label_and_a_text_edit_are_texts_too(self):
        source = "Label {\n    text: a\n}\nTextEdit {\n    text: b\n}\n"
        self.assertEqual([(1, "Label"), (4, "TextEdit")], plain.unformatted(source))

    def test_the_format_of_a_nested_block_is_not_the_outer_ones(self):
        # The outer block used to hold the inner's format in its span and pass on it: a limit the
        # old test froze under a name that said the opposite.
        source = ("Text {\n    text: a\n    Text {\n        textFormat: Text.PlainText\n"
                  "        text: b\n    }\n}\n")
        self.assertEqual([(1, "Text")], plain.unformatted(source))

    def test_the_format_of_the_outer_block_is_its_own(self):
        source = ("Text {\n    textFormat: Text.PlainText\n    text: a\n    Text {\n"
                  "        textFormat: Text.PlainText\n    }\n}\n")
        self.assertEqual([], plain.unformatted(source))

    def test_a_text_that_opens_as_a_property_value_is_read_too(self):
        # `delegate: Text {` and `contentItem: Text {` began no line with the type, and two of
        # the six written that way had no format.
        for opening in ("delegate: Text", "contentItem: Text", "background: Label"):
            source = f"Repeater {{\n    {opening} {{\n        text: title\n    }}\n}}\n"
            self.assertEqual(1, len(plain.unformatted(source)), opening)
        source = "Repeater {\n    delegate: Text {\n        textFormat: Text.PlainText\n    }\n}\n"
        self.assertEqual([], plain.unformatted(source))

    def test_a_brace_in_a_string_or_a_comment_does_not_end_the_block(self):
        # The block was cut at the `}` of the string, and the format below it was never seen.
        source = ('Text {\n    text: "}"\n    // closes the } above\n'
                  '    textFormat: Text.PlainText\n}\n')
        self.assertEqual([], plain.unformatted(source))

    def test_a_format_named_only_in_a_comment_is_not_a_format(self):
        source = "Text {\n    // textFormat: Text.PlainText\n    text: title\n}\n"
        self.assertEqual([(1, "Text")], plain.unformatted(source))

    def test_a_file_in_a_sub_folder_is_read(self):
        with tempfile.TemporaryDirectory() as folder:
            qml = pathlib.Path(folder) / "desktop" / "qml"
            (qml / "parts").mkdir(parents=True)
            (qml / "A.qml").write_text("Text {\n    textFormat: Text.PlainText\n}\n", encoding="utf-8")
            (qml / "parts" / "B.qml").write_text("Text {\n    text: x\n}\n", encoding="utf-8")
            was = (plain.ROOT, plain.QML)
            try:
                plain.ROOT, plain.QML = pathlib.Path(folder), qml
                with contextlib.redirect_stderr(io.StringIO()) as said:
                    self.assertEqual(1, plain.main())
                self.assertIn("B.qml:1", said.getvalue())
            finally:
                plain.ROOT, plain.QML = was

    def test_the_real_tree_is_read_and_is_clean(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(0, plain.main())

    def test_a_tree_with_no_text_is_a_broken_guard_not_a_clean_one(self):
        with tempfile.TemporaryDirectory() as folder:
            was = (plain.ROOT, plain.QML)
            try:
                plain.ROOT = pathlib.Path(folder)
                plain.QML = pathlib.Path(folder) / "desktop" / "qml"
                plain.QML.mkdir(parents=True)
                (plain.QML / "A.qml").write_text("Item { }\n", encoding="utf-8")
                with contextlib.redirect_stderr(io.StringIO()) as said:
                    self.assertEqual(2, plain.main())
                self.assertIn("this guard is broken", said.getvalue())
            finally:
                plain.ROOT, plain.QML = was


class NothingTalksToTheConsole(unittest.TestCase):
    """The guard that exists because a debugging line reached somebody's terminal."""

    def against(self, files: dict[str, str]):
        """`main`, reading four blocks written for the occasion."""
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            # Every block must hold something, or the guard refuses for the right reason
            # and the case under test never runs.
            laid = {
                "desktop/qml/Placeholder.qml": "Item { }\n",
                "desktop/src/placeholder.cpp": "int placeholder() { return 0; }\n",
                "server/src/placeholder.rs": "pub fn placeholder() {}\n",
                "android/app/src/main/Placeholder.kt": "fun placeholder() {}\n",
            }
            laid.update(files)
            for name, body in laid.items():
                at = folder / name
                at.parent.mkdir(parents=True, exist_ok=True)
                at.write_text(body, encoding="utf-8")

            was = (console.ROOT, [b.where for b in console.BLOCKS])
            try:
                console.ROOT = folder
                for block in console.BLOCKS:
                    block.where = folder / block.where.relative_to(was[0])
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    return console.main(), said.getvalue()
            finally:
                console.ROOT = was[0]
                for block, where in zip(console.BLOCKS, was[1]):
                    block.where = where

    def test_four_quiet_blocks_pass(self):
        code, said = self.against({})
        self.assertEqual(code, 0)
        self.assertIn("none of them talks to the console", said)

    def test_the_line_that_actually_shipped_is_refused(self):
        code, said = self.against(
            {"desktop/qml/ImportRow.qml":
             'Item {\n  onStageChanged: console.warn("SONDE", stage)\n}\n'}
        )
        self.assertEqual(code, 1)
        self.assertIn("ImportRow.qml:2", said)

    def test_every_way_of_reaching_the_console_is_refused(self):
        for call in ("console.log(1)", "console.debug(1)", "console.trace()",
                     "console . warn(1)"):
            with self.subTest(call=call):
                code, _ = self.against(
                    {"desktop/qml/A.qml": "Item { Component.onCompleted: %s }\n" % call})
                self.assertEqual(code, 1, call)

    def test_a_developers_line_in_the_client_is_refused(self):
        for call in ("qDebug() << x;", "qInfo() << x;"):
            with self.subTest(call=call):
                code, _ = self.against({"desktop/src/A.cpp": "void a() { %s }\n" % call})
                self.assertEqual(code, 1, call)

    def test_the_diagnostics_the_program_means_to_emit_are_left_alone(self):
        # `qWarning` is how this client says a singleton could not be resolved. A rule that
        # swept it away would be a rule with exceptions, and an exception is a judgement
        # somebody has to make every time.
        code, said = self.against(
            {"desktop/src/A.cpp": 'void a() { qWarning() << "no singleton"; }\n'})
        self.assertEqual(code, 0, said)

    def test_a_developers_line_in_the_server_is_refused(self):
        for call in ("dbg!(x);", "println!(\"{x}\");", "eprintln!(\"{x}\");"):
            with self.subTest(call=call):
                code, _ = self.against({"server/src/a.rs": "fn a() { %s }\n" % call})
                self.assertEqual(code, 1, call)

    def test_the_other_spellings_of_the_same_line_are_refused(self):
        # The first rule named `println!` and `eprintln!`: `print!` and a handle on stderr walked past.
        for path, call in (
            ("server/src/a.rs", 'print!("{x}");'),
            ("server/src/a.rs", 'eprint!("{x}");'),
            ("server/src/a.rs", 'let mut e = std::io::stderr();'),
            ("server/src/a.rs", 'let o = io::stdout();'),
            ("desktop/src/a.cpp", "std::cout << x;"),
            ("desktop/src/a.cpp", "std::cerr << x;"),
            ("desktop/src/a.cpp", 'printf("%d", x);'),
            ("desktop/src/a.cpp", 'fprintf(stderr, "%d", x);'),
            ("desktop/src/a.cpp", "qCDebug(category) << x;"),
        ):
            with self.subTest(call=call):
                code, _ = self.against({path: "void a() { %s }\n" % call})
                self.assertEqual(code, 1, call)

    def test_the_prompt_and_the_version_have_a_terminal_and_a_second_main_does_not(self):
        code, said = self.against({"server/src/cli/profile.rs": "fn a() { let e = io::stderr(); }\n",
                                   "desktop/src/main.cpp": "void a() { std::cout << 1; }\n"})
        self.assertEqual(code, 0, said)
        code, _ = self.against({"server/src/cli/main.rs": 'fn a() { println!("x"); }\n'})
        self.assertEqual(code, 1)

    def test_a_developers_line_in_the_phone_application_is_refused(self):
        for call in ('Log.d("leaf", x)', "println(x)", "e.printStackTrace()"):
            with self.subTest(call=call):
                code, _ = self.against({"android/app/src/main/A.kt": "fun a() { %s }\n" % call})
                self.assertEqual(code, 1, call)

    def test_the_command_line_says_its_version_and_is_left_alone(self):
        # `main.rs` has a terminal to write to; nothing else in the server does.
        code, said = self.against({"server/src/main.rs": 'fn main() { println!("leaf"); }\n'})
        self.assertEqual(code, 0, said)

    def test_a_guard_that_reads_nothing_says_so_rather_than_passing(self):
        # The failure this shape exists to prevent, and the one `client_knows_the_contract`
        # names: a path that stops matching passes in silence and goes on passing.
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            was = (console.ROOT, [b.where for b in console.BLOCKS])
            try:
                console.ROOT = folder
                for block in console.BLOCKS:
                    block.where = folder / block.where.relative_to(was[0])
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    code = console.main()
            finally:
                console.ROOT = was[0]
                for block, where in zip(console.BLOCKS, was[1]):
                    block.where = where
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken, not the client", said.getvalue())

    def test_the_four_blocks_as_they_stand_say_nothing(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(console.main(), 0)
        self.assertIn("none of them talks to the console", said.getvalue())


class CoversStayRound(unittest.TestCase):
    """The guard that exists because three shipped covers had square corners."""

    def against(self, files: dict[str, str]):
        """`main`, reading a `qml/` written for the occasion."""
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            qml = folder / "desktop" / "qml"
            qml.mkdir(parents=True)
            # Something innocent, always: a run that matches no Rectangle refuses for the
            # right reason, and the case under test would never run.
            laid = {"Fine.qml": "Rectangle {\n    radius: 6\n}\n"}
            laid.update(files)
            for name, body in laid.items():
                (qml / name).write_text(body, encoding="utf-8")

            was = (covers_stay_round.ROOT, covers_stay_round.QML)
            try:
                covers_stay_round.ROOT = folder
                covers_stay_round.QML = qml
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    return covers_stay_round.main(), said.getvalue()
            finally:
                covers_stay_round.ROOT, covers_stay_round.QML = was

    def test_a_rounded_rectangle_that_does_not_clip_passes(self):
        code, said = self.against({})
        self.assertEqual(code, 0, said)
        self.assertIn("none of them clips to a rounding it does not have", said)

    def test_the_cover_that_actually_shipped_is_refused(self):
        code, said = self.against(
            {"SeriesHeader.qml": "Item {\n"
                                 "    Rectangle {\n"
                                 "        radius: Theme.coverRadius\n"
                                 "        clip: true\n"
                                 "        Image { }\n"
                                 "    }\n"
                                 "}\n"}
        )
        self.assertEqual(code, 1)
        self.assertIn("SeriesHeader.qml:2", said)

    def test_a_rectangle_that_opens_as_a_property_value_is_read_too(self):
        # `background: Rectangle {` began no line with the type: twenty-eight of them were not looked at.
        code, said = self.against(
            {"Bar.qml": "Item {\n    background: Rectangle {\n        radius: 8\n        clip: true\n    }\n}\n"}
        )
        self.assertEqual(code, 1)
        self.assertIn("Bar.qml:2", said)

    def test_a_brace_in_a_string_does_not_end_the_rectangle(self):
        # The `}` of the label closed the block early, and the `clip` after it fell to nobody.
        code, said = self.against(
            {"Tag.qml": 'Rectangle {\n    radius: 8\n    property string mark: "}"\n    clip: true\n}\n'}
        )
        self.assertEqual(code, 1)
        self.assertIn("Tag.qml:1", said)

    def test_a_clip_in_a_comment_is_not_a_clip(self):
        code, said = self.against({"Note.qml": "Rectangle {\n    radius: 8\n    // clip: true\n}\n"})
        self.assertEqual(code, 0, said)

    def test_clipping_without_a_rounding_is_left_alone(self):
        # A square rectangle that clips tells the truth: there is no corner to lie about.
        code, said = self.against({"List.qml": "Rectangle {\n    clip: true\n}\n"})
        self.assertEqual(code, 0, said)

    def test_a_childs_clip_is_not_its_parents(self):
        # The row of the import dialog rounds its own corners and holds a clipped list. It
        # is not the defect, and a guard reading the whole subtree would accuse every panel.
        code, said = self.against(
            {"Row.qml": "Rectangle {\n"
                        "    radius: 8\n"
                        "    ListView {\n"
                        "        clip: true\n"
                        "    }\n"
                        "}\n"}
        )
        self.assertEqual(code, 0, said)

    def test_it_refuses_to_see_nothing(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            empty = folder / "desktop" / "qml"
            empty.mkdir(parents=True)
            was = (covers_stay_round.ROOT, covers_stay_round.QML)
            try:
                covers_stay_round.ROOT, covers_stay_round.QML = folder, empty
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    code = covers_stay_round.main()
            finally:
                covers_stay_round.ROOT, covers_stay_round.QML = was
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken", said.getvalue())


class TestsStayOffTheBus(unittest.TestCase):
    """The guard that exists because green test runs wrote on somebody's desktop."""

    def against(self, files: dict[str, str]):
        """`main`, reading a `desktop/tests/` written for the occasion."""
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            tests = folder / "desktop" / "tests"
            tests.mkdir(parents=True)
            # A boot that is handed one, always: a run that finds none refuses for the right
            # reason and the case under test never runs.
            laid = {"fine.cpp": "void a() { Boot::run(engine, *qGuiApp, nowhere()); }\n"}
            laid.update(files)
            for name, body in laid.items():
                (tests / name).write_text(body, encoding="utf-8")

            was = (bus.ROOT, bus.TESTS)
            try:
                bus.ROOT, bus.TESTS = folder, tests
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    return bus.main(), said.getvalue()
            finally:
                bus.ROOT, bus.TESTS = was

    def test_a_boot_handed_a_bus_passes(self):
        code, said = self.against({})
        self.assertEqual(code, 0, said)
        self.assertIn("none of them is the session's", said)

    def test_the_boot_that_actually_shipped_is_refused(self):
        code, said = self.against(
            {"seam.cpp": "void a() { Boot::run(engine, *qGuiApp); }\n"})
        self.assertEqual(code, 1)
        self.assertIn("seam.cpp:1", said)

    def test_a_boot_on_the_default_bus_written_in_a_header_is_refused(self):
        code, said = self.against(
            {"seam.h": "inline void a() { Boot::run(engine, *qGuiApp); }\n"})
        self.assertEqual(code, 1)
        self.assertIn("seam.h:1", said)

    def test_a_notifier_on_the_default_bus_is_refused(self):
        for built in ("Notifier bus;", "Notifier bus();"):
            with self.subTest(built=built):
                code, _ = self.against({"warns.cpp": "void a() { %s }\n" % built})
                self.assertEqual(code, 1, built)

    def test_a_notifier_handed_one_is_left_alone(self):
        code, said = self.against(
            {"warns.cpp": 'void a() { Notifier bus(QDBusConnection(u"nowhere"_s)); }\n'})
        self.assertEqual(code, 0, said)

    def test_the_static_that_sends_nothing_is_left_alone(self):
        # `announcement` composes and returns; it has no bus to speak on.
        code, said = self.against(
            {"warns.cpp": 'void a() { auto m = Notifier::announcement(u"a"_s, u"b"_s); }\n'})
        self.assertEqual(code, 0, said)

    def test_a_line_of_comment_explains_the_rule_without_breaking_it(self):
        code, said = self.against(
            {"warns.cpp": "// Handed one, never `Boot::run(engine, app)` on its own.\n"})
        self.assertEqual(code, 0, said)

    def test_it_refuses_to_see_nothing(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            empty = folder / "desktop" / "tests"
            empty.mkdir(parents=True)
            was = (bus.ROOT, bus.TESTS)
            try:
                bus.ROOT, bus.TESTS = folder, empty
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    code = bus.main()
            finally:
                bus.ROOT, bus.TESTS = was
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken", said.getvalue())


class OneFileOwnsIt(unittest.TestCase):
    """The guard that exists because eleven places wrote the same six lines."""

    def against(self, files: dict[str, str]):
        """`main`, reading a `qml/` written for the occasion."""
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            qml = folder / "desktop" / "qml"
            qml.mkdir(parents=True)
            # Every owner must hold its own shape, or the guard refuses for the right reason
            # and the case under test never runs.
            laid = {
                "Glyph.qml": "Item { ColorOverlay { } }\n",
                "CardLift.qml": "RectangularGlow {\n  glowRadius: 8\n  z: -1\n}\n",
                "RoundedCover.qml": "Item { OpacityMask { } }\n",
            }
            laid.update(files)
            for name, body in laid.items():
                (qml / name).write_text(body, encoding="utf-8")

            was = (owns.ROOT, owns.QML)
            try:
                owns.ROOT, owns.QML = folder, qml
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    return owns.main(), said.getvalue()
            finally:
                owns.ROOT, owns.QML = was

    def test_a_brace_in_a_string_does_not_move_the_block_of_a_copy(self):
        # The glow below is a lift only with its `glowRadius`; a `"}"` in the line above ended its block early.
        code, said = self.against(
            {"Card.qml": 'Item {\n    property string mark: "}"\n    RectangularGlow {\n        glowRadius: 8\n    }\n}\n'}
        )
        self.assertEqual(code, 1)
        self.assertIn("Card.qml:3", said)

    def test_one_owner_each_passes(self):
        code, said = self.against({})
        self.assertEqual(code, 0, said)
        self.assertIn("no second copy", said)

    def test_a_second_tinted_glyph_is_refused(self):
        code, said = self.against({"Bar.qml": "Item { ColorOverlay { source: x } }\n"})
        self.assertEqual(code, 1)
        self.assertIn("Bar.qml:1", said)

    def test_a_second_lift_is_refused(self):
        code, said = self.against(
            {"Card.qml": 'Rectangle {\n  color: "#000000"\n  z: -1\n}\n'})
        self.assertEqual(code, 1, said)

    def test_a_second_blurred_lift_is_refused(self):
        code, said = self.against(
            {"Panel.qml": "Item {\n  RectangularGlow {\n    glowRadius: 12\n  }\n}\n"})
        self.assertEqual(code, 1, said)
        self.assertIn("Panel.qml:2", said)

    def test_a_black_fill_pushed_off_what_it_sits_under_is_a_lift(self):
        # What the menu and the filter panel each drew: no `z`, an offset instead.
        code, said = self.against(
            {"Menu.qml": 'Rectangle {\n  x: 2\n  y: 6\n  color: "#000000"\n'
                         "  opacity: 0.52\n}\n"})
        self.assertEqual(code, 1, said)
        self.assertIn("Menu.qml:4", said)

    def test_a_hairline_behind_a_row_is_not_a_lift(self):
        # `z: -1` on its own is any line drawn behind something. The pair is the shape.
        code, said = self.against(
            {"Tabs.qml": "Rectangle {\n  color: Theme.rule\n  z: -1\n}\n"})
        self.assertEqual(code, 0, said)

    def test_a_veil_is_not_a_lift_either(self):
        # A black fill with nothing behind it is a veil, which several covers wear.
        code, said = self.against(
            {"Menu.qml": 'Rectangle {\n  color: "#000000"\n  opacity: 0.74\n}\n'})
        self.assertEqual(code, 0, said)

    def test_a_second_rounded_mask_is_refused(self):
        code, said = self.against(
            {"Band.qml": "Image { layer.effect: OpacityMask { } }\n"})
        self.assertEqual(code, 1, said)

    def test_a_line_of_comment_explains_the_rule_without_breaking_it(self):
        code, said = self.against({"Note.qml": "// A ColorOverlay belongs in Glyph.qml.\n"})
        self.assertEqual(code, 0, said)

    def test_it_refuses_an_owner_that_lost_its_own_shape(self):
        code, said = self.against({"Glyph.qml": "Item { }\n"})
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken", said)


class TapsStayWhereTheyLand(unittest.TestCase):
    """The guard that exists because a click in the filter panel opened the series behind."""

    def against(self, files: dict[str, str]):
        """`main`, reading a `qml/` written for the occasion."""
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            qml = folder / "desktop" / "qml"
            qml.mkdir(parents=True)
            # Something innocent, always: a run that matches no TapHandler refuses for the
            # right reason, and the case under test would never run.
            laid = {"Fine.qml": "Item {\n    TapHandler {\n"
                                "        gesturePolicy: TapHandler.ReleaseWithinBounds\n"
                                "    }\n}\n"}
            laid.update(files)
            for name, body in laid.items():
                (qml / name).write_text(body, encoding="utf-8")
            was = (taps.ROOT, taps.QML)
            try:
                taps.ROOT, taps.QML = folder, qml
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    return taps.main(), said.getvalue()
            finally:
                taps.ROOT, taps.QML = was

    def test_a_handler_that_takes_the_press_passes(self):
        code, said = self.against({})
        self.assertEqual(code, 0, said)
        self.assertIn("every one takes the press for itself", said)

    def test_the_heading_that_let_the_click_through_is_refused(self):
        code, said = self.against(
            {"FilterAxis.qml": "Rectangle {\n"
                               "    TapHandler {\n"
                               "        onTapped: axisItem.open = !axisItem.open\n"
                               "    }\n"
                               "}\n"}
        )
        self.assertEqual(code, 1)
        self.assertIn("FilterAxis.qml:2", said)

    def test_a_handler_written_on_one_line_is_read_too(self):
        code, said = self.against(
            {"Tabs.qml": "Item {\n    TapHandler { onTapped: bar.chosen(0) }\n}\n"}
        )
        self.assertEqual(code, 1)
        self.assertIn("Tabs.qml:2", said)

    def test_a_policy_on_the_next_handler_does_not_count_for_this_one(self):
        code, said = self.against(
            {"Two.qml": "Item {\n"
                        "    TapHandler { }\n"
                        "    TapHandler {\n"
                        "        gesturePolicy: TapHandler.ReleaseWithinBounds\n"
                        "    }\n"
                        "}\n"}
        )
        self.assertEqual(code, 1)
        self.assertIn("Two.qml:2", said)

    def test_a_brace_in_a_string_does_not_hide_the_policy_of_the_next_handler(self):
        # The count ended the first block at the `}` of the string and read the second's policy as its own.
        code, said = self.against(
            {"Brace.qml": 'Item {\n    TapHandler {\n        onTapped: say("}")\n    }\n'
                          "    TapHandler {\n        gesturePolicy: TapHandler.ReleaseWithinBounds\n    }\n}\n"}
        )
        self.assertEqual(code, 1)
        self.assertIn("Brace.qml:2", said)

    def test_a_policy_named_only_in_a_comment_is_not_one(self):
        code, said = self.against(
            {"Note.qml": "Item {\n    TapHandler {\n        // gesturePolicy: TapHandler.ReleaseWithinBounds\n    }\n}\n"}
        )
        self.assertEqual(code, 1)
        self.assertIn("Note.qml:2", said)

    def test_it_refuses_to_see_nothing(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder)
            empty = folder / "desktop" / "qml"
            empty.mkdir(parents=True)
            was = (taps.ROOT, taps.QML)
            try:
                taps.ROOT, taps.QML = folder, empty
                said = io.StringIO()
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
                    code = taps.main()
            finally:
                taps.ROOT, taps.QML = was
        self.assertEqual(code, 2)
        self.assertIn("this guard is broken", said.getvalue())

    def test_the_client_as_it_stands_passes(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(taps.main(), 0)


class SharesWhatItReadsOfQml(unittest.TestCase):
    """`_qml.py`, which five guards counted braces without."""

    def test_the_inside_of_strings_and_comments_is_blanked_and_nothing_moves(self):
        source = 'a { text: "}" // } here\n b { /* { */ c: 1 } }\n'
        quiet = _qml.masked(source)
        self.assertEqual(len(quiet), len(source))
        self.assertEqual(quiet.count("\n"), source.count("\n"))
        self.assertEqual((quiet.count("{"), quiet.count("}")), (2, 2))

    def test_an_escaped_quote_does_not_end_a_string(self):
        quiet = _qml.masked('say("a \\" } b") }')
        self.assertEqual(quiet.count("}"), 1)

    def test_a_string_that_was_never_closed_stops_at_its_line(self):
        quiet = _qml.masked('x: "oops\nTextFormat { }\n')
        self.assertIn("TextFormat { }", quiet)

    def test_the_closing_brace_is_the_one_that_matches(self):
        quiet = _qml.masked('A { B { "}" } C { } }')
        self.assertEqual(_qml.matching_brace(quiet, 2), len(quiet) - 1)

    def test_a_block_that_never_closes_ends_with_the_text(self):
        self.assertEqual(_qml.matching_brace("A { B {", 2), len("A { B {"))

    def test_every_qml_file_is_listed_sub_folders_included(self):
        with tempfile.TemporaryDirectory() as folder:
            root = pathlib.Path(folder)
            (root / "parts").mkdir()
            (root / "A.qml").write_text("")
            (root / "parts" / "B.qml").write_text("")
            (root / "notes.txt").write_text("")
            self.assertEqual([p.name for p in _qml.qml_files(root)], ["A.qml", "B.qml"])


class PalettesStayDistinct(unittest.TestCase):
    def one(self, **accent):
        """A palette whose light and dark accents are the given ones, everything else fine."""
        def mode(a, on):
            return dict(paper="#111111", surface="#222222", onPaper="#333333", rule="#444444",
                        ink="#EEEEEE", inkSoft="#AAAAAA", inkFaint="#888888", accent=a,
                        wash="#202020", lip="#303030", on=on, cover=a)
        return [dict(id="x", name="X", light=mode(accent["light"], "#FFFFFF"),
                     dark=mode(accent["dark"], "#0C100E"))]

    def test_a_colour_that_is_nearly_black_is_refused(self):
        found = palettes.problems(self.one(light="#B0644F", dark="#101010"))
        self.assertTrue(any("close to black or white" in f for f in found), found)

    def test_a_colour_that_is_nearly_white_is_refused(self):
        found = palettes.problems(self.one(light="#B0644F", dark="#F4F0F0"))
        self.assertTrue(any("close to black or white" in f for f in found), found)

    def test_a_green_that_is_the_communes_cousin_is_refused(self):
        found = palettes.problems(self.one(light="#1F7A4A", dark="#40C080"))
        self.assertTrue(any("commune's green" in f for f in found), found)

    def test_a_word_that_cannot_be_read_on_its_accent_is_refused(self):
        found = palettes.problems(self.one(light="#C9A050", dark="#C9806F"))
        self.assertTrue(any("word on the accent" in f for f in found), found)

    def test_a_palette_missing_a_token_is_refused(self):
        p = self.one(light="#B0644F", dark="#C9806F")
        del p[0]["dark"]["lip"]
        self.assertTrue(any("must say exactly" in f for f in palettes.problems(p)))

    def test_an_id_the_server_would_refuse_is_refused(self):
        p = self.one(light="#B0644F", dark="#C9806F")
        p[0]["id"] = "Terre cuite"
        self.assertTrue(any("lowercase" in f for f in palettes.problems(p)))

    def test_it_refuses_to_see_nothing(self):
        self.assertTrue(palettes.problems([]))

    def test_the_palettes_as_they_stand_pass(self):
        found = palettes.problems(json.loads(palettes.PALETTES.read_text(encoding="utf-8")))
        self.assertEqual(found, [])

    def test_the_client_no_longer_names_its_colour_where_it_means_its_role(self):
        found, read = palettes.uses_the_old_word()
        self.assertGreater(read, 100)
        self.assertEqual(found, [])


class AndroidSpeaksEveryLanguage(unittest.TestCase):
    """The guard that exists because a missing string falls back to French without a word."""

    def written(self, folder: pathlib.Path, files: dict[str, str]) -> pathlib.Path:
        for name, body in files.items():
            at = folder / name / "strings.xml"
            at.parent.mkdir(parents=True, exist_ok=True)
            at.write_text('<resources>%s</resources>' % body, encoding="utf-8")
        return folder

    def test_a_translation_missing_a_string_is_named(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">a</string><string name="b">b</string>',
                "values-en": '<string name="a">a</string>',
                "values-de": '<string name="a">a</string><string name="b">b</string>',
            })
            lines, read = phone_words.gaps(res)
        self.assertEqual(read, 2)
        self.assertEqual(lines, ["✗ values-en: « b » is not translated"])

    def test_a_string_the_source_does_not_have_is_named_too(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">a</string>',
                "values-en": '<string name="a">a</string><string name="old">x</string>',
                "values-de": '<string name="a">a</string>',
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(lines, ["✗ values-en: « old » is not in the source"])

    def test_what_the_source_marks_untranslatable_is_not_asked_of_a_translation(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">a</string><string name="url" translatable="false">u</string>',
                "values-en": '<string name="a">a</string>',
                "values-de": '<string name="a">a</string>',
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(lines, [])

    def test_plurals_are_compared_by_name(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<plurals name="n"><item quantity="one">1</item><item quantity="other">n</item></plurals>',
                "values-ja": '<plurals name="n"><item quantity="other">n</item></plurals>',
                "values-de": '<plurals name="n"><item quantity="one">1</item><item quantity="other">n</item></plurals>',
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(lines, [])

    def test_a_translation_that_loses_an_argument_is_named(self):
        # `%1$s` missing formats the sentence without the title it was written to carry.
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">Lire %1$s en %2$d</string>',
                "values-en": '<string name="a">Read it</string>',
                "values-de": '<string name="a">Lies %2$d von %1$s</string>',
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(len(lines), 1)
        self.assertIn("values-en: « a » formats [], the source [(1, 's'), (2, 'd')]", lines[0])

    def test_an_argument_the_source_does_not_have_is_named_too(self):
        # `String.format` throws on it, when the screen is drawn.
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">Lire</string>',
                "values-en": '<string name="a">Read %s</string>',
                "values-de": '<string name="a">Lesen</string>',
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(len(lines), 1)
        self.assertIn("values-en", lines[0])

    def test_an_unnumbered_argument_equals_the_same_one_numbered(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">%s sur %d, 100%%</string>',
                "values-en": '<string name="a">%2$d of %1$s</string>',
                "values-de": '<string name="a">%s von %d</string>',
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(lines, [])

    def test_a_string_that_is_not_a_format_is_not_compared(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a" formatted="false">100% sûr %s</string>',
                "values-en": '<string name="a" formatted="false">100% sure</string>',
                "values-de": '<string name="a" formatted="false">100% sicher</string>',
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(lines, [])

    def test_the_arguments_of_a_plural_are_those_of_all_its_quantities(self):
        # "one" says "1 tome" and names no number: it must not be asked for one.
        with tempfile.TemporaryDirectory() as folder:
            plural = ('<plurals name="n"><item quantity="one">1 tome</item>'
                      '<item quantity="other">%d tomes</item></plurals>')
            res = self.written(pathlib.Path(folder), {
                "values": plural, "values-en": plural, "values-de": plural,
            })
            lines, _ = phone_words.gaps(res)
        self.assertEqual(lines, [])

    def test_a_language_folder_with_no_strings_file_is_a_gap_not_a_silence(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">a</string>',
                "values-en": '<string name="a">a</string>',
                "values-de": '<string name="a">a</string>',
            })
            (res / "values-ja").mkdir()
            (res / "values-ja" / "other.xml").write_text("<resources/>", encoding="utf-8")
            (res / "values-night").mkdir()
            lines, read = phone_words.gaps(res)
        self.assertEqual(read, 2)
        self.assertEqual(lines, ["✗ values-ja: a language the application ships, with no strings.xml"])

    def test_a_gap_makes_the_guard_fail_and_says_how_many(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {
                "values": '<string name="a">a</string><string name="b">b</string>',
                "values-en": '<string name="a">a</string>',
                "values-de": '<string name="a">a</string><string name="b">b</string>',
            })
            said = io.StringIO()
            with unittest.mock.patch.object(phone_words, "RES", res), \
                    contextlib.redirect_stderr(said):
                self.assertEqual(phone_words.main(), 1)
        self.assertIn("« b » is not translated", said.getvalue())
        self.assertIn("1 gap(s)", said.getvalue())

    def test_a_guard_that_finds_no_translation_says_it_is_broken_and_not_the_application(self):
        with tempfile.TemporaryDirectory() as folder:
            res = self.written(pathlib.Path(folder), {"values": '<string name="a">a</string>'})
            said = io.StringIO()
            with unittest.mock.patch.object(phone_words, "RES", res), \
                    contextlib.redirect_stderr(said):
                self.assertEqual(phone_words.main(), 2)
        self.assertIn("this guard is broken, not the application", said.getvalue())

    def test_the_translations_as_they_stand_are_complete(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(phone_words.main(), 0)


if __name__ == "__main__":
    unittest.main()
