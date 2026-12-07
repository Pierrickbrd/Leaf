package github.pierrickbrd.leaf

import kotlinx.coroutines.runBlocking
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test

/** What the reader asks of the server when a volume opens, and how it turns what it hears into where to stand. */
class ReaderModelTest {
    @get:Rule val french = French()

    private fun volume(id: String, number: Double? = 1.0) = Volume(id, false, number, null, 10, null)
    private fun info(medium: String? = null, direction: String? = null, chosen: String? = null) = Info(
        "s", "w", "Serie", null, emptyList(), emptyList(), medium, null, null, null, null, emptyList(), direction, chosen, 2, 0,
    )

    private fun book(pages: Int = 10, medium: String? = null, direction: String? = null, chosen: String? = null, volumes: List<Volume> = listOf(volume("a"), volume("b"))) =
        ReaderBook(volumes[0], info(medium, direction, chosen), volumes, (0 until pages).map { PageInfo(it, null, null, false) }, emptyList(), 0, -1, false)

    @Test fun the_pages_of_a_volume_are_read_with_their_shape_when_the_archive_said_it() {
        val pages = ReaderModel.parsePages("""[{"number":0,"width":800,"height":1200,"spread":false},{"number":1,"width":null,"height":null,"spread":true}]""")!!
        assertEquals(PageInfo(0, 800, 1200, false), pages[0])
        assertEquals(PageInfo(1, null, null, true), pages[1])
        assertNull(ReaderModel.parsePages("nonsense"))
    }

    @Test fun where_the_reader_stood_is_read_and_a_volume_never_opened_has_no_mark() {
        assertEquals(Mark(4, 10, false), ReaderModel.parseProgress("""{"page":4,"pageCount":10,"finished":false}"""))
        assertNull(ReaderModel.parseProgress("nonsense"))
    }

    @Test fun the_page_to_open_on_is_the_cover_for_what_was_never_opened_or_was_finished_and_stays_inside_the_volume() {
        assertEquals(0, ReaderModel.startOf(null, 10))
        assertEquals(0, ReaderModel.startOf(Mark(9, 10, true), 10))
        assertEquals(4, ReaderModel.startOf(Mark(4, 10, false), 10))
        assertEquals(9, ReaderModel.startOf(Mark(40, 10, false), 10))
        assertEquals(0, ReaderModel.startOf(Mark(3, 0, false), 0))
    }

    @Test fun every_page_turned_is_recorded_backwards_too_and_the_last_is_the_end() {
        assertEquals("""{"page":3}""", ReaderModel.record(3, 10, 2, false).toString())
        val back = ReaderModel.record(3, 10, 5, false)
        assertTrue(back.getBoolean("rewind"))
        assertFalse(back.getBoolean("finished"))
        assertTrue(ReaderModel.record(9, 10, 8, false).getBoolean("finished"))
        val again = ReaderModel.record(2, 10, 2, true)
        assertTrue(again.getBoolean("rewind"))
        assertFalse(again.getBoolean("finished"))
        val end = ReaderModel.record(9, 10, 9, true)
        assertTrue(end.getBoolean("finished") && end.getBoolean("rewind"))
    }

    @Test fun chapters_are_found_by_the_page_they_begin_on() {
        val chapters = listOf(ChapterMark("Un", 0), ChapterMark("Deux", 5), ChapterMark("Perdu", null), ChapterMark("Trois", 5), ChapterMark("Quatre", 8))
        assertEquals(listOf(0, 5, 8), ReaderModel.starts(chapters))
        assertEquals("Un", ReaderModel.chapterAt(chapters, 3)!!.label)
        assertEquals("Quatre", ReaderModel.chapterAt(chapters, 9)!!.label)
        assertNull(ReaderModel.chapterAt(listOf(ChapterMark("Tard", 4)), 2))
        val starts = listOf(0, 5, 8)
        assertEquals(5, ReaderModel.chapterStep(starts, 3, true, 9))
        assertEquals(9, ReaderModel.chapterStep(starts, 8, true, 9))
        assertEquals(5, ReaderModel.chapterStep(starts, 7, false, 9))
        assertEquals(0, ReaderModel.chapterStep(starts, 0, false, 9))
    }

    @Test fun a_book_knows_its_last_page_what_follows_it_and_how_its_pages_turn() {
        val one = book()
        assertEquals(9, one.last)
        assertEquals("b", one.next!!.id)
        assertNull(book(volumes = listOf(volume("a"))).next)
        assertFalse(one.webtoon)
        assertTrue(book(medium = "webtoon").webtoon)
        // A direction is not a medium: only the contract's own words are read.
        assertFalse(book(direction = "WEBTOON").webtoon)
        assertFalse(book(direction = "VERTICAL").webtoon)
        assertEquals(ReadingDirection.LeftToRight, one.direction)
        assertEquals(ReadingDirection.RightToLeft, book(direction = "RIGHT_TO_LEFT").direction)
        assertEquals(ReadingDirection.Vertical, book(direction = "RIGHT_TO_LEFT", chosen = "VERTICAL").direction)
    }

    @Test fun a_volume_opens_with_its_series_its_pages_its_chapters_and_where_the_reader_stood() {
        LocalServer().use { server ->
            server.on("/entries/e1/pages", 200, """[{"number":0},{"number":1},{"number":2}]""")
                .on("/entries/e1/chapters", 200, """[{"label":"Un","startPage":0}]""")
                .on("/entries/e1/progress", 200, """{"page":2,"pageCount":3,"finished":false}""")
                .on("/series/s", 200, """{"id":"s","name":"Serie","entryCount":1}""")
                .on("/series/s/entries", 200, """[{"id":"e1","type":"VOLUME","number":1,"pageCount":3}]""")
                .on("/series/s/progress", 200, "[]")
            val book = runBlocking { ReaderModel.load(Api(FixedWire(server.address)), "s", "e1", 1080) }!!
            assertEquals(3, book.pages.size)
            assertEquals(2, book.start)
            assertEquals(2, book.held)
            assertFalse(book.finishedBefore)
            assertEquals("Un", book.chapters.single().label)
            assertTrue(server.heard.any { it.path == "/entries/e1/pages" })
        }
    }

    @Test fun a_volume_with_nothing_asked_of_it_before_has_no_held_page_and_one_read_to_the_end_says_so() {
        LocalServer().use { server ->
            server.on("/entries/e1/pages", 200, """[{"number":0},{"number":1}]""")
                .on("/entries/e1/chapters", 404)
                .on("/entries/e1/progress", 204)
                .on("/series/s", 200, """{"id":"s","name":"Serie"}""")
                .on("/series/s/entries", 200, """[{"id":"e1","type":"VOLUME","number":1}]""")
            val fresh = runBlocking { ReaderModel.load(Api(FixedWire(server.address)), "s", "e1", 800) }!!
            assertEquals(-1, fresh.held)
            assertEquals(0, fresh.start)
            assertTrue(fresh.chapters.isEmpty())
            server.on("/entries/e1/progress", 200, """{"page":1,"pageCount":2,"finished":true}""")
            val done = runBlocking { ReaderModel.load(Api(FixedWire(server.address)), "s", "e1", 800) }!!
            assertTrue(done.finishedBefore)
            assertEquals(0, done.start)
        }
    }

    @Test fun a_volume_that_cannot_be_drawn_is_nothing() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            server.on("/series/s", 200, """{"id":"s","name":"Serie"}""").on("/series/s/entries", 200, """[{"id":"other","type":"VOLUME","number":1}]""")
                .on("/entries/e1/pages", 200, """[{"number":0}]""")
            assertNull("the volume is not in its series", runBlocking { ReaderModel.load(api, "s", "e1", 800) })
            server.on("/entries/e1/pages", 500)
            assertNull("no pages", runBlocking { ReaderModel.load(api, "s", "e1", 800) })
            server.on("/entries/e1/pages", 200, """[{"number":0}]""").on("/series/s", 500)
            assertNull("no series", runBlocking { ReaderModel.load(api, "s", "e1", 800) })
        }
    }
}
