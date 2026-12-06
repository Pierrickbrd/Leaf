package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.click
import androidx.compose.ui.test.doubleClick
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithContentDescription
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTouchInput
import androidx.compose.ui.layout.boundsInRoot
import androidx.compose.ui.test.pinch
import androidx.compose.ui.test.swipe
import androidx.compose.ui.test.swipeDown
import androidx.compose.ui.test.swipeLeft
import androidx.compose.ui.test.swipeUp
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The reader: a book opened on the page it was left on, its bars, its pages turned from the edges, its card at the end, and the strip of a webtoon. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class ReaderScreenTest {
    @get:Rule val compose = createComposeRule()
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(context)
        Covers.forget()
        PageImages.forget()
        server = LocalServer()
    }

    @After fun stop() {
        server.close()
        PageImages.forget()
    }

    private fun png(): ByteArray {
        val image = java.awt.image.BufferedImage(8, 12, java.awt.image.BufferedImage.TYPE_INT_RGB)
        return java.io.ByteArrayOutputStream().also { javax.imageio.ImageIO.write(image, "png", it) }.toByteArray()
    }

    private fun info(medium: String) =
        """{"id":"s1","workId":"w1","name":"Blacksad","medium":"$medium","readingDirection":"LEFT_TO_RIGHT","entryCount":3,"readEntries":0,"ownedVolumes":3}"""
    private val volumes = """[
        {"id":"e1","type":"VOLUME","number":1,"title":"Un","pageCount":5},
        {"id":"e2","type":"VOLUME","number":2,"title":"Deux","pageCount":5},
        {"id":"e3","type":"VOLUME","number":3,"title":"Trois","pageCount":5}]"""
    private val chapters = """[{"label":"1","title":"Début","startPage":0},{"label":"2","startPage":3}]"""
    private fun pages(count: Int) = (0 until count).joinToString(",", "[", "]") { """{"number":$it,"width":8,"height":12}""" }

    private fun serve(medium: String = "bd", at: Int? = 2, images: Boolean = true, book: String = "e2", total: Int = 5, ending: String = volumes, covers: Boolean = false) {
        server.answer = { exchange ->
            val path = exchange.requestURI.path
            when {
                path == "/series/s1" -> server.send(exchange, 200, info(medium))
                path == "/series/s1/entries" -> server.send(exchange, 200, ending)
                path == "/series/s1/progress" -> server.send(exchange, 200, "[]")
                path == "/entries/$book/pages" -> server.send(exchange, 200, pages(total))
                path == "/entries/$book/chapters" -> server.send(exchange, 200, chapters)
                path == "/entries/$book/progress" && exchange.requestMethod == "GET" ->
                    if (at == null) server.send(exchange, 204) else server.send(exchange, 200, """{"entryId":"$book","page":$at,"pageCount":$total,"finished":false}""")
                path == "/entries/$book/progress" -> server.send(exchange, 200, "{}")
                path.startsWith("/entries/$book/pages/") && images -> {
                    val bytes = png()
                    exchange.responseHeaders.add("Content-Type", "image/png")
                    exchange.sendResponseHeaders(200, bytes.size.toLong())
                    exchange.responseBody.use { it.write(bytes) }
                    exchange.close()
                }
                path.startsWith("/entries/") && path.contains("/cover") && covers -> {
                    val bytes = png()
                    exchange.responseHeaders.add("Content-Type", "image/png")
                    exchange.sendResponseHeaders(200, bytes.size.toLong())
                    exchange.responseBody.use { it.write(bytes) }
                    exchange.close()
                }
                path.startsWith("/entries/") && path.contains("/cover") -> server.send(exchange, 404)
                path == "/series/s1/reading-direction" -> server.send(exchange, 200, "{}")
                else -> server.send(exchange, 404)
            }
        }
    }

    private class Spy { var closed = 0; var opened: ReaderTarget? = null; var series = 0 }

    private fun show(spy: Spy = Spy(), entry: String = "e2", reading: ReadingPrefs = ReadingPrefs(context)) {
        compose.setContent {
            LeafTheme(dark = false) {
                ReaderScreen(
                    Api(FixedWire(server.address)), ReaderTarget("s1", entry), reading,
                    { spy.closed++ }, { spy.opened = it }, { spy.series++ },
                )
            }
        }
    }

    private fun waitFor(text: String) =
        compose.waitUntil(20_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }

    private fun middle() = compose.onRoot().performTouchInput { click(center) }
    private fun side(left: Boolean) = compose.onRoot().performTouchInput { click(Offset(if (left) width * 0.1f else width * 0.9f, height / 2f)) }

    @Test fun a_book_opens_on_its_page_and_the_bars_come_with_a_touch_in_the_middle() {
        serve()
        show()
        compose.waitUntil(20_000) { PageImages.peek("e2", 2, 600) != null }
        middle()
        waitFor("Blacksad")
        compose.onNodeWithText(Words.pageOf(3, 5)).assertIsDisplayed()
        middle()
        compose.waitUntil(10_000) { compose.onAllNodesWithText(Words.READER_START).fetchSemanticsNodes().isEmpty() }
    }

    @Test fun the_edges_turn_the_page_and_the_server_is_told_once_the_reader_rests() {
        serve(at = null)
        show()
        compose.waitUntil(20_000) { PageImages.peek("e2", 0, 600) != null }
        side(left = false)
        compose.waitUntil(20_000) { server.heard.any { it.method == "PATCH" && it.path == "/entries/e2/progress" } }
        side(left = true)
        compose.waitForIdle()
    }

    @Test fun the_dock_jumps_to_the_chapters_the_end_and_the_beginning() {
        serve(at = 1)
        show()
        compose.waitUntil(20_000) { PageImages.peek("e2", 1, 600) != null }
        middle()
        waitFor(Words.READER_END)
        compose.onNodeWithText(Words.READER_NEXT_CHAPTER).performClick()
        compose.onNodeWithText(Words.READER_PREV_CHAPTER).performClick()
        compose.onNodeWithText(Words.READER_END).performClick()
        compose.waitForIdle()
        compose.onNodeWithText(Words.READER_START).performClick()
        compose.waitForIdle()
    }

    @Test fun past_the_last_page_a_card_offers_the_next_volume_and_the_way_back() {
        serve(at = 4)
        val spy = Spy()
        show(spy)
        compose.waitUntil(20_000) { PageImages.peek("e2", 4, 600) != null }
        side(left = false)
        waitFor(Words.readerReadNext(false, 3.0))
        compose.onNodeWithText(Words.readerReadNext(false, 3.0)).performClick()
        assertEquals("e3", spy.opened?.entry)
        compose.onNodeWithText(Words.READER_BACK_SERIES).performClick()
        assertEquals(1, spy.series)
        compose.onNodeWithText(Words.READER_STAY).performClick()
        compose.waitForIdle()
    }

    @Test fun the_card_at_the_end_shows_the_picture_of_the_next_volume_behind_its_header() {
        serve(at = 4, covers = true)
        show()
        compose.waitUntil(20_000) { PageImages.peek("e2", 4, 600) != null }
        side(left = false)
        waitFor(Words.readerReadNext(false, 3.0))
        compose.waitUntil(20_000) { Covers.peek(Covers.ofEntry("e3")) != null }
        compose.waitForIdle()
    }

    @Test fun the_last_volume_says_so_and_only_leads_back() {
        serve(book = "e3", at = 4)
        val spy = Spy()
        show(spy, entry = "e3")
        compose.waitUntil(20_000) { PageImages.peek("e3", 4, 600) != null }
        side(left = false)
        waitFor(Words.READER_LAST_VOLUME)
        compose.onNodeWithText(Words.READER_BACK_SERIES).performClick()
        assertEquals(1, spy.series)
    }

    @Test fun a_page_can_be_zoomed_with_a_double_touch_and_with_two_fingers() {
        serve(at = 0)
        show()
        compose.waitUntil(20_000) { PageImages.peek("e2", 0, 600) != null }
        compose.onRoot().performTouchInput { doubleClick(Offset(width * 0.3f, height * 0.4f)) }
        compose.waitForIdle()
        compose.onRoot().performTouchInput { doubleClick(Offset(width * 0.3f, height * 0.4f)) }
        compose.onRoot().performTouchInput { pinch(Offset(200f, 700f), Offset(240f, 700f), Offset(300f, 800f), Offset(450f, 800f)) }
        compose.waitForIdle()
    }

    @Test fun the_reading_card_and_the_settings_come_from_the_bar_and_the_direction_is_sent_for_the_series() {
        serve()
        val reading = ReadingPrefs(context)
        show(reading = reading)
        compose.waitUntil(20_000) { PageImages.peek("e2", 2, 600) != null }
        middle()
        waitFor(Words.READER_END)
        // the bar: back, the volume's card, the settings
        val bar = compose.onAllNodes(clickWithoutWords)
        bar[1].performClick()
        waitFor(Words.INFO_CHAPTER_LIST)
        compose.onAllNodes(clickWithoutWords)[0].performClick()
        compose.waitForIdle()
        compose.onAllNodes(clickWithoutWords)[2].performClick()
        waitFor(Words.READER_SETTINGS)
        compose.onNodeWithText(Words.DIRECTION_RTL).performClick()
        compose.waitUntil(15_000) { server.heard.any { it.method == "PUT" && it.path == "/series/s1/reading-direction" } }
        compose.onNodeWithText(Words.DIRECTION_VERTICAL).performClick()
        for (fit in PageFit.entries) compose.onNodeWithText(fitWord(fit)).performClick()
        assertEquals(PageFit.Original, reading.fit)
    }

    @Test fun a_book_that_cannot_be_opened_says_so_and_is_asked_again_or_left() {
        server.on("/entries/e2/pages", 500)
        val spy = Spy()
        show(spy)
        waitFor(Words.READER_BOOK_FAILED)
        serve()
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitUntil(20_000) { PageImages.peek("e2", 2, 600) != null }
    }

    @Test fun a_book_that_cannot_be_opened_can_be_left_for_the_series() {
        server.on("/entries/e2/pages", 500)
        val spy = Spy()
        show(spy)
        waitFor(Words.READER_BOOK_FAILED)
        compose.onNodeWithText(Words.READER_BACK_SERIES).performClick()
        assertEquals(1, spy.closed)
    }

    @Test fun a_page_that_does_not_come_says_so_and_is_asked_again() {
        serve(images = false)
        show()
        waitFor(Words.READER_PAGE_FAILED)
        serve()
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitUntil(20_000) { PageImages.peek("e2", 2, 600) != null }
    }

    @Test fun a_webtoon_is_a_strip_with_its_own_card_and_its_own_settings() {
        serve(medium = "webtoon", at = 0, total = 6)
        val reading = ReadingPrefs(context)
        show(reading = reading)
        compose.waitUntil(20_000) { PageImages.peek("e2", 0, 600) != null }
        middle()
        waitFor(Words.readerStripOf(3))
        compose.onNodeWithContentDescription(Words.READER_AUTO_SCROLL).performClick()
        compose.onNodeWithContentDescription(Words.READER_AUTO_SCROLL).performClick()
        compose.onAllNodes(clickWithoutWords)[2].performClick()
        waitFor(Words.READER_SCROLLING)
        compose.onNodeWithText(Words.READER_CTL_UP).performClick()
        assertEquals(StripControls.OnTheWayUp, reading.stripControls)
        compose.onNodeWithText(Words.READER_CTL_CLICK).performClick()
        compose.onNodeWithText(Words.READER_CTL_DISCREET).performClick()
        compose.onRoot().performTouchInput { swipeUp() }
        compose.waitForIdle()
    }

    private fun dressed(backdrop: Backdrop, fit: PageFit) {
        serve(at = 0)
        val reading = ReadingPrefs(context)
        reading.choose(backdrop)
        reading.choose(fit)
        show(reading = reading)
        compose.waitUntil(20_000) { PageImages.peek("e2", 0, 600) != null }
        middle()
        waitFor(Words.pageOf(1, 5))
    }

    @Test fun a_grey_backdrop_and_a_page_at_the_size_of_its_file_are_drawn() = dressed(Backdrop.Grey, PageFit.Original)

    @Test fun a_white_backdrop_and_a_page_at_the_width_of_the_screen_are_drawn() = dressed(Backdrop.White, PageFit.Width)

    @Test fun the_scrubber_is_dragged_to_a_page_and_says_which_one_while_it_moves() {
        serve(at = 0)
        show()
        compose.waitUntil(20_000) { PageImages.peek("e2", 0, 600) != null }
        middle()
        waitFor(Words.pageOf(1, 5))
        // The card slides in: it is measured once it has stopped.
        compose.waitForIdle()
        // The scrubber is the thirty-two dp above the line that counts the pages, and the card's own padding.
        val line = compose.onNodeWithText(Words.pageOf(1, 5), useUnmergedTree = true).fetchSemanticsNode().boundsInRoot
        val y = line.top - 8 * compose.density.density - 16 * compose.density.density
        compose.onRoot().performTouchInput { swipe(Offset(width * 0.1f, y), Offset(width * 0.8f, y), 400) }
        compose.waitForIdle()
        // Let go at four fifths of the line: the fourth of five pages; a touch in the middle of it: the third.
        waitFor(Words.pageOf(4, 5))
        compose.onRoot().performTouchInput { click(Offset(width * 0.5f, y)) }
        waitFor(Words.pageOf(3, 5))
    }

    @Test fun a_strip_follows_the_finger_by_the_gain_chosen_and_its_bars_come_back_on_the_way_up() {
        serve(medium = "webtoon", at = 0, total = 6)
        val reading = ReadingPrefs(context)
        reading.sensitivity(8)
        reading.choose(StripControls.OnTheWayUp)
        show(reading = reading)
        compose.waitUntil(20_000) { PageImages.peek("e2", 0, 600) != null }
        middle()
        waitFor(Words.readerStripOf(3))
        compose.onRoot().performTouchInput { swipeUp() }
        compose.waitUntil(10_000) { compose.onAllNodesWithText(Words.readerStripOf(3)).fetchSemanticsNodes().isEmpty() }
        compose.onRoot().performTouchInput { swipeDown() }
        waitFor(Words.readerStripOf(3))
    }

    @Test fun a_strip_at_rest_brings_its_bars_back_and_is_zoomed_with_two_fingers_and_a_double_touch() {
        serve(medium = "webtoon", at = 0, total = 6)
        val reading = ReadingPrefs(context)
        reading.chooseStrip(PageFit.Original)
        reading.atRest(true)
        reading.choose(StripControls.OnTheWayUp)
        show(reading = reading)
        compose.waitUntil(20_000) { PageImages.peek("e2", 0, 600) != null }
        compose.onRoot().performTouchInput { pinch(Offset(200f, 700f), Offset(240f, 700f), Offset(300f, 800f), Offset(450f, 800f)) }
        compose.waitForIdle()
        compose.onRoot().performTouchInput { swipeLeft() }
        compose.onRoot().performTouchInput { doubleClick(Offset(width * 0.3f, height * 0.4f)) }
        compose.waitForIdle()
        compose.onRoot().performTouchInput { doubleClick(Offset(width * 0.3f, height * 0.4f)) }
        compose.waitForIdle()
        // Left alone for five seconds, the bars come back by themselves.
        compose.mainClock.advanceTimeBy(6000)
        waitFor(Words.readerStripOf(3))
    }
}
