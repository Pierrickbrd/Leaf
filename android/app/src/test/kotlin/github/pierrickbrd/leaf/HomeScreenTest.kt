package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.test.ExperimentalTestApi
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.longClick
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTouchInput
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

/** The home and the bar under it: what to take up again, what follows, and what is said when there is nothing. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class HomeScreenTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        Covers.forget()
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private val boss = Profile("boss", "Pierrick", "ocre", Kind.Principal, null)
    private val seating = Seating(listOf(boss), "boss", false, false, false, "none")
    private fun api() = Api(FixedWire(server.address))

    private fun row(series: String, id: String, reason: String, page: Int?, extra: String = "") = """
        {"seriesId":"s-$series","seriesName":"$series",$extra"reason":"$reason",
         "entry":{"id":"$id","type":"VOLUME","number":2,"title":"Artic Nation","pageCount":56},
         "progress":${if (page == null) "null" else """{"entryId":"$id","page":$page,"pageCount":56,"finished":false,"updatedAt":1}"""}}
    """

    // Added this minute: a series that arrived in the last thirty days is the only kind the reading keeps under it.
    private val addedOne get() = """{"items":[{"id":"s-new","name":"Dragon Ball","entryCount":42,"ownedVolumes":42,"addedAt":${System.currentTimeMillis()}}],"total":1,"page":0,"size":12}"""
    private val addedNone = """{"items":[],"total":0,"page":0,"size":12}"""

    private fun answers(next: String, added: String) {
        server.answer = { exchange ->
            when (exchange.requestURI.path) {
                "/next" -> server.send(exchange, if (next.isEmpty()) 500 else 200, next)
                "/series" -> server.send(exchange, 200, added)
                else -> server.send(exchange, 404)
            }
        }
    }

    private class Spy {
        var reader: ReaderTarget? = null; var series: String? = null; var menu: String? = null; var shelf = 0
    }

    private fun show(spy: Spy = Spy()) {
        compose.setContent {
            var home by remember { mutableStateOf<Home>(Home.Loading) }
            LeafTheme(dark = false) {
                CompositionLocalProvider(
                    LocalOpenReader provides { spy.reader = it },
                    LocalOpenSeries provides { spy.series = it },
                    LocalMenuSeries provides { spy.menu = it },
                ) {
                    HomeScreen(api(), seating, home, { home = it }, { spy.shelf++ }, {})
                }
            }
        }
    }


    @Test fun a_reading_is_resumed_and_what_follows_is_listed_under_it() {
        answers("[${row("Blacksad", "e1", "IN_PROGRESS", 34)},${row("Tour", "e2", "IN_PROGRESS", 10, "\"seriesMedium\":\"webtoon\",")},${row("Akira", "e3", "NEXT", null)}]", addedOne)
        val spy = Spy()
        show(spy)
        compose.waitForText(Words.RESUME_READING)
        compose.onNodeWithText(Words.RESUME).performClick()
        assertEquals("e1", spy.reader?.entry)
        compose.onNodeWithText(Words.IN_PROGRESS).assertIsDisplayed()
        compose.onNodeWithText(Words.UP_NEXT).assertIsDisplayed()
        compose.onNodeWithText(Words.RECENTLY_ADDED).assertIsDisplayed()
        compose.onNodeWithText("Dragon Ball").performClick()
        assertEquals("s-new", spy.series)
        compose.onNodeWithText("Dragon Ball").performTouchInput { longClick() }
        assertEquals("s-new", spy.menu)
        compose.onAllNodesWithText("Akira")[0].performClick()
        assertEquals("e3", spy.reader?.entry)
    }

    @Test fun nothing_started_offers_the_newest_series_and_the_way_to_the_shelf() {
        answers("[]", addedOne)
        val spy = Spy()
        show(spy)
        compose.waitForText(Words.NOTHING_STARTED)
        compose.onNodeWithText(Words.BROWSE_SHELF).performClick()
        assertEquals(1, spy.shelf)
        compose.onNodeWithText("Dragon Ball").assertIsDisplayed()
    }

    @Test fun a_library_with_nothing_in_it_says_so_and_asks_again_when_refreshed() {
        answers("[]", addedNone)
        show()
        compose.waitForText(Words.SHELF_EMPTY)
        val before = server.heard.size
        compose.onNodeWithText(Words.REFRESH).performClick()
        compose.waitUntil(10_000) { server.heard.size > before }
    }

    @Test fun a_library_nobody_answers_for_is_said_and_asked_again_by_the_button() {
        answers("", addedNone)
        show()
        compose.waitForText(Words.LIBRARY_UNREACHABLE)
        answers("[]", addedOne)
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitForText(Words.NOTHING_STARTED)
    }

    @Test fun a_series_an_action_names_is_asked_for_alone_and_swapped_into_the_lists() {
        answers("[${row("Blacksad", "e1", "IN_PROGRESS", 34)}]", addedOne)
        show()
        compose.waitForText(Words.RESUME_READING)
        Changes.touched("s-Blacksad")
        compose.waitUntil(15_000) { server.heard.any { it.path == "/series/s-Blacksad" } }
        assertTrue(server.heard.count { it.path == "/series/s-Blacksad" } >= 1)
    }

    @OptIn(ExperimentalTestApi::class)
    @Test fun the_bar_has_four_places_and_says_which_one_was_touched() {
        var current by mutableStateOf(Tab.Home)
        compose.setContent {
            LeafTheme(dark = false) { Box(Modifier.fillMaxSize()) { BottomTabs(current) { current = it } } }
        }
        for (tab in Tab.entries) {
            compose.onNodeWithContentDescription(tab.label).performClick()
            compose.waitForIdle()
            assertEquals(tab, current)
        }
    }
}
