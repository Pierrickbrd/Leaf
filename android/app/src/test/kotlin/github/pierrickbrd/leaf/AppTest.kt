package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.ui.test.junit4.v2.createEmptyComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onAllNodesWithContentDescription
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.test.core.app.ActivityScenario
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The application as a whole, started the way the phone starts it: which stage it opens on, and where each answer sends it. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class AppTest {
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
        Releases.reset()
        server = LocalServer()
    }

    @After fun stop() {
        scenario?.close()
        server.close()
        Keys.vault = real
        Releases.reset()
    }

    private fun linked() = Bond(context).also { it.keep(linkTo(server.address), "Liseuse", "k") }
    private fun launch() { scenario = ActivityScenario.launch(MainActivity::class.java) }

    private fun profiles(choosing: Boolean = false, kept: Boolean = true) =
        """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"}],"active":"boss","kept":$kept,"choosing":$choosing,"held":false,"code":"none"}"""

    private fun waitFor(text: String) =
        compose.waitUntil(20_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }

    @Test fun a_phone_never_linked_opens_on_the_page_where_a_link_is_made() {
        launch()
        waitFor(Words.LINK_INTRO)
    }

    @Test fun a_server_nobody_answers_is_said_and_asked_again_or_left_for_another_library() {
        val bond = linked()
        server.on("/profiles", 500)
        launch()
        waitFor(Words.SERVER_UNREACHABLE)
        compose.onNodeWithText(Words.RETRY).performClick()
        waitFor(Words.SERVER_UNREACHABLE)
        compose.onNodeWithText(Words.LINK_ANOTHER_LIBRARY).performClick()
        waitFor(Words.LINK_INTRO)
        assertFalse(bond.linked)
    }

    @Test fun a_server_of_another_api_is_said_so() {
        linked()
        server.answer = { server.send(it, 200, profiles(), mapOf("Leaf-Api" to "9")) }
        launch()
        waitFor(Words.otherApi(9))
    }

    @Test fun a_server_that_does_not_know_the_key_ends_the_bond_and_says_why() {
        val bond = linked()
        server.on("/profiles", 403, """{"error":"unknown key"}""")
        launch()
        waitFor(Words.DEVICE_UNLINKED)
        assertFalse(bond.linked)
    }

    @Test fun a_server_that_asks_who_reads_is_answered_before_the_home() {
        linked()
        server.on("/profiles", 200, profiles(choosing = true))
        launch()
        waitFor(Words.WHO_READS)
    }

    @Test fun a_linked_phone_lands_on_the_home_and_moves_between_its_places() {
        linked()
        val empty = """{"items":[],"total":0,"page":0,"size":12}"""
        server.on("/profiles", 200, profiles()).on("/health", 200, """{"version":"1.1.0"}""")
            .on("/series", 200, empty).on("/next", 500)
            .on("/libraries", 200, """{"libraries":[]}""")
        launch()
        compose.waitUntil(20_000) { compose.onAllNodesWithContentDescription(Words.TAB_SHELF).fetchSemanticsNodes().isNotEmpty() }
        for (tab in listOf(Words.TAB_SHELF, Words.TAB_SEARCH, Words.TAB_SETTINGS, Words.TAB_HOME))
            compose.onNodeWithContentDescription(tab).performClick()
        assertTrue(server.heard.any { it.path == "/profiles" })
    }
}
