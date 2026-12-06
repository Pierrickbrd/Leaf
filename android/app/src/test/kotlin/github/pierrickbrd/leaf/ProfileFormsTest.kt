package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.ui.Modifier
import androidx.compose.ui.test.SemanticsNodeInteraction
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasClickAction
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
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

/** Making and changing a profile: what is asked of whom, what is sent, and what each refusal says. */
@RunWith(RobolectricTestRunner::class)
@org.robolectric.annotation.Config(qualifiers = "w480dp-h1600dp")
class ProfileFormsTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private val boss = Profile("boss", "Pierrick", "ocre", Kind.Principal, null)
    private val kid = Profile("kid", "Camille", "lagon", Kind.Reader, null, Rights(import = true))
    private val tight = Profile("tight", "Zoe", "rose", Kind.Restricted, 9)

    private fun seating(active: String, code: String) = Seating(listOf(boss, kid, tight), active, false, false, false, code)

    private val made = """{"id":"n","name":"Nina","color":"ciel","kind":"reader"}"""
    private val list = """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"}],"active":"boss","kept":false,"choosing":false,"held":false,"code":"none"}"""

    private fun api() = Api(FixedWire(server.address))

    private fun nth(index: Int): SemanticsNodeInteraction = compose.onAllNodes(hasSetTextAction(), useUnmergedTree = true)[index]

    private fun said(text: String) {
        compose.waitUntil(10_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }
    }

    private fun newProfile(seating: Seating, onMade: (Seating) -> Unit = {}, onBack: () -> Unit = {}) =
        compose.setContent { LeafTheme(dark = false) { NewProfile(api(), seating, onMade, onBack) } }

    @Test fun a_reader_adds_a_reader_with_the_library_code_and_the_list_that_comes_back_is_handed_on() {
        var fresh: Seating? = null
        server.on("POST", "/profiles", 201, made).on("GET", "/profiles", 200, list)
        newProfile(seating("kid", "everything"), onMade = { fresh = it })
        compose.onNodeWithText(Words.CREATE).performClick() // no name yet: nothing is sent
        assertTrue(server.heard.isEmpty())
        nth(0).performTextInput("Nina")
        nth(1).performTextInput("1234")
        compose.onNodeWithText(Words.CREATE).performClick()
        compose.waitUntil(10_000) { fresh != null }
        val body = server.heard.first { it.method == "POST" }.body
        assertTrue(body, body.contains("\"name\":\"Nina\"") && body.contains("principalCode"))
        assertEquals("boss", fresh?.active)
    }

    private fun refused(status: Int, body: String, words: String) {
        server.on("POST", "/profiles", status, body)
        newProfile(seating("kid", "everything"))
        nth(0).performTextInput("Nina")
        nth(1).performTextInput("1234")
        compose.onNodeWithText(Words.CREATE).performClick()
        said(words)
    }

    @Test fun a_name_taken_is_said() = refused(400, """{"error":"name taken"}""", Words.NAME_TAKEN_BY_PROFILE)

    @Test fun an_empty_name_is_said() = refused(400, """{"error":"a name cannot be empty"}""", Words.NAME_EMPTY)

    @Test fun a_colour_taken_is_said() = refused(400, """{"error":"colour taken"}""", Words.COLOR_TAKEN_BY_PROFILE)

    @Test fun the_wrong_library_code_is_said() = refused(403, """{"error":"code"}""", Words.WRONG_CODE)

    @Test fun too_many_codes_is_said() = refused(429, "{}", Words.tooManyCodes(null))

    @Test fun a_server_that_fails_is_said() = refused(500, "", Words.SERVER_UNREACHABLE)

    @Test fun the_principal_makes_a_restricted_profile_with_a_code_asked_twice() {
        var fresh: Seating? = null
        server.on("POST", "/profiles", 201, made).on("GET", "/profiles", 200, list)
        newProfile(seating("boss", "none"), onMade = { fresh = it })
        nth(0).performTextInput("Nina")
        compose.onNodeWithText(Words.ROLE_RESTRICTED).performClick()
        compose.onNodeWithText(Words.FIELD_BORN).assertIsDisplayed()
        compose.onAllNodes(hasClickAction())
        compose.onNodeWithText(Words.CREATE).performClick()
        compose.onNodeWithText(Words.MAKE_CODE).assertIsDisplayed()
        nth(1).performTextInput("1234")
        nth(2).performTextInput("1234")
        compose.onNodeWithText(Words.VALIDATE).performClick()
        compose.waitUntil(10_000) { fresh != null }
        val body = server.heard.first { it.method == "POST" }.body
        assertTrue(body, body.contains("\"kind\":\"restricted\"") && body.contains("\"born\""))
    }

    @Test fun the_principal_makes_a_reader_with_rights_and_cancels_the_sheet_of_a_code() {
        newProfile(seating("boss", "none"))
        compose.onNodeWithText(Words.RIGHT_IMPORT).assertIsDisplayed()
        compose.onNodeWithText(Words.RIGHT_EDIT).assertIsDisplayed()
        compose.onNodeWithText(Words.RIGHT_ERASE).assertIsDisplayed()
        nth(0).performTextInput("Nina")
        compose.onNodeWithText(Words.ROLE_RESTRICTED).performClick()
        compose.onNodeWithText(Words.CREATE).performClick()
        compose.onNodeWithText(Words.MAKE_CODE).assertIsDisplayed()
        compose.onNodeWithText(Words.CANCEL).performClick()
        compose.waitForIdle()
        compose.onNodeWithText(Words.MAKE_CODE).assertDoesNotExist()
    }

    private fun edit(profile: Profile, onSaved: (Seating) -> Unit = {}, onClose: () -> Unit = {}) = compose.setContent {
        LeafTheme(dark = false) {
            Box(Modifier.fillMaxSize()) {
                androidx.compose.foundation.layout.Column { EditProfileHost(profile, onSaved, onClose) }
            }
        }
    }

    @androidx.compose.runtime.Composable
    private fun ColumnScope.EditProfileHost(profile: Profile, onSaved: (Seating) -> Unit, onClose: () -> Unit) =
        EditProfile(profile, seating("boss", "none"), api(), onSaved, onClose)

    @Test fun a_reader_is_saved_with_its_rights_and_the_fresh_list_is_handed_on() {
        var fresh: Seating? = null
        server.on("PATCH", "/profiles/kid", 200, made).on("GET", "/profiles", 200, list)
        edit(kid, onSaved = { fresh = it })
        compose.onNodeWithText(Words.RIGHT_EDIT).performClick()
        compose.onNodeWithText(Words.SAVE).performClick()
        compose.waitUntil(10_000) { fresh != null }
        val body = server.heard.first { it.method == "PATCH" }.body
        assertTrue(body, body.contains("\"rights\"") && !body.contains("born"))
    }

    @Test fun a_restricted_profile_sends_its_birth_month_only_once_touched_and_cancel_closes() {
        var closed = 0
        server.on("PATCH", "/profiles/tight", 200, made).on("GET", "/profiles", 500)
        edit(tight, onClose = { closed++ })
        compose.onNodeWithText(Words.FIELD_BORN).assertIsDisplayed()
        compose.onNodeWithText(Words.SAVE).performClick()
        compose.waitUntil(10_000) { closed > 0 || server.heard.any { it.method == "GET" } }
        compose.waitUntil(10_000) { closed > 0 }
        assertTrue(!server.heard.first { it.method == "PATCH" }.body.contains("born"))
        compose.onNodeWithText(Words.CANCEL).performClick()
        assertTrue(closed >= 1)
    }

    private fun editRefused(status: Int, body: String, words: String) {
        server.on("PATCH", "/profiles/kid", status, body)
        edit(kid)
        compose.onNodeWithText(Words.SAVE).performClick()
        said(words)
    }

    @Test fun a_name_taken_while_editing_is_said() = editRefused(400, """{"error":"name taken"}""", Words.NAME_TAKEN_BY_PROFILE)

    @Test fun an_empty_name_while_editing_is_said() = editRefused(400, """{"error":"a name cannot be empty"}""", Words.NAME_EMPTY)

    @Test fun a_colour_taken_while_editing_is_said() = editRefused(400, """{"error":"colour taken"}""", Words.COLOR_TAKEN_BY_PROFILE)

    @Test fun a_server_that_fails_while_editing_is_said() = editRefused(500, "", Words.SERVER_UNREACHABLE)
}
