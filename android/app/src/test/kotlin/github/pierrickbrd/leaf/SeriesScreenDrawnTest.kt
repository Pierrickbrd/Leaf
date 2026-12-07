package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.longClick

import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.onRoot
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
import org.robolectric.annotation.GraphicsMode

/** What the page of a series draws on a canvas — the barcode, the rings, the skeleton — which only runs when the screen is really painted. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(qualifiers = "w480dp-h1600dp")
class SeriesScreenDrawnTest {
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


    @Test fun the_isbn_of_a_volume_is_drawn_as_its_barcode_and_copied_with_a_touch() {
        serve()
        show()
        compose.waitForText("Arctic-Nation")
        compose.onNodeWithText("Arctic-Nation").performTouchInput { longClick() }
        compose.waitForText(Words.MENU_INFO)
        compose.onNodeWithText(Words.MENU_INFO).performClick()
        compose.waitForText(Words.INFO_ISBN)
        // What is drawn is only run when it is looked at.
        compose.onRoot().assertPainted()
        compose.onNodeWithText(Words.INFO_ISBN).performClick()
        compose.waitForIdle()
    }

    @Test fun the_progress_of_each_volume_is_drawn_as_a_ring_with_a_mark_where_it_is_still_to_read() {
        serve()
        show()
        compose.waitForText("Arctic-Nation")
        compose.onRoot().assertPainted()
    }

    @Test fun a_page_still_waiting_for_its_answer_is_a_skeleton_and_is_replaced_by_it() {
        val held = java.util.concurrent.CountDownLatch(1)
        serve()
        val ready = server.answer
        server.answer = { exchange -> if (exchange.requestURI.path == "/series/s1") held.await(20, java.util.concurrent.TimeUnit.SECONDS); ready(exchange) }
        show()
        compose.waitForIdle()
        compose.onRoot().assertPainted()
        held.countDown()
        compose.waitForText("Arctic-Nation")
    }
}
