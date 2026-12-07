package github.pierrickbrd.leaf

import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasScrollToIndexAction
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.performScrollToIndex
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

/** « Étagère »: the series as covers, filtered and sorted, and what is said when there are none or nobody answers. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class ShelfScreenTest {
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

    private val two = """{"items":[{"id":"a","name":"Dragon Ball","entryCount":4,"readStatus":"IN_PROGRESS","readEntries":1},""" +
        """{"id":"b","name":"Naruto","entryCount":2}],"total":2,"page":0,"size":60}"""
    private val none = """{"items":[],"total":0,"page":0,"size":60}"""
    private val facets = """{"media":[{"value":"bd","count":11}],"statuses":[{"value":"hiatus","count":3}],"genres":[{"value":"Polar","count":6}]}"""

    private fun show(state: ShelfState = ShelfState(), who: () -> Unit = {}): ShelfState {
        compose.setContent { LeafTheme(dark = false) { ShelfScreen(api(), seating, state, who) } }
        return state
    }


    @Test fun the_series_are_shown_with_their_names_and_the_read_filter_asks_again() {
        server.on("/series", 200, two)
        val state = show()
        compose.waitForText("Dragon Ball")
        compose.onNodeWithText("Naruto").assertIsDisplayed()
        compose.onNodeWithText(Words.READ_IN_PROGRESS).performClick()
        compose.waitUntil(10_000) { server.heard.any { it.path == "/series" && state.read == ReadFilter.InProgress } }
        assertEquals(ReadFilter.InProgress, state.read)
    }

    @Test fun a_shelf_with_no_series_says_so_and_asks_again_when_refreshed() {
        server.on("/series", 200, none)
        show()
        compose.waitForText(Words.SHELF_EMPTY)
        val before = server.heard.size
        compose.onNodeWithText(Words.REFRESH).performClick()
        compose.waitUntil(10_000) { server.heard.size > before }
    }

    @Test fun a_library_nobody_answers_for_is_said_and_asked_again_by_the_button() {
        server.on("/series", 500)
        show()
        compose.waitForText(Words.SHELF_UNREACHABLE)
        server.on("/series", 200, two)
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitForText("Dragon Ball")
    }

    @Test fun filters_that_match_nothing_are_said_and_cleared_by_the_button() {
        server.on("/series", 200, none)
        val state = ShelfState().also { it.read = ReadFilter.Done }
        show(state)
        compose.waitForText(Words.NO_SERIES_MATCHES)
        compose.onNodeWithText(Words.CLEAR_FILTERS).performClick()
        compose.waitUntil(10_000) { state.read == ReadFilter.All }
    }

    @Test fun the_sorting_is_chosen_in_a_sheet() {
        server.on("/series", 200, two)
        val state = show()
        compose.waitForText("Dragon Ball")
        compose.onAllNodes(clickWithoutWords)[0].performClick()
        compose.waitForText(Words.SORT_SHELF)
        compose.onNodeWithText(Words.SORT_ADDED).performClick()
        compose.waitUntil(10_000) { state.sorting == Sorting.Added }
    }

    @Test fun the_filters_are_chosen_in_a_sheet_and_the_count_of_what_is_left_is_asked() {
        server.on("/series", 200, two).on("/filters", 200, facets)
        val state = show()
        compose.waitForText("Dragon Ball")
        compose.onAllNodes(clickWithoutWords)[1].performClick()
        compose.waitForText(Words.FILTER)
        compose.waitForText(Words.facetChip(ShelfModel.facetWord(Axis.entries.first { it.open }, "bd"), 11))
        compose.onNodeWithText(Words.facetChip(ShelfModel.facetWord(Axis.entries.first { it.open }, "bd"), 11)).performClick()
        // The list is asked again with the choice made, to say how many series are left.
        compose.waitUntil(10_000) { server.heard.count { it.path == "/series" } >= 2 }
        compose.onNodeWithText(Words.CLEAR).performClick()
        compose.onNodeWithText(Words.showSeries(2)).performClick()
        compose.waitForIdle()
        assertTrue(!state.narrowing.active)
    }

    @Test fun a_series_that_an_action_names_is_asked_for_alone_and_patched_where_it_stands() {
        server.on("/series", 200, two).on("/series/a", 200, """{"id":"a","name":"Dragon Ball Z","entryCount":4}""")
        val state = show()
        compose.waitForText("Dragon Ball")
        Changes.touched("a")
        compose.waitForText("Dragon Ball Z")
        assertEquals(2, state.cards?.size)
    }

    @Test fun a_series_that_leaves_the_filter_when_it_changes_is_taken_off_the_shelf() {
        server.on("/series", 200, two).on("/series/a", 200, """{"id":"a","name":"Dragon Ball","entryCount":4,"readStatus":"READ","readEntries":4}""")
        val state = show(ShelfState().also { it.read = ReadFilter.InProgress })
        compose.waitForText("Dragon Ball")
        Changes.touched("a")
        compose.waitUntil(10_000) { state.cards?.none { it.id == "a" } == true }
    }

    @Test fun more_series_are_asked_for_when_the_end_of_those_loaded_comes_near() {
        // A full page, as the server gives one: the next is asked for by the number of pages already held.
        val first = (1..ShelfModel.PAGE).joinToString(",") { """{"id":"s$it","name":"Series $it","entryCount":1}""" }
        val rest = """{"items":[{"id":"last","name":"The last one","entryCount":1}],"total":${ShelfModel.PAGE + 1},"page":1,"size":60}"""
        server.answer = { exchange ->
            val later = exchange.requestURI.query.orEmpty().contains("page=1")
            server.send(exchange, 200, if (later) rest else """{"items":[$first],"total":${ShelfModel.PAGE + 1},"page":0,"size":60}""")
        }
        val state = show()
        compose.waitForText("Series 1")
        compose.onNode(hasScrollToIndexAction()).performScrollToIndex(ShelfModel.PAGE - 1)
        compose.waitUntil(15_000) { state.cards?.size == ShelfModel.PAGE + 1 }
    }

    @Test fun a_page_asked_for_after_a_card_left_the_shelf_does_not_add_the_cards_twice() {
        // A card taken off leaves 59 held: the next page asked for was then page 0, whose cards are mostly held
        // already, and two cards of one id in a grid keyed by id is a crash (7 December 2026).
        val first = (1..ShelfModel.PAGE).joinToString(",") { """{"id":"s$it","name":"Series $it","entryCount":1}""" }
        server.answer = { exchange ->
            if (exchange.requestURI.path == "/series/s1") server.send(exchange, 200, """{"id":"s1","name":"Series 1","entryCount":1,"readStatus":"READ","readEntries":1}""")
            else server.send(exchange, 200, """{"items":[$first],"total":${ShelfModel.PAGE + 1},"page":0,"size":60}""")
        }
        val state = show(ShelfState().also { it.read = ReadFilter.InProgress })
        compose.waitForText("Series 2")
        Changes.touched("s1")
        compose.waitUntil(10_000) { state.cards?.size == ShelfModel.PAGE - 1 }
        compose.onNode(hasScrollToIndexAction()).performScrollToIndex(ShelfModel.PAGE - 2)
        compose.waitUntil(15_000) { server.heard.count { it.path == "/series" } >= 2 }
        compose.waitForIdle()
        val ids = state.cards!!.map { it.id }
        assertEquals(ids.size, ids.toSet().size)
    }
}
