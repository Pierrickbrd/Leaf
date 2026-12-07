package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class SeriesModelTest {
    @get:org.junit.Rule val french = French()

    private fun volume(n: Int, published: String? = null) = Volume("v$n", false, n.toDouble(), null, 50, published)
    private val volumes = (1..6).map { volume(it) }
    private fun arc(id: String, from: Int, to: Int, parent: String? = null, position: Int = 0, unit: String = "VOLUME") =
        Arc(id, id, unit, from.toDouble(), to.toDouble(), position, parent)

    @Test
    fun a_saga_holding_arcs_is_a_header_and_a_folded_one_hides_its_volumes() {
        val arcs = listOf(arc("saga", 1, 4, position = 0), arc("a", 1, 2, "saga"), arc("b", 3, 4, "saga"))
        val open = SeriesModel.lines(volumes, arcs, emptySet())
        assertTrue(open[0] is Line.Saga && !(open[0] as Line.Saga).collapsed)
        assertTrue(open[1] is Line.Stretch)
        // saga, arc a, v1, v2, arc b, v3, v4, then the two volumes outside it
        assertEquals(9, open.size)
        val folded = SeriesModel.lines(volumes, arcs, setOf("saga"))
        assertEquals(listOf(Line.Saga::class, Line.Row::class, Line.Row::class), folded.map { it::class })
        assertTrue((folded[0] as Line.Saga).collapsed)
    }

    @Test
    fun a_top_level_arc_with_no_children_is_a_stretch_not_a_saga() {
        val lines = SeriesModel.lines(volumes, listOf(arc("solo", 1, 3)), emptySet())
        assertTrue(lines[0] is Line.Stretch)
        assertEquals(3, lines.count { it is Line.Row && (it.volume.number ?: 0.0) <= 3.0 })
    }

    @Test
    fun an_arc_counted_in_chapters_draws_no_header() {
        val lines = SeriesModel.lines(volumes, listOf(arc("c", 1, 3, unit = "CHAPTER")), emptySet())
        assertTrue(lines.all { it is Line.Row })
    }

    @Test
    fun the_button_resumes_the_open_volume_then_starts_the_first_unread_then_reads_again() {
        val marks = mapOf("v1" to Mark(50, 50, true), "v2" to Mark(12, 50, false))
        assertEquals(Target(volumes[1], Go.Resume, 12), SeriesModel.target(volumes, marks))
        val done = mapOf("v1" to Mark(50, 50, true))
        assertEquals(Go.Start, SeriesModel.target(volumes, done)?.go)
        assertEquals("v2", SeriesModel.target(volumes, done)?.volume?.id)
        val all = volumes.associate { it.id to Mark(50, 50, true) }
        assertEquals(Target(volumes[0], Go.Again, 0), SeriesModel.target(volumes, all))
        assertNull(SeriesModel.target(emptyList(), emptyMap()))
    }

    @Test
    fun the_years_are_one_or_a_range_or_nothing() {
        assertNull(SeriesModel.years(volumes))
        assertEquals("2001", SeriesModel.years(listOf(volume(1, "2001-03-04"), volume(2, "2001-09-01"))))
        assertEquals("2000\u00A0–\u00A02021", SeriesModel.years(listOf(volume(1, "2021-01-01"), volume(2, "2000-05-05"))))
    }
}

class SeriesNamingTest {
    @get:org.junit.Rule val french = French()

    @Test
    fun a_file_named_by_its_hash_is_counted_by_its_place_and_a_webtoons_are_chapters() {
        val raw = listOf(
            Volume("a", false, null, "4ea6773cb7ddb83d", 86, null),
            Volume("b", false, null, "Prologue", 80, null),
        )
        val named = SeriesModel.named(raw, webtoon = true)
        assertNull(named[0].title)
        assertEquals("Chapitre 1", Words.entryLabel(named[0].chapter, named[0].number, null))
        assertEquals("Chapitre 2 · Prologue", Words.entryLabel(named[1].chapter, named[1].number, named[1].title))
        assertEquals("Tome 1", Words.entryLabel(SeriesModel.named(raw, false)[0].chapter, 1.0, null))
    }
}

class SeriesMarkedTest {
    private val info = Info("s", "w", "S", null, emptyList(), emptyList(), null, null, null, null, null, emptyList(), null, null, 3, 0)
    private val volumes = (1..3).map { Volume("v$it", false, it.toDouble(), null, 40, null) }
    private val detail = Detail(info, volumes, emptyList(), emptyMap(), emptyList(), emptyList())

    @Test
    fun marking_one_volume_read_changes_it_and_the_count_at_once() {
        val now = detail.marked(true, volumes[1])
        assertEquals(true, now.marks["v2"]?.finished)
        assertNull(now.marks["v1"])
        assertEquals(1, now.info.read)
    }

    @Test
    fun marking_the_series_unread_clears_every_volume() {
        val all = detail.marked(true, null)
        assertEquals(3, all.info.read)
        assertEquals(0, all.marked(false, null).info.read)
    }

    @Test
    fun a_volume_read_to_the_end_and_marked_unread_goes_back_to_page_nought_and_not_to_98_percent() {
        val read = detail.marked(true, volumes[0])
        assertEquals(40, read.marks["v1"]?.page)
        val back = read.marked(false, volumes[0]).marks["v1"]!!
        assertEquals(0, back.page)
        assertEquals(false, back.finished)
    }
}

class NounTest {
    @get:org.junit.Rule val french = French()

    @Test
    fun the_word_follows_what_the_series_holds() {
        assertEquals(Noun.Volume, Noun.of(12, 12, "manga"))
        assertEquals(Noun.Album, Noun.of(12, 12, "bd"))
        assertEquals(Noun.Chapter, Noun.of(54, 0, "webtoon"))
        assertEquals(Noun.Item, Noun.of(20, 12, "manga"))
        assertEquals(Noun.Volume, Noun.of(0, 0, null))
    }

    @Test
    fun counts_and_reading_agree_with_the_word() {
        assertEquals("1 chapitre", Noun.Chapter.counted(1))
        assertEquals("54 chapitres", Noun.Chapter.counted(54))
        assertEquals("3 chapitres lus sur 54", Noun.Chapter.readOf(3, 54))
        assertEquals("1 tome lu sur 5", Noun.Volume.readOf(1, 5))
        assertEquals("Pas encore commencée", Noun.Item.readOf(0, 9))
        assertEquals("Chapitres", Noun.Chapter.tab)
    }
}

class EanTest {
    @Test
    fun an_isbn_13_with_its_hyphens_is_shown_on_two_lines_and_drawn_in_95_modules() {
        val code = Ean.read("978-2-205-05812-3")!!
        assertEquals("9782205058123", code.digits)
        assertEquals(listOf("978-2-205", "05812-3"), code.lines)
        assertEquals(95, code.modules.length)
        assertTrue(code.modules.startsWith("101") && code.modules.endsWith("101"))
        assertEquals(6, code.bars.count { it.guard })
    }

    @Test
    fun an_isbn_10_becomes_its_978_number_and_a_wrong_check_digit_draws_nothing() {
        assertEquals("9780306406157", Ean.read("0-306-40615-2")!!.digits)
        assertNull(Ean.read("978-2-205-05812-4"))
        assertNull(Ean.read("12345"))
        assertNull(Ean.read("4006381333931"))
    }

    @Test
    fun bare_digits_are_grouped_without_claiming_a_structure() {
        assertEquals(listOf("978 2205", "05812 3"), Ean.read("9782205058123")!!.lines)
    }
}

class SeriesCacheTest {
    private fun detail(name: String, vararg arcs: Arc) = Detail(
        Info("s", "w", name, null, emptyList(), emptyList(), null, null, null, null, null, emptyList(), null, null, 2, 0),
        listOf(Volume("v1", false, 1.0, null, 10, null), Volume("v2", false, 2.0, null, 10, null)),
        arcs.toList(), emptyMap(), emptyList(), emptyList(),
    )

    @org.junit.Before fun empty() = SeriesCache.forget()

    @Test
    fun a_series_opened_before_is_given_back_and_one_never_opened_is_not() {
        SeriesCache.put(null, "p1", "s", detail("Blacksad"))
        assertEquals("Blacksad", SeriesCache.get(null, "p1", "s")?.info?.name)
        assertNull(SeriesCache.get(null, "p1", "other"))
    }

    @Test
    fun another_profile_or_another_library_is_never_shown_what_this_one_read() {
        SeriesCache.put(null, "p1", "s", detail("Blacksad"))
        assertNull(SeriesCache.get(null, "p2", "s"))
        assertNull(SeriesCache.get("personal", "p1", "s"))
    }

    @Test
    fun forgetting_leaves_nothing_and_only_the_latest_are_kept() {
        for (i in 1..60) SeriesCache.put(null, "p", "s$i", detail("n$i"))
        assertNull(SeriesCache.get(null, "p", "s1"))
        assertEquals("n60", SeriesCache.get(null, "p", "s60")?.info?.name)
        SeriesCache.forget()
        assertNull(SeriesCache.get(null, "p", "s60"))
    }

    @Test
    fun a_series_drawn_from_the_cache_opens_with_the_same_sagas_folded_as_one_just_loaded() {
        val saga = Arc("saga", "Saga", "VOLUME", 5.0, 9.0, 0, null)
        val inner = Arc("in", "In", "VOLUME", 5.0, 9.0, 0, "saga")
        assertEquals(setOf("saga"), foldedAtOpening(detail("x", saga, inner)))
    }
}
