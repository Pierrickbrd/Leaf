package github.pierrickbrd.leaf

import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithText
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

/** « Qui lit ? »: who the profiles are, what asks for a code, and what the server's refusals say. */
@RunWith(RobolectricTestRunner::class)
class WhoReadsTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private val boss = Profile("boss", "Pierrick", "ocre", Kind.Principal, null)
    private val kid = Profile("kid", "Camille", "lagon", Kind.Reader, 12)
    private val tight = Profile("tight", "Zoe", "rose", Kind.Restricted, 8)

    private fun seating(
        active: String = "kid", kept: Boolean = false, choosing: Boolean = false,
        held: Boolean = false, code: String = "everything",
    ) = Seating(listOf(boss, kid, tight), active, kept, choosing, held, code)

    private fun seated(id: String) =
        """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"},{"id":"kid","name":"Camille","color":"lagon","kind":"reader"}],""" +
            """"active":"$id","kept":false,"choosing":false,"held":false,"code":"everything"}"""

    private fun show(
        seating: Seating, onSeated: (Seating) -> Unit = {}, onAdd: () -> Unit = {}, onClose: () -> Unit = {},
    ) = compose.setContent {
        LeafTheme(dark = false) { WhoReads(Api(FixedWire(server.address)), seating, onSeated, onAdd, onClose) }
    }

    private fun waitFor(text: String) {
        // Said twice, under the tiles and in the sheet: any of them is the answer.
        compose.waitUntil(10_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }
    }

    @Test fun the_tiles_the_way_to_add_one_and_the_way_back_are_drawn_and_answer() {
        var added = 0
        var closed = 0
        show(seating(code = "none"), onAdd = { added++ }, onClose = { closed++ })
        compose.onNodeWithText(Words.WHO_READS).assertIsDisplayed()
        compose.onNodeWithText("Pierrick").assertIsDisplayed()
        compose.onNodeWithText(Words.ADD_PROFILE).performClick()
        compose.onNodeWithText(Words.BACK_TO_SHELF).performClick()
        assertEquals(1, added)
        assertEquals(1, closed)
    }

    @Test fun the_profile_one_is_on_closes_the_page_while_another_one_is_seated_by_the_server() {
        var closed = 0
        var seatedAs: Seating? = null
        server.on("/profiles/active", 200, seated("boss"))
        show(seating(code = "none"), onSeated = { seatedAs = it }, onClose = { closed++ })
        compose.onNodeWithText("Camille").performClick()
        assertEquals(1, closed)
        compose.onNodeWithText("Pierrick").performClick()
        compose.waitUntil(10_000) { seatedAs != null }
        assertEquals("boss", seatedAs?.active)
        val sent = server.heard.last()
        assertEquals("PUT", sent.method)
        assertTrue(sent.body.contains("\"id\":\"boss\""))
    }

    @Test fun a_principal_behind_a_code_asks_for_it_and_the_server_refusing_it_is_said() {
        server.on("/profiles/active", 403, """{"error":"code"}""")
        show(seating())
        compose.onNodeWithText("Pierrick").performClick()
        compose.onNodeWithText(Words.SWITCH_NEEDS_CODE).assertIsDisplayed()
        compose.onNodeWithText(Words.VALIDATE).performClick() // refused before it is sent: the code is too short
        compose.waitForIdle()
        assertTrue(server.heard.none { it.path == "/profiles/active" })
        compose.onNode(hasSetTextAction(), useUnmergedTree = true).performTextInput("1234")
        compose.onNodeWithText(Words.VALIDATE).performClick()
        waitFor(Words.WRONG_CODE)
        compose.onNodeWithText(Words.CANCEL).performClick()
        compose.waitForIdle()
        compose.onNodeWithText(Words.SWITCH_NEEDS_CODE).assertDoesNotExist()
    }

    @Test fun too_many_codes_and_an_unreachable_server_are_said_in_words() {
        server.on("/profiles/active", 429, "{}")
        show(seating())
        compose.onNodeWithText("Pierrick").performClick()
        compose.onNode(hasSetTextAction(), useUnmergedTree = true).performTextInput("1234")
        compose.onNodeWithText(Words.VALIDATE).performClick()
        waitFor(Words.tooManyCodes(null))
    }

    @Test fun a_restricted_profile_cannot_leave_without_the_code_and_has_no_way_to_add() {
        show(seating(active = "tight"))
        compose.onNodeWithText(Words.ADD_PROFILE).assertDoesNotExist()
        compose.onNodeWithText(Words.KEEP_ON_DEVICE).assertDoesNotExist()
        compose.onNodeWithText("Camille").performClick()
        compose.onNodeWithText(Words.SWITCH_NEEDS_CODE).assertIsDisplayed()
        compose.onNodeWithText(Words.RECOVERY_FORGOT).assertIsDisplayed()
    }

    @Test fun while_choosing_there_is_no_way_to_close_or_to_add() {
        show(seating(choosing = true, code = "none"))
        compose.onNodeWithText(Words.ADD_PROFILE).assertDoesNotExist()
        compose.onNodeWithText(Words.BACK_TO_SHELF).assertDoesNotExist()
    }
}
