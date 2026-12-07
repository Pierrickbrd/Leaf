package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.longClick

import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.getBoundsInRoot
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTouchInput
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The page of a series: what it says of itself, its volumes as a list or a grid, its other tabs, and what a touch on a volume does. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class SeriesScreenTest {
    @get:Rule val compose = createComposeRule()
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(context)
        Covers.forget()
        SeriesCache.forget()
        Changes.said(emptySet())
        server = LocalServer()
    }

    @After fun stop() {
        server.close()
        context.getSharedPreferences("series-view", Context.MODE_PRIVATE).edit().clear().commit()
    }

    private fun info(medium: String = "bd", summary: String = "Un détective, des chats.") = SeriesFixtures.info(medium, summary)
    private fun items(vararg rows: String) = SeriesFixtures.items(*rows)
    private val entries get() = SeriesFixtures.entries
    private val arcs get() = SeriesFixtures.arcs
    private val marks get() = SeriesFixtures.marks
    private val edition get() = SeriesFixtures.edition
    private val other get() = SeriesFixtures.other
    private val orders get() = SeriesFixtures.orders

    private fun serve(medium: String = "bd", summary: String = "Un détective, des chats.", entriesBody: String = entries, ordered: Boolean = true, marksBody: String = marks) {
        server.answer = { exchange ->
            val path = exchange.requestURI.path
            val query = exchange.requestURI.rawQuery.orEmpty()
            val (status, body) = when {
                path == "/series/s1" -> 200 to info(medium, summary)
                path == "/series/s1/entries" -> 200 to entriesBody
                path == "/series/s1/arcs" -> 200 to arcs
                path == "/series/s1/progress" -> 200 to marksBody
                path == "/series" && query.startsWith("work=") -> 200 to items(edition)
                path == "/series" -> 200 to items(edition, other)
                path == "/universes/U/orders" -> if (ordered) 200 to orders else 404 to ""
                path.endsWith("/chapters") -> 200 to """[{"label":"1","title":"Début","startPage":0},{"label":"2","startPage":20}]"""
                path.startsWith("/entries/") -> 204 to ""
                else -> 404 to ""
            }
            server.send(exchange, status, body)
        }
    }

    private class Spy { var back = 0; var opened: String? = null; var reader: ReaderTarget? = null }

    private fun show(spy: Spy = Spy(), profile: String? = "boss") {
        compose.setContent {
            LeafTheme(dark = false) {
                CompositionLocalProvider(LocalOpenReader provides { spy.reader = it }) {
                    SeriesScreen(Api(FixedWire(server.address)), "s1", profile, { spy.back++ }) { spy.opened = it }
                }
            }
        }
    }


    @Test fun a_series_says_what_it_is_and_lists_its_volumes_between_its_sagas() {
        serve()
        val spy = Spy()
        show(spy)
        compose.waitForText("Blacksad")
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText("Dargaud").assertIsDisplayed()
        compose.onNodeWithText("Cycle un").assertIsDisplayed()
        compose.onNodeWithText("Quelque part entre les ombres").performClick()
        assertEquals("e1", spy.reader?.entry)
        compose.onAllNodes(clickWithoutWords)[0].performClick()
        assertEquals(1, spy.back)
    }

    @Test fun the_foot_of_the_page_resumes_where_the_reader_stands() {
        serve()
        val spy = Spy()
        show(spy)
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText(Words.resumeAt(Words.entryLabel(false, 2.0, null), 10)).performClick()
        assertEquals("e2", spy.reader?.entry)
    }

    @Test fun a_saga_folds_and_unfolds_under_a_touch() {
        serve()
        show()
        compose.waitForText("Cycle un")
        compose.onNodeWithText("Cycle un").performClick()
        compose.waitUntil(10_000) { compose.onAllNodesWithText("Arctic-Nation").fetchSemanticsNodes().isEmpty() }
        compose.onNodeWithText("Cycle un").performClick()
        compose.waitForText("Arctic-Nation")
    }

    @Test fun the_volumes_can_be_drawn_as_a_grid_and_the_choice_is_kept_for_this_profile() {
        serve()
        show()
        compose.waitForText("Arctic-Nation")
        val inTheList = compose.onNodeWithText("Arctic-Nation").getBoundsInRoot().left
        // back, more, then the two modes of the list: the grid is the last.
        compose.onAllNodes(clickWithoutWords)[3].performClick()
        compose.waitForIdle()
        // A volume is a tile in a row of three, no longer a line of the list: it stands elsewhere on the screen.
        assertNotEquals(inTheList, compose.onNodeWithText("Arctic-Nation").getBoundsInRoot().left)
        assertTrue(context.getSharedPreferences("series-view", Context.MODE_PRIVATE).getBoolean("grid:boss", false))
        compose.onNodeWithText("Arctic-Nation").assertIsDisplayed()
    }

    @Test fun a_grid_kept_is_the_way_the_next_page_opens() {
        context.getSharedPreferences("series-view", Context.MODE_PRIVATE).edit().putBoolean("grid:boss", true).commit()
        serve()
        show()
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText("Cycle un").assertIsDisplayed()
    }

    @Test fun the_description_and_the_other_editions_are_tabs_of_their_own() {
        serve()
        val spy = Spy()
        show(spy)
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText(Words.SERIES_TAB_DESCRIPTION).performClick()
        compose.waitForText("Un détective, des chats.")
        compose.onNodeWithText("Polar").assertIsDisplayed()
        compose.onNodeWithText(Words.SERIES_TAB_ALSO).performClick()
        compose.waitForText("Blacksad Intégrale")
        compose.onNodeWithText("Blacksad Intégrale").performClick()
        assertEquals("s2", spy.opened)
        compose.onNodeWithText("Chronologique").performClick()
        compose.onNodeWithText("Publication").performClick()
        compose.onAllNodesWithText("Autre série")[0].performClick()
        assertEquals("s3", spy.opened)
    }

    @Test fun a_series_without_a_summary_says_so() {
        serve(summary = "")
        show()
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText(Words.SERIES_TAB_DESCRIPTION).performClick()
        compose.waitForText(Words.SERIES_NO_SUMMARY)
    }

    @Test fun a_volume_held_down_is_marked_read_or_unread_and_the_server_is_told() {
        serve()
        show()
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText("Arctic-Nation").performTouchInput { longClick() }
        compose.waitForText(Words.VOLUME_MARK_UNREAD)
        compose.onNodeWithText(Words.VOLUME_MARK_READ).performClick()
        compose.waitUntil(15_000) { server.heard.any { it.method == "PATCH" && it.path == "/entries/e2/progress" } }
        compose.onNodeWithText("Arctic-Nation").performTouchInput { longClick() }
        compose.waitForText(Words.VOLUME_MARK_UNREAD)
        compose.onNodeWithText(Words.VOLUME_MARK_UNREAD).performClick()
        compose.waitUntil(15_000) { server.heard.any { it.method == "DELETE" && it.path == "/entries/e2/progress" } }
    }

    @Test fun the_card_of_a_volume_says_its_facts_its_reading_and_its_chapters() {
        serve()
        show()
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText("Arctic-Nation").performTouchInput { longClick() }
        compose.waitForText(Words.MENU_INFO)
        compose.onNodeWithText(Words.MENU_INFO).performClick()
        compose.waitForText("Un conflit.")
        compose.waitForText("1 · Début")
        compose.onNodeWithText(Words.INFO_CHAPTER_LIST).assertIsDisplayed()
    }

    @Test fun a_webtoon_counts_its_pieces_and_not_its_pages() {
        serve(medium = "webtoon", entriesBody = """[{"id":"e1","type":"CHAPTER","title":"4ea6773cb7ddb83d","pageCount":12,"sortKey":1},{"id":"e2","type":"CHAPTER","pageCount":0,"sortKey":2}]""")
        show()
        compose.waitForText("Blacksad")
        compose.waitForIdle()
        // A chapter of a strip has no pages to be told.
        assertTrue(compose.onAllNodesWithText("12 pages", substring = true).fetchSemanticsNodes().isEmpty())
    }

    @Test fun a_page_that_cannot_be_read_says_so_and_is_asked_again() {
        server.on("/series/s1", 500)
        show()
        compose.waitForText(Words.SERIES_UNREACHABLE)
        serve()
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitForText("Arctic-Nation")
        assertNotNull(SeriesCache.get(null, "boss", "s1"))
    }

    @Test fun a_series_in_no_reading_order_lists_the_others_of_its_universe() {
        serve(ordered = false)
        val spy = Spy()
        show(spy)
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText(Words.SERIES_TAB_ALSO).performClick()
        compose.waitForText(Words.ALSO_UNIVERSE)
        compose.onAllNodesWithText("Autre série")[0].performClick()
        assertEquals("s3", spy.opened)
    }

    @Test fun a_series_read_to_its_end_offers_to_read_it_again_from_its_first_volume() {
        val all = """[{"entryId":"e1","page":40,"pageCount":40,"finished":true},{"entryId":"e2","page":40,"pageCount":40,"finished":true},{"entryId":"e3","page":48,"pageCount":48,"finished":true}]"""
        serve(marksBody = all)
        val spy = Spy()
        show(spy)
        compose.waitForText(Words.readAgain(Words.entryLabel(false, 1.0, null)))
        compose.onNodeWithText(Words.readAgain(Words.entryLabel(false, 1.0, null))).performClick()
        assertEquals("e1", spy.reader?.entry)
    }
}
