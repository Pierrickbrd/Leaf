package github.pierrickbrd.leaf

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * What the question held open does with the answer: it reads the shell, the seating and the actions as they are when the
 * server answers, not as they were when the question was put (7 December 2026).
 */
@RunWith(RobolectricTestRunner::class)
class AskWhatMovedTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer
    private val moved = CountDownLatch(1)

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() { moved.countDown(); server.close() }

    private fun counters(profiles: Long, progress: Long): String {
        val values = Domain.entries.associateWith { when (it) { Domain.Profiles -> profiles; Domain.Progress -> progress; else -> 0L } }
        val c = values.entries.joinToString(",") { "\"${it.key.word}\":${it.value}" }
        return """{"token":"${Domain.entries.joinToString(".") { values.getValue(it).toString() }}","counters":{$c}}"""
    }

    /** The first answer is where things stand; the second is held until the test lets it go, and then says what moved. */
    private fun serve(whatMoved: String, profilesBody: String = "") {
        var asked = 0
        server.answer = { exchange ->
            when (exchange.requestURI.path) {
                "/changes" -> {
                    if (++asked == 1) server.send(exchange, 200, counters(0, 0))
                    else {
                        moved.await(20, TimeUnit.SECONDS)
                        server.send(exchange, 200, if (whatMoved == "profiles") counters(1, 0) else counters(0, 1))
                    }
                }
                "/profiles" -> server.send(exchange, 200, profilesBody)
                else -> server.send(exchange, 404)
            }
        }
    }

    private val everything =
        """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"}],"active":"boss","kept":true,"choosing":false,"held":false,"code":"everything"}"""

    private fun heldAsked() = compose.waitUntil(20_000) { server.heard.count { it.path == "/changes" } >= 2 }

    @Test fun a_profile_move_is_compared_with_the_seating_of_the_moment_the_server_answers() {
        server.says(200, everything)
        val first = Profiles.list(Api(FixedWire(server.address))).first!!
        serve("profiles", everything)
        server.heard.clear()
        var seating by mutableStateOf(first.copy(code = "none"))
        var seatings = 0
        val actions = HomeActions({}, { seatings++ }, {})
        compose.setContent {
            LeafTheme(dark = false) {
                AskWhatMoved(Api(FixedWire(server.address)), Shell(), seating, null, HomeWatch(), actions)
            }
        }
        heldAsked()
        // The seating moves on while the question is held: what the server then says is what the screen already shows.
        seating = first
        compose.waitForIdle()
        moved.countDown()
        compose.waitUntil(20_000) { server.heard.any { it.path == "/profiles" } }
        compose.waitForIdle()
        assertEquals(0, seatings)
    }

    @Test fun a_page_turned_elsewhere_waits_for_the_book_of_the_shell_that_is_drawn_now() {
        serve("progress")
        val watch = HomeWatch()
        var shell by mutableStateOf(Shell())
        val seating = Seating(emptyList(), "", false, false, false, "none")
        compose.setContent {
            LeafTheme(dark = false) {
                AskWhatMoved(Api(FixedWire(server.address)), shell, seating, null, watch, HomeActions({}, {}, {}))
            }
        }
        heldAsked()
        // Entering a library puts a new shell in the place of this one, and the book is opened in that one.
        shell = Shell().also { it.reader = ReaderTarget("s1", "e1") }
        compose.waitForIdle()
        moved.countDown()
        compose.waitUntil(20_000) { watch.behindTheBook }
        assertTrue(watch.behindTheBook)
        assertFalse(seating.choosing)
    }
}
