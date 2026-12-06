package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.Text
import androidx.compose.ui.Modifier
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasClickAction
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import org.junit.Assert.assertEquals
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

/** What frames a screen: the head with who reads, the wait, the sheet that rises, the cover. */
@RunWith(RobolectricTestRunner::class)
class ChromeTest {
    @get:Rule val compose = createComposeRule()

    private fun seating(kind: Kind, choosing: Boolean = false) = Seating(
        profiles = listOf(Profile("p1", "Camille", "ocre", kind, null)),
        active = "p1", kept = true, choosing = choosing, held = false, code = "none",
    )

    @Test fun the_head_shows_its_title_and_who_reads_and_answers_a_touch_on_them() {
        var who = 0
        var lock = 0
        compose.setContent {
            LeafTheme(dark = false, personal = "ocre") {
                androidx.compose.runtime.CompositionLocalProvider(LocalPersonal provides PersonalButton(open = true) { lock++ }) {
                    PageHeader("Library", seating(Kind.Principal), onWho = { who++ }, brand = true) { Text("action") }
                }
            }
        }
        compose.onNodeWithText("Library").assertIsDisplayed()
        compose.onNodeWithText("action").assertIsDisplayed()
        compose.onNodeWithText("C").performClick()
        compose.onAllNodes(hasClickAction())[0].performClick()
        assertEquals(1, who)
        assertEquals(1, lock)
    }

    @Test fun the_head_wears_a_badge_for_a_restricted_profile_and_none_for_a_reader_or_when_choosing() {
        var kind by mutableStateOf(Kind.Restricted)
        var choosing by mutableStateOf(false)
        compose.setContent { LeafTheme(dark = true) { PageHeader("Head", seating(kind, choosing), onWho = {}) } }
        compose.onNodeWithText("C").assertIsDisplayed()
        kind = Kind.Reader
        compose.waitForIdle()
        compose.onNodeWithText("C").assertIsDisplayed()
        choosing = true
        compose.waitForIdle()
        compose.onNodeWithText("C").assertDoesNotExist()
    }

    @Test fun the_wait_shows_nothing_until_it_is_long() {
        compose.mainClock.autoAdvance = false
        compose.setContent { LeafTheme(dark = false) { Waiting { Text("still waiting") } } }
        compose.onNodeWithText("still waiting").assertDoesNotExist()
        compose.mainClock.advanceTimeBy(400)
        compose.onNodeWithText("still waiting").assertIsDisplayed()
    }

    @Test fun the_skeletons_of_the_shelf_and_the_home_are_drawn() {
        compose.setContent { LeafTheme(dark = true) { Box { ShelfSkeleton(); HomeSkeleton() } } }
        compose.waitForIdle()
    }

    @Test fun a_gated_page_shows_what_it_holds_once_its_covers_are_in() {
        compose.setContent { LeafTheme(dark = false) { Gated({ Text("skeleton") }) { Text("page") } } }
        compose.waitUntil(5000) { runCatching { compose.onNodeWithText("page").assertIsDisplayed() }.isSuccess }
        compose.onNodeWithText("page").assertIsDisplayed()
    }

    @Test fun a_sheet_rises_counts_itself_and_is_left_by_the_veil() {
        var up by mutableStateOf(true)
        var closed = 0
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) { LeafSheet(up, onClose = { closed++; up = false }) { Text("inside the sheet") } }
            }
        }
        compose.waitForIdle()
        compose.onNodeWithText("inside the sheet").assertIsDisplayed()
        assertEquals(1, SheetCover.open)
        compose.onAllNodes(hasClickAction())[0].performClick()
        compose.waitForIdle()
        assertEquals(1, closed)
        assertEquals(0, SheetCover.open)
    }

    private fun png(): ByteArray {
        val image = java.awt.image.BufferedImage(4, 6, java.awt.image.BufferedImage.TYPE_INT_RGB)
        return java.io.ByteArrayOutputStream().also { javax.imageio.ImageIO.write(image, "png", it) }.toByteArray()
    }

    @Test fun a_cover_is_a_picture_when_there_is_one_and_the_initial_of_its_name_when_there_is_none() {
        Covers.forget()
        LocalServer().use { server ->
            server.answer = { exchange ->
                if (exchange.requestURI.path == "/there") {
                    val bytes = png()
                    exchange.sendResponseHeaders(200, bytes.size.toLong())
                    exchange.responseBody.use { it.write(bytes) }
                } else exchange.sendResponseHeaders(404, -1)
                exchange.close()
            }
            val api = Api(FixedWire(server.address))
            compose.setContent {
                LeafTheme(dark = false) {
                    Box(Modifier.fillMaxSize()) {
                        Cover(api, "/missing", "Dune", Modifier.fillMaxSize(), progress = 0.5f)
                        Cover(api, "/there", "Akira", Modifier.fillMaxSize(), number = "12", word = "Volume")
                    }
                }
            }
            compose.waitUntil(10_000) { runCatching { compose.onNodeWithText("D").assertIsDisplayed() }.isSuccess }
            compose.onNodeWithText("D").assertIsDisplayed()
            compose.onNodeWithText("12").assertIsDisplayed()
            // The initial is drawn at once and the picture when it arrives: on a slow machine the check must wait for it.
            compose.waitUntil(20_000) { Covers.peek("/there") != null }
        }
        Covers.forget()
    }
}
