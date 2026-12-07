package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.ui.Modifier
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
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

/** What can be done to a series without opening it: marked read or unread, its sense of reading, its information. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class SeriesMenuTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private class Spy {
        var closed = 0; var info = 0; var direction = 0; var marked: Boolean? = null
    }

    private fun info(medium: String = "bd") =
        """{"id":"s1","workId":"w1","name":"Blacksad","medium":"$medium","entryCount":6,"readEntries":2,"ownedVolumes":6,"readingDirectionChosen":"RIGHT_TO_LEFT"}"""

    private fun show(spy: Spy, open: Boolean = true) {
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) {
                    SeriesMenu(
                        Api(FixedWire(server.address)), "s1", open,
                        onClose = { spy.closed++ }, onInfo = { spy.info++ },
                        shown = { spy.marked = it }, onDirection = { spy.direction++ },
                    )
                }
            }
        }
    }


    @Test fun a_series_is_marked_read_with_one_touch_and_the_lists_are_told() {
        server.on("GET", "/series/s1", 200, info()).on("PATCH", "/series/s1/progress", 204)
        val spy = Spy()
        show(spy)
        compose.waitForText("Blacksad")
        compose.onNodeWithText(Words.SERIES_MARK_READ).performClick()
        compose.waitUntil(10_000) { server.heard.any { it.method == "PATCH" } }
        assertEquals(true, spy.marked)
        assertEquals(1, spy.closed)
        assertTrue(server.heard.any { it.method == "PATCH" && it.body.contains("\"finished\":true") })
    }

    @Test fun a_series_is_marked_unread_by_deleting_its_progress() {
        server.on("GET", "/series/s1", 200, info()).on("DELETE", "/series/s1/progress", 204)
        val spy = Spy()
        show(spy)
        compose.waitForText("Blacksad")
        compose.onNodeWithText(Words.SERIES_MARK_UNREAD).performClick()
        compose.waitUntil(10_000) { server.heard.any { it.method == "DELETE" } }
        assertEquals(false, spy.marked)
    }

    @Test fun the_information_of_a_series_closes_the_menu_and_opens_its_page() {
        server.on("GET", "/series/s1", 200, info())
        val spy = Spy()
        show(spy)
        compose.waitForText("Blacksad")
        compose.onNodeWithText(Words.MENU_INFO).performClick()
        assertEquals(1, spy.info)
        assertEquals(1, spy.closed)
    }

    @Test fun the_sense_of_reading_is_chosen_from_a_second_list() {
        server.on("GET", "/series/s1", 200, info()).on("PUT", "/series/s1/reading-direction", 204)
        val spy = Spy()
        show(spy)
        compose.waitForText("Blacksad")
        compose.onNodeWithText(Words.seriesDirection(Words.directionWord("RIGHT_TO_LEFT"))).performClick()
        compose.waitForText(Words.FACT_DIRECTION)
        compose.onNodeWithText(Words.directionWord("VERTICAL")).assertIsDisplayed()
        compose.onNodeWithText(Words.directionWord("VERTICAL")).performClick()
        compose.waitUntil(10_000) { spy.direction == 1 && server.heard.any { it.method == "PUT" } }
        assertTrue(server.heard.any { it.method == "PUT" && it.body.contains("VERTICAL") })
    }

    @Test fun a_webtoon_has_no_sense_of_reading_to_choose() {
        server.on("GET", "/series/s1", 200, info("webtoon"))
        show(Spy())
        compose.waitForText("Blacksad")
        compose.onNodeWithText(Words.seriesDirection(Words.directionWord("RIGHT_TO_LEFT"))).assertDoesNotExist()
    }

    @Test fun a_menu_that_is_not_open_asks_nothing() {
        show(Spy(), open = false)
        compose.waitForIdle()
        assertTrue(server.heard.isEmpty())
    }

    @Test fun a_series_nobody_answers_for_is_said_and_asked_again_by_the_button() {
        // The sheet stayed empty, with no word and no way to ask again (7 December 2026).
        server.on("GET", "/series/s1", 500)
        show(Spy())
        compose.waitForText(Words.SERIES_UNREACHABLE)
        server.on("GET", "/series/s1", 200, info())
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitForText("Blacksad")
    }
}
