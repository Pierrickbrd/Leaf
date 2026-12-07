package github.pierrickbrd.leaf

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.test.core.app.ApplicationProvider
import org.json.JSONObject
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

/** The reader tells the server a second after a page settles, once more on leaving, and owes what did not land. */
@RunWith(RobolectricTestRunner::class)
class KeepTheProgressTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        PageImages.forget()
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private fun book(held: Int = -1, finishedBefore: Boolean = false): ReaderBook {
        val info = SeriesModel.parseInfo("""{"id":"s1","workId":"w1","name":"Blacksad","medium":"bd","entryCount":1,"readEntries":0,"ownedVolumes":1}""")!!
        val pages = (0 until 5).map { PageInfo(it, 8, 12, false) }
        return ReaderBook(Volume("e1", false, 1.0, null, 5, null), info, emptyList(), pages, emptyList(), 0, held, finishedBefore)
    }

    private fun patches() = server.heard.filter { it.method == "PATCH" }.map { JSONObject(it.body) }

    private fun show(book: ReaderBook, page: () -> Int, there: () -> Boolean = { true }) {
        compose.setContent {
            LeafTheme(dark = false) { if (there()) KeepTheProgress(Api(FixedWire(server.address)), book, ReaderTarget("s1", "e1"), page(), 480) }
        }
    }

    @Test fun a_page_that_settles_is_written_once_after_a_second_of_rest() {
        server.on("PATCH", "/entries/e1/progress", 204)
        var page by mutableIntStateOf(0)
        show(book(), { page })
        page = 1; compose.waitForIdle()
        page = 2; compose.waitForIdle()
        compose.waitUntil(20_000) { patches().isNotEmpty() }
        // The page turned in quick runs is one write: the one it rests on.
        assertEquals(listOf(2), patches().map { it.getInt("page") })
    }

    @Test fun what_is_unsent_when_the_reader_leaves_is_written_then() {
        server.on("PATCH", "/entries/e1/progress", 204)
        var page by mutableIntStateOf(0)
        var open by mutableStateOf(true)
        compose.mainClock.autoAdvance = false
        show(book(), { page }, { open })
        page = 3
        androidx.compose.runtime.snapshots.Snapshot.sendApplyNotifications()
        compose.mainClock.advanceTimeBy(100)
        open = false
        androidx.compose.runtime.snapshots.Snapshot.sendApplyNotifications()
        compose.mainClock.advanceTimeBy(100)
        compose.mainClock.autoAdvance = true
        compose.waitUntil(20_000) { patches().isNotEmpty() }
        assertEquals(3, patches().first().getInt("page"))
    }

    @Test fun a_write_that_was_lost_is_owed_with_its_rewind() {
        // Re-reading a book read to its end: the first write moves backwards and says so, and a write that did not land
        // keeps that debt, or the server ignores every lower page of the re-read after it.
        var first = true
        server.answer = { exchange -> if (exchange.requestMethod == "PATCH" && first) { first = false; server.send(exchange, 500) } else server.send(exchange, 204) }
        var page by mutableIntStateOf(1)
        var open by mutableStateOf(true)
        show(book(held = 4, finishedBefore = true), { page }, { open })
        compose.waitUntil(20_000) { patches().isNotEmpty() }
        assertTrue(patches().first().optBoolean("rewind"))
        // Let the failure be heard by the screen, then leave: the page is written again, still with its rewind.
        // The failure is heard on another thread: give it the moment it takes.
        Thread.sleep(500)
        compose.waitForIdle()
        open = false
        androidx.compose.runtime.snapshots.Snapshot.sendApplyNotifications()
        compose.waitUntil(20_000) { patches().size >= 2 }
        assertTrue(patches()[1].optBoolean("rewind"))
    }
}
