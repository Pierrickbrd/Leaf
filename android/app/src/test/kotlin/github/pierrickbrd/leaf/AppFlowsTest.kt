package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.junit4.v2.createEmptyComposeRule
import androidx.compose.ui.test.onAllNodesWithContentDescription
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTextInput
import androidx.test.core.app.ActivityScenario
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
import org.robolectric.annotation.Config

/** What the application does between its places: a series opened from the shelf, a book from the series, a personal library entered and left. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class AppFlowsTest {
    @get:Rule val compose = createEmptyComposeRule()
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private lateinit var server: LocalServer
    private val real = Keys.vault
    private var scenario: ActivityScenario<MainActivity>? = null

    @Before fun start() {
        Keys.vault = SoftVault()
        Strings.use(context)
        Covers.forget()
        SeriesCache.forget()
        PageImages.forget()
        Releases.reset()
        Session.api = null
        Session.inPersonal = false
        server = LocalServer()
        Bond(context).keep(linkTo(server.address), "Liseuse", "k")
    }

    @After fun stop() {
        scenario?.close()
        server.close()
        Keys.vault = real
        Releases.reset()
        Session.api = null
        Session.inPersonal = false
    }

    private fun launch() { scenario = ActivityScenario.launch(MainActivity::class.java) }
    private fun waitFor(text: String) =
        compose.waitUntil(20_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }
    private fun gone(text: String) =
        compose.waitUntil(20_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isEmpty() }
    private fun tabsShown() =
        compose.waitUntil(20_000) { compose.onAllNodesWithContentDescription(Words.TAB_SHELF).fetchSemanticsNodes().isNotEmpty() }
    private fun back() { scenario!!.onActivity { it.onBackPressedDispatcher.onBackPressed() } }

    private val profiles =
        """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"}],"active":"boss","kept":true,"choosing":false,"held":false,"code":"none"}"""
    private fun page(vararg rows: String) = """{"items":[${rows.joinToString(",")}],"total":${rows.size},"page":0,"size":50}"""
    private val blacksad = """{"id":"s1","workId":"w1","name":"Blacksad","entryCount":2,"readEntries":0,"ownedVolumes":2}"""

    private fun png(): ByteArray {
        val image = java.awt.image.BufferedImage(8, 12, java.awt.image.BufferedImage.TYPE_INT_RGB)
        return java.io.ByteArrayOutputStream().also { javax.imageio.ImageIO.write(image, "png", it) }.toByteArray()
    }

    @Test fun a_series_opened_from_the_shelf_opens_its_book_and_the_way_back_leaves_one_step_at_a_time() {
        server.answer = { exchange ->
            val path = exchange.requestURI.path
            when {
                path == "/profiles" -> server.send(exchange, 200, profiles)
                path == "/health" -> server.send(exchange, 200, """{"version":"1.1.0"}""")
                path == "/libraries" -> server.send(exchange, 200, """{"libraries":[]}""")
                path == "/series" -> server.send(exchange, 200, page(blacksad))
                path == "/series/s1" -> server.send(exchange, 200, """{"id":"s1","workId":"w1","name":"Blacksad","medium":"bd","readingDirection":"LEFT_TO_RIGHT","entryCount":2,"readEntries":0,"ownedVolumes":2}""")
                path == "/series/s1/entries" -> server.send(exchange, 200, """[{"id":"e1","type":"VOLUME","number":1,"title":"Ombres","pageCount":3},{"id":"e2","type":"VOLUME","number":2,"title":"Arctic","pageCount":3}]""")
                path == "/series/s1/progress" -> server.send(exchange, 200, "[]")
                path == "/series/s1/arcs" -> server.send(exchange, 200, "[]")
                path == "/entries/e1/pages" -> server.send(exchange, 200, """[{"number":0,"width":8,"height":12},{"number":1,"width":8,"height":12},{"number":2,"width":8,"height":12}]""")
                path == "/entries/e1/chapters" -> server.send(exchange, 200, "[]")
                path == "/entries/e1/progress" && exchange.requestMethod == "GET" -> server.send(exchange, 204)
                path == "/entries/e1/progress" -> server.send(exchange, 200, "{}")
                path.startsWith("/entries/e1/pages/") -> {
                    val bytes = png()
                    exchange.responseHeaders.add("Content-Type", "image/png")
                    exchange.sendResponseHeaders(200, bytes.size.toLong())
                    exchange.responseBody.use { it.write(bytes) }
                    exchange.close()
                }
                else -> server.send(exchange, 404)
            }
        }
        launch()
        tabsShown()
        compose.onNodeWithContentDescription(Words.TAB_SHELF).performClick()
        waitFor("Blacksad")
        compose.onNodeWithText("Blacksad").performClick()
        waitFor("Ombres")
        compose.onNodeWithText("Ombres").performClick()
        // The book is open: its pages are asked for, and the way back shuts it before it leaves the series.
        compose.waitUntil(20_000) { server.heard.any { it.path == "/entries/e1/pages/0" } }
        // The bars first, then the book, then the series: one page of the way back at each press.
        repeat(3) { back(); compose.waitForIdle() }
        gone("Ombres")
    }

    @Test fun a_personal_library_is_entered_with_its_password_and_left_when_the_server_says_it_is_shut() {
        var open = false
        server.answer = { exchange ->
            val path = exchange.requestURI.path
            when {
                path == "/profiles" -> server.send(exchange, 200, profiles)
                path == "/health" -> server.send(exchange, 200, """{"version":"1.1.0"}""")
                path == "/libraries/personal/unlock" -> { open = true; server.send(exchange, 204) }
                path == "/libraries/personal/lock" -> { open = false; server.send(exchange, 204) }
                path == "/libraries" -> server.send(exchange, 200, """{"libraries":[{"id":"personal:boss","kind":"personal","state":"${if (open) "open" else "locked"}","color":"ocre"}]}""")
                path == "/series" -> server.send(exchange, 200, page())
                // The question held open answers that the library is shut: the phone goes back to the common one.
                path == "/changes" -> if (open && exchange.requestURI.rawQuery != null) { open = false; server.send(exchange, 423) } else server.send(exchange, 404)
                else -> server.send(exchange, 404)
            }
        }
        launch()
        tabsShown()
        compose.waitUntil(20_000) { runCatching { compose.onAllNodes(clickWithoutWords)[0].performClick() }.isSuccess }
        waitFor(Words.PERSONAL_TITLE)
        compose.onAllNodes(hasSetTextAction())[0].performTextInput("the password")
        compose.onNodeWithText(Words.PERSONAL_OPEN).performClick()
        compose.waitUntil(20_000) { Session.inPersonal }
        assertTrue(Session.lockIfOpen())
        assertFalse(Session.inPersonal)
        assertFalse(Session.lockIfOpen())
        compose.waitUntil(20_000) { server.heard.any { it.path == "/libraries/personal/lock" } }
    }

    @Test fun a_series_opens_from_the_shelf_once_a_personal_library_has_been_entered() {
        // Entering the library replaces the shell the places are drawn in: the opening of a series kept the old one,
        // pushed the page onto a list nothing drew, and tapping a cover did nothing at all (6 December 2026).
        var open = false
        server.answer = { exchange ->
            val path = exchange.requestURI.path
            when {
                path == "/profiles" -> server.send(exchange, 200, profiles)
                path == "/health" -> server.send(exchange, 200, """{"version":"1.1.0"}""")
                path == "/libraries/personal/unlock" -> { open = true; server.send(exchange, 204) }
                path == "/libraries" -> server.send(exchange, 200, """{"libraries":[{"id":"personal:boss","kind":"personal","state":"${if (open) "open" else "locked"}","color":"ocre"}]}""")
                path == "/series" -> server.send(exchange, 200, if (open) page(blacksad) else page())
                path == "/series/s1" -> server.send(exchange, 200, """{"id":"s1","workId":"w1","name":"Blacksad","medium":"bd","readingDirection":"LEFT_TO_RIGHT","entryCount":1,"readEntries":0,"ownedVolumes":1}""")
                path == "/series/s1/entries" -> server.send(exchange, 200, """[{"id":"e1","type":"VOLUME","number":1,"title":"Ombres","pageCount":3}]""")
                path == "/series/s1/progress" || path == "/series/s1/arcs" -> server.send(exchange, 200, "[]")
                else -> server.send(exchange, 404)
            }
        }
        launch()
        tabsShown()
        compose.waitUntil(20_000) { runCatching { compose.onAllNodes(clickWithoutWords)[0].performClick() }.isSuccess }
        waitFor(Words.PERSONAL_TITLE)
        compose.onAllNodes(hasSetTextAction())[0].performTextInput("the password")
        compose.onNodeWithText(Words.PERSONAL_OPEN).performClick()
        compose.waitUntil(20_000) { Session.inPersonal }
        compose.onNodeWithContentDescription(Words.TAB_SHELF).performClick()
        waitFor("Blacksad")
        compose.onNodeWithText("Blacksad").performClick()
        waitFor("Ombres")
    }
}
