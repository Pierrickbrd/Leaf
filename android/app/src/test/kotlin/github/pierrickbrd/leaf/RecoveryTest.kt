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

/** The code of recovery: drawn again by the principal who has a code, and used from the sheet that asks for the code. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class RecoveryTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private val boss = Profile("boss", "Pierrick", "ocre", Kind.Principal, null)
    private val kid = Profile("kid", "Camille", "lagon", Kind.Reader, null)

    private fun seating(active: Profile = boss, code: String = "everything") = Seating(listOf(boss, kid), active.id, false, false, false, code)

    private fun api() = Api(FixedWire(server.address))

    private fun waitFor(text: String) =
        compose.waitUntil(15_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }

    private fun showGroup(seating: Seating) {
        val ui = RecoveryUi()
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) {
                    Column { RecoveryGroup(seating, ui) }
                    RecoverySheet(api(), ui)
                }
            }
        }
    }

    @Test fun only_a_principal_who_has_a_code_is_offered_a_new_recovery_code() {
        showGroup(seating(kid))
        compose.onNodeWithText(Words.RECOVERY_REDRAW).assertDoesNotExist()
    }

    @Test fun a_principal_without_a_code_has_nothing_to_redraw() {
        showGroup(seating(code = "none"))
        compose.onNodeWithText(Words.RECOVERY_REDRAW).assertDoesNotExist()
    }

    @Test fun the_code_drawn_is_shown_once_and_can_be_copied() {
        server.on("POST", "/profiles/code/recovery", 200, """{"recoveryCode":"AAAA-BBBB"}""")
        showGroup(seating())
        compose.onNodeWithText(Words.RECOVERY_EXPLAINED).assertIsDisplayed()
        compose.onNodeWithText(Words.RECOVERY_REDRAW).performClick()
        waitFor(Words.RECOVERY_CURRENT_ASKED)
        compose.onNode(hasSetTextAction()).performTextInput("1234")
        compose.onAllNodesWithText(Words.RECOVERY_REDRAW)[1].performClick()
        waitFor("AAAA-BBBB")
        compose.onNodeWithText(Words.RECOVERY_COPY).performClick()
        compose.onNodeWithText(Words.RECOVERY_NOTED).performClick()
        compose.waitForIdle()
        assertTrue(server.heard.single().body.contains("\"currentCode\":\"1234\""))
    }

    private fun drawRefused(status: Int, body: String, words: String) {
        server.on("POST", "/profiles/code/recovery", status, body)
        showGroup(seating())
        compose.onNodeWithText(Words.RECOVERY_REDRAW).performClick()
        waitFor(Words.RECOVERY_CURRENT_ASKED)
        compose.onNode(hasSetTextAction()).performTextInput("1234")
        compose.onAllNodesWithText(Words.RECOVERY_REDRAW)[1].performClick()
        waitFor(words)
        compose.onNodeWithText(Words.CANCEL).performClick()
    }

    @Test fun a_wrong_current_code_is_said() = drawRefused(403, "{}", Words.RECOVERY_WRONG_CURRENT)

    @Test fun a_library_with_no_code_is_said() = drawRefused(409, "{}", Words.RECOVERY_NO_CODE)

    @Test fun too_many_tries_are_said() = drawRefused(429, "{}", Words.tooManyCodes(null))

    private fun recover(onDone: () -> Unit = {}, onBack: () -> Unit = {}) {
        compose.setContent {
            LeafTheme(dark = false) { Column { CodeRecover(api(), onDone, onBack) } }
        }
        compose.onAllNodes(hasSetTextAction())[0].performTextInput("RECOVERY-1")
        compose.onAllNodes(hasSetTextAction())[1].performTextInput("4321")
        compose.onAllNodes(hasSetTextAction())[2].performTextInput("4321")
    }

    @Test fun a_forgotten_code_is_replaced_with_the_recovery_code_and_the_next_one_is_shown() {
        var done = 0
        server.on("POST", "/profiles/code/recover", 200, """{"recoveryCode":"NEXT-ONE"}""")
        recover(onDone = { done++ })
        compose.onNodeWithText(Words.RECOVERY_REPLACE).performClick()
        waitFor("NEXT-ONE")
        compose.onNodeWithText(Words.RECOVERY_NOTED).performClick()
        assertEquals(1, done)
        val sent = server.heard.single().body
        assertTrue(sent, sent.contains("RECOVERY-1") && sent.contains("codeAgain"))
    }

    @Test fun a_wrong_recovery_code_two_codes_that_differ_and_a_failing_server_are_each_said() {
        server.on("POST", "/profiles/code/recover", 403, "{}")
        var back = 0
        recover(onBack = { back++ })
        compose.onNodeWithText(Words.RECOVERY_REPLACE).performClick()
        waitFor(Words.RECOVERY_WRONG)
        server.on("POST", "/profiles/code/recover", 400, "{}")
        compose.onNodeWithText(Words.RECOVERY_REPLACE).performClick()
        waitFor(Words.RECOVERY_CODES_DIFFER)
        server.on("POST", "/profiles/code/recover", 500, "")
        compose.onNodeWithText(Words.RECOVERY_REPLACE).performClick()
        compose.waitUntil(15_000) { server.heard.size >= 3 }
        compose.onNodeWithText(Words.CANCEL).performClick()
        assertEquals(1, back)
    }
}
