package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.longClick

import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTouchInput
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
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

    private fun info(medium: String = "bd", summary: String = "Un détective, des chats.") =
        """{"id":"s1","workId":"w1","name":"Blacksad","universe":"U","universeId":"U","authors":["Díaz Canales"],"artists":["Guarnido"],"medium":"$medium",
            "status":"ONGOING","publisher":"Dargaud","language":"fr","summary":"$summary","genres":["Polar"],"readingDirection":"LEFT_TO_RIGHT",
            "entryCount":3,"readEntries":1,"ownedVolumes":3}"""

    private val entries = """[
        {"id":"e1","type":"VOLUME","number":1,"title":"Quelque part entre les ombres","pageCount":40,"publishedOn":"2000-11-01"},
        {"id":"e2","type":"VOLUME","number":2,"title":"Arctic-Nation","pageCount":40,"publishedOn":"2003-01-01","isbn":"9782070360024","summary":"Un conflit.","authors":["A"],"artists":["B"],"borrowedCover":true},
        {"id":"e3","type":"VOLUME","number":3,"pageCount":48}]"""
    private val arcs = """[
        {"id":"a1","name":"Cycle un","unit":"VOLUME","from":1,"to":3,"position":0},
        {"id":"a2","name":"Partie deux","unit":"VOLUME","from":2,"to":3,"position":0,"parentId":"a1"}]"""
    private val marks = """[{"entryId":"e1","page":40,"pageCount":40,"finished":true},{"entryId":"e2","page":10,"pageCount":40,"finished":false}]"""
    private fun items(vararg rows: String) = """{"items":[${rows.joinToString(",")}],"total":${rows.size},"page":0,"size":50}"""
    private val edition = """{"id":"s2","workId":"w1","name":"Blacksad Intégrale","entryCount":1,"edition":"deluxe"}"""
    private val other = """{"id":"s3","workId":"w9","name":"Autre série","entryCount":4,"authors":["Moi"]}"""
    private val orders = """[
        {"id":"o1","name":"Chronologique","default":true,"steps":[
            {"workId":"w1","work":"Blacksad","unit":"VOLUME","seriesId":"s1","from":1,"to":3},{"workId":"w9","work":"Autre série","seriesId":"s3"}]},
        {"id":"o2","name":"Publication","steps":[{"workId":"w1","work":"Blacksad","seriesId":"s1"}]}]"""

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

    private fun waitFor(text: String) =
        compose.waitUntil(15_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }

    @Test fun a_series_says_what_it_is_and_lists_its_volumes_between_its_sagas() {
        serve()
        val spy = Spy()
        show(spy)
        waitFor("Blacksad")
        waitFor("Arctic-Nation")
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
        waitFor("Arctic-Nation")
        compose.onNodeWithText(Words.resumeAt(Words.entryLabel(false, 2.0, null), 10)).performClick()
        assertEquals("e2", spy.reader?.entry)
    }

    @Test fun a_saga_folds_and_unfolds_under_a_touch() {
        serve()
        show()
        waitFor("Cycle un")
        compose.onNodeWithText("Cycle un").performClick()
        compose.waitUntil(10_000) { compose.onAllNodesWithText("Arctic-Nation").fetchSemanticsNodes().isEmpty() }
        compose.onNodeWithText("Cycle un").performClick()
        waitFor("Arctic-Nation")
    }

    @Test fun the_volumes_can_be_drawn_as_a_grid_and_the_choice_is_kept_for_this_profile() {
        serve()
        show()
        waitFor("Arctic-Nation")
        // back, more, then the two modes of the list: the grid is the last.
        compose.onAllNodes(clickWithoutWords)[3].performClick()
        compose.waitForIdle()
        assertTrue(context.getSharedPreferences("series-view", Context.MODE_PRIVATE).getBoolean("grid:boss", false))
        compose.onNodeWithText("Arctic-Nation").assertIsDisplayed()
    }

    @Test fun a_grid_kept_is_the_way_the_next_page_opens() {
        context.getSharedPreferences("series-view", Context.MODE_PRIVATE).edit().putBoolean("grid:boss", true).commit()
        serve()
        show()
        waitFor("Arctic-Nation")
        compose.onNodeWithText("Cycle un").assertIsDisplayed()
    }

    @Test fun the_description_and_the_other_editions_are_tabs_of_their_own() {
        serve()
        val spy = Spy()
        show(spy)
        waitFor("Arctic-Nation")
        compose.onNodeWithText(Words.SERIES_TAB_DESCRIPTION).performClick()
        waitFor("Un détective, des chats.")
        compose.onNodeWithText("Polar").assertIsDisplayed()
        compose.onNodeWithText(Words.SERIES_TAB_ALSO).performClick()
        waitFor("Blacksad Intégrale")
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
        waitFor("Arctic-Nation")
        compose.onNodeWithText(Words.SERIES_TAB_DESCRIPTION).performClick()
        waitFor(Words.SERIES_NO_SUMMARY)
    }

    @Test fun a_volume_held_down_is_marked_read_or_unread_and_the_server_is_told() {
        serve()
        show()
        waitFor("Arctic-Nation")
        compose.onNodeWithText("Arctic-Nation").performTouchInput { longClick() }
        waitFor(Words.VOLUME_MARK_UNREAD)
        compose.onNodeWithText(Words.VOLUME_MARK_READ).performClick()
        compose.waitUntil(15_000) { server.heard.any { it.method == "PATCH" && it.path == "/entries/e2/progress" } }
        compose.onNodeWithText("Arctic-Nation").performTouchInput { longClick() }
        waitFor(Words.VOLUME_MARK_UNREAD)
        compose.onNodeWithText(Words.VOLUME_MARK_UNREAD).performClick()
        compose.waitUntil(15_000) { server.heard.any { it.method == "DELETE" && it.path == "/entries/e2/progress" } }
    }

    @Test fun the_card_of_a_volume_says_its_facts_its_reading_and_its_chapters() {
        serve()
        show()
        waitFor("Arctic-Nation")
        compose.onNodeWithText("Arctic-Nation").performTouchInput { longClick() }
        waitFor(Words.MENU_INFO)
        compose.onNodeWithText(Words.MENU_INFO).performClick()
        waitFor("Un conflit.")
        waitFor("1 · Début")
        compose.onNodeWithText(Words.INFO_CHAPTER_LIST).assertIsDisplayed()
    }

    @Test fun a_webtoon_counts_its_pieces_and_not_its_pages() {
        serve(medium = "webtoon", entriesBody = """[{"id":"e1","type":"CHAPTER","title":"4ea6773cb7ddb83d","pageCount":12,"sortKey":1},{"id":"e2","type":"CHAPTER","pageCount":0,"sortKey":2}]""")
        show()
        waitFor("Blacksad")
        compose.waitForIdle()
    }

    @Test fun a_page_that_cannot_be_read_says_so_and_is_asked_again() {
        server.on("/series/s1", 500)
        show()
        waitFor(Words.SERIES_UNREACHABLE)
        serve()
        compose.onNodeWithText(Words.RETRY).performClick()
        waitFor("Arctic-Nation")
        assertNotNull(SeriesCache.get(null, "boss", "s1"))
    }

    @Test fun a_series_in_no_reading_order_lists_the_others_of_its_universe() {
        serve(ordered = false)
        val spy = Spy()
        show(spy)
        waitFor("Arctic-Nation")
        compose.onNodeWithText(Words.SERIES_TAB_ALSO).performClick()
        waitFor(Words.ALSO_UNIVERSE)
        compose.onAllNodesWithText("Autre série")[0].performClick()
        assertEquals("s3", spy.opened)
    }

    @Test fun a_series_read_to_its_end_offers_to_read_it_again_from_its_first_volume() {
        val all = """[{"entryId":"e1","page":40,"pageCount":40,"finished":true},{"entryId":"e2","page":40,"pageCount":40,"finished":true},{"entryId":"e3","page":48,"pageCount":48,"finished":true}]"""
        serve(marksBody = all)
        val spy = Spy()
        show(spy)
        waitFor(Words.readAgain(Words.entryLabel(false, 1.0, null)))
        compose.onNodeWithText(Words.readAgain(Words.entryLabel(false, 1.0, null))).performClick()
        assertEquals("e1", spy.reader?.entry)
    }
}
