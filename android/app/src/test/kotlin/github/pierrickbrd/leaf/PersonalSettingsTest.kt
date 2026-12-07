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
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** « Ma bibliothèque perso » of the settings: where it stands, and what is done to it. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class PersonalSettingsTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private val boss = Profile("boss", "Pierrick", "ocre", Kind.Principal, null)
    private val kid = Profile("kid", "Camille", "lagon", Kind.Reader, null)
    private fun seating(active: Profile) = Seating(listOf(boss, kid), active.id, false, false, false, "none")
    private fun api() = Api(FixedWire(server.address))


    private class Spy {
        var opened = 0; var left = 0; var colour: String? = null; var changed = 0
    }

    private fun show(state: LibraryState, who: Profile = boss, reading: Boolean = true, color: String? = "ocre", spy: Spy = Spy(), present: Boolean = true) {
        val library = if (present) Library("personal:x", true, state, color) else null
        val control = PersonalControls(library, reading, { spy.opened++ }, { spy.left++ }, { spy.colour = it }, { spy.changed++ })
        val ui = PersonalUi()
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) {
                    Column { PersonalGroup(api(), seating(who), control, ui) }
                    PersonalSheets(api(), seating(who), control, ui)
                }
            }
        }
    }

    @Test fun a_profile_that_cannot_have_one_is_shown_nothing() {
        show(LibraryState.Open, present = false)
        compose.onNodeWithText(Words.PERSONAL_TITLE).assertDoesNotExist()
    }

    @Test fun a_library_that_does_not_exist_yet_is_offered_to_be_made() {
        val spy = Spy()
        show(LibraryState.Absent, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_STATE_ABSENT).assertIsDisplayed()
        compose.onNodeWithText(Words.PERSONAL_CREATE_LINE).performClick()
        assertEquals(1, spy.opened)
        compose.onNodeWithText(Words.PERSONAL_DELETE_LINE).assertDoesNotExist()
    }

    @Test fun an_open_library_is_locked_now_and_the_shell_is_told_it_left() {
        server.on("POST", "/libraries/personal/lock", 204)
        val spy = Spy()
        show(LibraryState.Open, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_STATE_OPEN).assertIsDisplayed()
        compose.onNodeWithText(Words.PERSONAL_LOCK_NOW).performClick()
        compose.waitUntil(10_000) { spy.left == 1 && spy.changed == 1 }
    }

    @Test fun a_locked_library_that_is_not_being_read_has_no_lock_line_and_a_suspended_one_says_so() {
        show(LibraryState.Suspended, reading = false)
        compose.onNodeWithText(Words.PERSONAL_STATE_SUSPENDED).assertIsDisplayed()
        compose.onNodeWithText(Words.PERSONAL_LOCK_NOW).assertDoesNotExist()
    }

    @Test fun the_password_is_changed_once_it_is_long_enough_and_typed_twice() {
        server.on("PUT", "/libraries/personal/password", 204)
        val spy = Spy()
        show(LibraryState.Locked, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_CHANGE_TITLE).performClick()
        compose.waitForText(Words.PERSONAL_CURRENT_PASSWORD)
        compose.onAllNodes(hasSetTextAction())[0].performTextInput("old password")
        compose.onAllNodes(hasSetTextAction())[1].performTextInput("a new password")
        compose.onAllNodes(hasSetTextAction())[2].performTextInput("a different one")
        compose.onNodeWithText(Words.PERSONAL_PASSWORDS_DIFFER).assertIsDisplayed()
        compose.onAllNodes(hasSetTextAction())[2].performTextClearance()
        compose.onAllNodes(hasSetTextAction())[2].performTextInput("a new password")
        compose.onNodeWithText(Words.PERSONAL_CHANGE).performClick()
        compose.waitUntil(10_000) { spy.changed == 1 }
        assertTrue(server.heard.single().body.contains("\"next\":\"a new password\""))
    }

    private fun passwordRefused(status: Int, body: String, words: String) {
        server.on("PUT", "/libraries/personal/password", status, body)
        show(LibraryState.Locked)
        compose.onNodeWithText(Words.PERSONAL_CHANGE_TITLE).performClick()
        compose.waitForText(Words.PERSONAL_CURRENT_PASSWORD)
        compose.onAllNodes(hasSetTextAction())[0].performTextInput("old password")
        compose.onAllNodes(hasSetTextAction())[1].performTextInput("a new password")
        compose.onAllNodes(hasSetTextAction())[2].performTextInput("a new password")
        compose.onNodeWithText(Words.PERSONAL_CHANGE).performClick()
        compose.waitForText(words)
        compose.onNodeWithText(Words.CANCEL).performClick()
    }

    @Test fun a_wrong_current_password_is_said() = passwordRefused(401, "{}", Words.PERSONAL_WRONG_PASSWORD)

    @Test fun too_many_tries_are_said() = passwordRefused(429, "{}", Words.tooManyCodes(null))

    @Test fun a_failing_server_is_said_with_its_status() = passwordRefused(500, "", Words.personalFailed(500, null))

    @Test fun the_colour_is_chosen_from_the_palette_and_drawn_at_once_where_it_is_read() {
        server.on("PUT", "/libraries/personal/color", 204)
        val spy = Spy()
        show(LibraryState.Open, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_COLOUR).performClick()
        compose.waitUntil(10_000) { compose.onAllNodes(clickWithoutWords).fetchSemanticsNodes().size >= Palettes.all.size }
        compose.onAllNodes(clickWithoutWords)[1].performClick()
        compose.waitUntil(10_000) { spy.colour != null && spy.changed == 1 }
        assertTrue(Palettes.all.any { it.id == spy.colour })
        assertTrue(server.heard.single().body.contains("\"color\":\"${spy.colour}\""))
    }

    @Test fun two_quick_touches_on_the_palette_make_one_request() {
        // Each touch read the control as it was at that touch: two colours were sent for one choice (7 December 2026).
        server.answer = { exchange -> Thread.sleep(500); server.send(exchange, 204) }
        val spy = Spy()
        show(LibraryState.Open, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_COLOUR).performClick()
        compose.waitUntil(10_000) { compose.onAllNodes(clickWithoutWords).fetchSemanticsNodes().size >= Palettes.all.size }
        compose.onAllNodes(clickWithoutWords)[1].performClick()
        compose.onAllNodes(clickWithoutWords)[2].performClick()
        compose.waitUntil(10_000) { spy.changed == 1 }
        assertEquals(1, server.heard.count { it.method == "PUT" })
    }

    @Test fun erasing_is_the_principals_alone_and_asks_before_it_does() {
        show(LibraryState.Open, who = kid)
        compose.onNodeWithText(Words.PERSONAL_DELETE_LINE).assertDoesNotExist()
    }

    @Test fun the_principal_erases_the_library_and_the_device_leaves_it() {
        server.on("DELETE", "/libraries/personal/boss", 204)
        val spy = Spy()
        show(LibraryState.Open, spy = spy)
        compose.onNodeWithText(Words.PERSONAL_DELETE_LINE).performClick()
        compose.waitForText(Words.PERSONAL_DELETE_TITLE)
        compose.onNodeWithText(Words.PERSONAL_DELETE).performClick()
        compose.waitUntil(10_000) { spy.left == 1 && spy.changed == 1 }
    }

    @Test fun erasing_can_be_given_up() {
        show(LibraryState.Open)
        compose.onNodeWithText(Words.PERSONAL_DELETE_LINE).performClick()
        compose.waitForText(Words.PERSONAL_DELETE_TITLE)
        compose.onNodeWithText(Words.CANCEL).performClick()
        compose.waitForIdle()
        assertTrue(server.heard.isEmpty())
    }
}

/** One call of the personal library at a time, whatever the touches say. */
class PersonalUiTest {
    @org.junit.Test fun a_second_touch_while_a_call_is_going_does_nothing() {
        val ui = PersonalUi()
        val release = java.util.concurrent.CountDownLatch(1)
        var calls = 0
        val scope = kotlinx.coroutines.CoroutineScope(kotlinx.coroutines.Dispatchers.Default)
        val api = Api(FixedWire("http://127.0.0.1:1"))
        ui.run(scope, api, { calls++; release.await(10, java.util.concurrent.TimeUnit.SECONDS); Entered.Done }) {}
        ui.run(scope, api, { calls++; Entered.Done }) {}
        release.countDown()
        while (ui.busy) Thread.sleep(5)
        org.junit.Assert.assertEquals(1, calls)
    }
}
