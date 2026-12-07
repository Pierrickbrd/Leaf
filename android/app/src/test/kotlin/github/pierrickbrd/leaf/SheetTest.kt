package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.Text
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.getUnclippedBoundsInRoot
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTouchInput
import androidx.compose.ui.test.swipe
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

/** The sheet that comes from the bottom: its handle pulls it down, a short pull brings it back, a long one closes it. And the card of a series. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class SheetTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        Covers.forget()
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private var open by mutableStateOf(true)
    private var closed = 0

    private fun showSheet() {
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) { LeafSheet(open, onClose = { closed++; open = false }) { Text("Contenu de la feuille") } }
            }
        }
    }

    private fun pull(by: Float) {
        val top = compose.onNodeWithText("Contenu de la feuille").getUnclippedBoundsInRoot().top.value
        // The handle sits above the content: twelve of padding and half its own height.
        val x = 240f
        val y = top - 26f
        compose.onRoot().performTouchInput { swipe(Offset(x, y), Offset(x, y + by), 300) }
    }

    @Test fun a_sheet_is_drawn_while_it_is_open() {
        showSheet()
        compose.onNodeWithText("Contenu de la feuille").assertIsDisplayed()
    }

    @Test fun a_short_pull_on_the_handle_brings_the_sheet_back() {
        showSheet()
        compose.waitUntil(10_000) { compose.onAllNodesWithText("Contenu de la feuille").fetchSemanticsNodes().isNotEmpty() }
        pull(30f)
        compose.waitForIdle()
        assertEquals(0, closed)
        compose.onNodeWithText("Contenu de la feuille").assertIsDisplayed()
    }

    @Test fun a_long_pull_on_the_handle_closes_the_sheet() {
        showSheet()
        compose.waitUntil(10_000) { compose.onAllNodesWithText("Contenu de la feuille").fetchSemanticsNodes().isNotEmpty() }
        pull(300f)
        compose.waitUntil(10_000) { closed > 0 }
        assertEquals(1, closed)
    }

    @Test fun the_card_of_a_series_says_its_name_its_facts_and_its_summary() {
        server.answer = { exchange ->
            when (exchange.requestURI.path) {
                "/series/s1" -> server.send(exchange, 200, """{"id":"s1","workId":"w1","name":"Blacksad","universe":"U","authors":["Díaz Canales"],"artists":["Guarnido"],"medium":"bd","status":"ONGOING","publisher":"Dargaud","language":"fr","summary":"Un détective, des chats.","genres":["Polar"],"entryCount":3,"readEntries":1,"ownedVolumes":3}""")
                "/series/s1/entries" -> server.send(exchange, 200, """[{"id":"e1","type":"VOLUME","number":1,"pageCount":40}]""")
                "/series/s1/arcs", "/series/s1/progress" -> server.send(exchange, 200, "[]")
                "/series" -> server.send(exchange, 200, """{"items":[],"total":0,"page":0,"size":50}""")
                else -> server.send(exchange, 404)
            }
        }
        var closedCard = 0
        compose.setContent {
            LeafTheme(dark = false) { Box(Modifier.fillMaxSize()) { SeriesInfo(Api(FixedWire(server.address)), "s1", true) { closedCard++ } } }
        }
        compose.waitUntil(20_000) { compose.onAllNodesWithText("Un détective, des chats.").fetchSemanticsNodes().isNotEmpty() }
        compose.onNodeWithText("Dargaud").assertIsDisplayed()
        compose.onNodeWithText("Polar").assertIsDisplayed()
        compose.onAllNodes(clickWithoutWords)[0].performClick()
        assertEquals(1, closedCard)
    }

    @Test fun the_card_of_a_series_nobody_answers_for_is_said_and_asked_again_by_the_button() {
        server.on("GET", "/series/s1", 500)
        compose.setContent {
            LeafTheme(dark = false) { Box(Modifier.fillMaxSize()) { SeriesInfo(Api(FixedWire(server.address)), "s1", true) {} } }
        }
        compose.waitUntil(20_000) { compose.onAllNodesWithText(Words.SERIES_UNREACHABLE).fetchSemanticsNodes().isNotEmpty() }
        server.on("GET", "/series/s1", 200, """{"id":"s1","workId":"w1","name":"Blacksad","summary":"Un détective, des chats.","entryCount":1,"readEntries":0,"ownedVolumes":1}""")
            .on("GET", "/series/s1/entries", 200, "[]").on("GET", "/series/s1/arcs", 200, "[]").on("GET", "/series/s1/progress", 200, "[]")
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitUntil(20_000) { compose.onAllNodesWithText("Un détective, des chats.").fetchSemanticsNodes().isNotEmpty() }
    }
}
