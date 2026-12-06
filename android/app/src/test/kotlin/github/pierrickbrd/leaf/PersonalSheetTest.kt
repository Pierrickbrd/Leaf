package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.ui.Modifier
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performTextClearance
import androidx.compose.ui.test.performTextInput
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

/** The sheet of the personal library: made, opened, left, recovered. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class PersonalSheetTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private class Spy {
        var entered: Library? = null; var left = 0; var closed = 0
    }

    private fun api() = Api(FixedWire(server.address))

    private fun library(state: LibraryState) = Library("personal:boss", true, state, null)

    private fun show(state: LibraryState, active: Boolean = false, spy: Spy = Spy(), auto: String? = null) {
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) {
                    Column {
                        PersonalSheet(
                            api(), library(state), active, listOf(Profile("boss", "Pierrick", "ocre", Kind.Principal, null)),
                            onEnter = { spy.entered = it }, onLeave = { spy.left++ }, onClose = { spy.closed++ }, autoPassword = auto,
                        )
                    }
                }
            }
        }
    }

    private fun waitFor(text: String) =
        compose.waitUntil(15_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }

    private fun type(index: Int, text: String) = compose.onAllNodes(hasSetTextAction())[index].performTextInput(text)

    @Test fun a_locked_library_is_opened_with_its_password() {
        server.on("POST", "/libraries/personal/unlock", 204)
        val spy = Spy()
        show(LibraryState.Locked, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_TITLE).assertIsDisplayed()
        type(0, "the password")
        compose.onNodeWithText(Words.PERSONAL_OPEN).performClick()
        compose.waitUntil(10_000) { spy.entered != null }
        assertTrue(server.heard.single().body.contains("the password"))
    }

    private fun unlockRefused(status: Int, words: String) {
        server.on("POST", "/libraries/personal/unlock", status)
        show(LibraryState.Locked)
        type(0, "the password")
        compose.onNodeWithText(Words.PERSONAL_OPEN).performClick()
        waitFor(words)
    }

    @Test fun a_wrong_password_is_said() = unlockRefused(401, Words.PERSONAL_WRONG_PASSWORD)

    @Test fun too_many_tries_are_said() = unlockRefused(429, Words.tooManyCodes(null))

    @Test fun a_password_that_is_too_short_is_said() = unlockRefused(400, Words.PERSONAL_PASSWORD_SHORT)

    @Test fun a_failing_server_is_said_with_its_status() = unlockRefused(500, Words.personalFailed(500, null))

    @Test fun a_password_the_fingerprint_gave_is_tried_at_once() {
        server.on("POST", "/libraries/personal/unlock", 204)
        val spy = Spy()
        show(LibraryState.Locked, spy = spy, auto = "from the fingerprint")
        compose.waitUntil(10_000) { spy.entered != null }
    }

    @Test fun a_suspended_library_says_so_and_closes() {
        val spy = Spy()
        show(LibraryState.Suspended, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_SUSPENDED).assertIsDisplayed()
        compose.onNodeWithText(Words.CLOSE).performClick()
        assertEquals(1, spy.closed)
    }

    @Test fun a_library_that_is_open_is_left_or_the_sheet_is_given_up() {
        server.on("POST", "/libraries/personal/lock", 204)
        val spy = Spy()
        show(LibraryState.Open, active = true, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_OPEN_NOTE).assertIsDisplayed()
        compose.onNodeWithText(Words.CANCEL).performClick()
        assertEquals(1, spy.closed)
        compose.onNodeWithText(Words.PERSONAL_LEAVE).performClick()
        compose.waitUntil(10_000) { spy.left == 1 }
    }

    @Test fun a_library_to_make_asks_a_password_twice_a_colour_and_then_shows_the_key_once() {
        server.on("POST", "/libraries/personal", 201, """{"recoveryKey":"KEY-ONE"}""")
        val spy = Spy()
        show(LibraryState.Absent, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_CREATE_NOTE).assertIsDisplayed()
        type(0, "a long password")
        type(1, "another one")
        compose.onNodeWithText(Words.PERSONAL_PASSWORDS_DIFFER).assertIsDisplayed()
        compose.onNodeWithText(Words.PERSONAL_CREATE).performClick() // refused: the two differ
        assertTrue(server.heard.isEmpty())
        compose.onAllNodes(hasSetTextAction())[1].performTextClearance()
        type(1, "a long password")
        compose.onNodeWithText(Words.PERSONAL_CREATE).performClick()
        waitFor("KEY-ONE")
        compose.onNodeWithText(Words.PERSONAL_COPY_KEY).performClick()
        compose.onNodeWithText(Words.PERSONAL_KEY_WRITTEN).performClick()
        assertEquals(LibraryState.Open, spy.entered?.state)
        assertNotNull(spy.entered?.color)
    }

    @Test fun a_library_to_make_can_be_given_up() {
        val spy = Spy()
        show(LibraryState.Absent, spy = spy)
        compose.onNodeWithText(Words.CANCEL).performClick()
        assertEquals(1, spy.closed)
    }

    @Test fun a_forgotten_password_is_replaced_with_the_recovery_key_and_a_new_key_is_shown() {
        server.on("POST", "/libraries/personal/recover", 200, """{"recoveryKey":"KEY-TWO"}""")
        val spy = Spy()
        show(LibraryState.Locked, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_FORGOTTEN).performClick()
        waitFor(Words.PERSONAL_RECOVER_NOTE)
        type(0, "OLD-KEY-1")
        type(1, "a new password")
        compose.onNodeWithText(Words.PERSONAL_RECOVER).performClick()
        waitFor("KEY-TWO")
        compose.onNodeWithText(Words.PERSONAL_KEY_WRITTEN).performClick()
        assertEquals(LibraryState.Open, spy.entered?.state)
    }

    @Test fun a_wrong_recovery_key_is_said_and_the_way_back_comes_to_the_entry() {
        server.on("POST", "/libraries/personal/recover", 401)
        show(LibraryState.Locked)
        compose.onNodeWithText(Words.PERSONAL_FORGOTTEN).performClick()
        waitFor(Words.PERSONAL_RECOVER_NOTE)
        type(0, "WRONG-KEY")
        type(1, "a new password")
        compose.onNodeWithText(Words.PERSONAL_RECOVER).performClick()
        waitFor(Words.PERSONAL_WRONG_KEY)
        compose.onNodeWithText(Words.CANCEL).performClick()
        waitFor(Words.PERSONAL_OPEN)
    }
}
