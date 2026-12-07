package github.pierrickbrd.leaf

import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onLast
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTextInput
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

/** « Recherche »: the words typed at the foot, the series and the files they find, and what is said when they find none. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class SearchScreenTest {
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

    private val found = """{"items":[
        {"kind":"EDITION","id":"s1","label":"Blacksad","seriesId":"s1","seriesName":"Blacksad"},
        {"kind":"ENTRY","id":"e1","label":"Artic Nation","seriesId":"s1","seriesName":"Blacksad","entryKind":"VOLUME","entryNumber":2,"entryPageCount":56},
        {"kind":"CHAPTER","id":"e2","label":"Chapter nine","seriesId":"s1","seriesName":"Blacksad","entryKind":"CHAPTER","entryNumber":9,"entryPageCount":1}],
        "total":3,"fileTotal":2,"page":0,"size":40}"""
    private val guessed = """{"items":[{"kind":"EDITION","id":"s2","label":"Black Butler","approximate":true}],"total":1,"fileTotal":0,"page":0,"size":40}"""
    private val nothing = """{"items":[],"total":0,"fileTotal":0,"page":0,"size":40}"""

    private fun show(state: SearchState = SearchState()): SearchState {
        compose.setContent { LeafTheme(dark = false) { SearchScreen(api(), seating, state, {}) } }
        return state
    }


    private fun type(words: String) = compose.onNode(hasSetTextAction()).performTextInput(words)

    @Test fun before_anything_is_typed_the_page_asks_for_words() {
        show()
        compose.onNodeWithText(Words.SEARCH_ASK).assertIsDisplayed()
        assertTrue(server.heard.isEmpty())
    }

    @Test fun series_and_files_are_found_and_the_tabs_choose_between_them() {
        server.on("/search", 200, found)
        val state = show()
        type("black")
        compose.waitForText(Words.searchTab(Words.SEARCH_PREVIEW, null))
        compose.waitForText("Artic Nation")
        compose.onNodeWithText(Words.KIND_CHAPTER).assertIsDisplayed()
        compose.onNodeWithText(Words.searchTab(Words.SEARCH_SERIES, 1)).performClick()
        assertEquals(SearchTab.Series, state.tab)
        compose.onNodeWithText(Words.searchTab(Words.SEARCH_FILES, 2)).performClick()
        assertEquals(SearchTab.Files, state.tab)
        compose.waitForIdle()
        compose.onNodeWithText("Artic Nation").assertIsDisplayed()
        assertTrue(server.heard.any { it.path == "/search" })
    }

    @Test fun words_that_find_only_a_guess_say_that_nothing_matched_exactly() {
        server.on("/search", 200, guessed)
        show()
        type("blak")
        compose.waitForText(Words.NO_EXACT_RESULT)
        compose.onNodeWithText("Black Butler").assertIsDisplayed()
    }

    @Test fun words_that_find_nothing_are_quoted_back() {
        server.on("/search", 200, nothing)
        show()
        type("zzz")
        compose.waitForText(Words.NOTHING_MATCHES)
        compose.onNodeWithText(Words.nothingMatches("zzz")).assertIsDisplayed()
    }

    @Test fun a_series_tab_with_no_series_and_a_files_tab_with_no_file_say_nothing_matched() {
        server.on("/search", 200, guessed)
        val state = show()
        type("blak")
        compose.waitForText(Words.NO_EXACT_RESULT)
        state.tab = SearchTab.Files
        compose.waitForText(Words.NOTHING_MATCHES)
    }

    @Test fun a_library_nobody_answers_for_is_said_and_asked_again_and_the_cross_wipes_the_field() {
        server.on("/search", 500)
        val state = show()
        type("black")
        compose.waitForText(Words.SEARCH_FAILED)
        server.on("/search", 200, found)
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitForText("Artic Nation")
        compose.onAllNodes(clickWithoutWords).onLast().performClick()
        compose.waitForIdle()
        assertEquals("", state.field.text.toString())
    }

    @Test fun an_answer_that_comes_late_for_a_shorter_word_does_not_replace_the_one_for_the_longer() {
        // « bla » was asked, « black » typed meanwhile: the answer to the first arriving after the second would show the wrong list.
        val held = java.util.concurrent.CountDownLatch(1)
        server.answer = { exchange ->
            val query = exchange.requestURI.rawQuery.orEmpty()
            if (query.startsWith("q=bla&")) { held.await(20, java.util.concurrent.TimeUnit.SECONDS); server.send(exchange, 200, found) }
            else server.send(exchange, 200, guessed)
        }
        show()
        type("bla")
        compose.waitUntil(20_000) { server.heard.any { it.path == "/search" } }
        type("ck")
        compose.waitUntil(20_000) { compose.onAllNodesWithText("Black Butler").fetchSemanticsNodes().isNotEmpty() }
        held.countDown()
        compose.waitForIdle()
        Thread.sleep(300)
        compose.waitForIdle()
        compose.onAllNodesWithText("Blacksad").fetchSemanticsNodes().let { assertTrue(it.isEmpty()) }
    }
}
