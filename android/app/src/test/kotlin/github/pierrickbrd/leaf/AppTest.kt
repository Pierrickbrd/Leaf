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
        Session.api = null
        Session.inPersonal = false
        server = LocalServer()
    }

    @After fun stop() {
        scenario?.close()
        server.close()
        Keys.vault = real
        Releases.reset()
        Session.api = null
        Session.inPersonal = false
    }

    private fun linked() = Bond(context).also { it.keep(linkTo(server.address), "Liseuse", "k") }
    private fun launch() { scenario = ActivityScenario.launch(MainActivity::class.java) }

    private fun profiles(choosing: Boolean = false, kept: Boolean = true) =
        """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"}],"active":"boss","kept":$kept,"choosing":$choosing,"held":false,"code":"none"}"""


    @Test fun a_phone_never_linked_opens_on_the_page_where_a_link_is_made() {
        launch()
        compose.waitForText(Words.LINK_INTRO)
    }

    @Test fun a_server_nobody_answers_is_said_and_asked_again_or_left_for_another_library() {
        val bond = linked()
        server.on("/profiles", 500)
        launch()
        compose.waitForText(Words.SERVER_UNREACHABLE)
        compose.onNodeWithText(Words.RETRY).performClick()
        compose.waitForText(Words.SERVER_UNREACHABLE)
        compose.onNodeWithText(Words.LINK_ANOTHER_LIBRARY).performClick()
        compose.waitForText(Words.LINK_INTRO)
        assertFalse(bond.linked)
    }

    @Test fun a_server_of_another_api_is_said_so() {
        linked()
        server.answer = { server.send(it, 200, profiles(), mapOf("Leaf-Api" to "9")) }
        launch()
        compose.waitForText(Words.otherApi(9))
    }

    @Test fun a_server_that_does_not_know_the_key_ends_the_bond_and_says_why() {
        val bond = linked()
        server.on("/profiles", 403, """{"error":"unknown key"}""")
        launch()
        compose.waitForText(Words.DEVICE_UNLINKED)
        assertFalse(bond.linked)
    }

    @Test fun a_server_that_asks_who_reads_is_answered_before_the_home() {
        linked()
        server.on("/profiles", 200, profiles(choosing = true))
        launch()
        compose.waitForText(Words.WHO_READS)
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

    private fun two(choosing: Boolean, active: String = "boss", kept: Boolean = true) =
        """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"},{"id":"kid","name":"Camille","color":"lagon","kind":"reader"}],"active":"$active","kept":$kept,"choosing":$choosing,"held":false,"code":"none"}"""

    private val empty = """{"items":[],"total":0,"page":0,"size":12}"""
    private fun counters(token: String, profiles: Int, libraries: Int, progress: Int) =
        """{"token":"$token","counters":{"catalogue":0,"progress":$progress,"profiles":$profiles,"devices":0,"libraries":$libraries,"scan":0}}"""


    @Test fun a_profile_chosen_when_asked_who_reads_leads_to_the_home() {
        linked()
        server.on("GET", "/profiles", 200, two(choosing = true)).on("PUT", "/profiles/active", 200, two(choosing = false, active = "kid"))
            .on("/health", 200, """{"version":"1.1.0"}""").on("/series", 200, empty).on("/next", 500).on("/libraries", 200, """{"libraries":[]}""")
        launch()
        compose.waitForText(Words.WHO_READS)
        compose.onNodeWithText("Camille").performClick()
        compose.waitForTabs()
        assertTrue(server.heard.any { it.method == "PUT" && it.path == "/profiles/active" })
    }

    @Test fun a_profile_can_be_added_from_the_question_and_the_way_back_returns_to_it() {
        linked()
        server.on("/profiles", 200, two(choosing = false, kept = false))
        launch()
        compose.waitForText(Words.WHO_READS)
        compose.onNodeWithText(Words.ADD_PROFILE).performClick()
        compose.waitForText(Words.NEW_PROFILE)
        compose.onAllNodes(clickWithoutWords)[0].performClick()
        compose.waitForText(Words.WHO_READS)
    }

    @Test fun what_the_server_says_moved_is_drawn_again_and_a_profile_chosen_elsewhere_is_followed() {
        linked()
        var asked = 0
        var listed = 0
        server.answer = { exchange ->
            when (exchange.requestURI.path) {
                "/profiles" -> server.send(exchange, 200, two(choosing = ++listed > 1))
                // Said once, then moved once, then the route is unknown: a question that came back at once for ever would never let the screen rest.
                "/changes" -> when (++asked) {
                    1 -> server.send(exchange, 200, counters("t1", 0, 0, 0))
                    2 -> server.send(exchange, 200, counters("t2", 1, 1, 1))
                    else -> server.send(exchange, 404)
                }
                "/health" -> server.send(exchange, 200, """{"version":"1.1.0"}""")
                "/series" -> server.send(exchange, 200, empty)
                "/libraries" -> server.send(exchange, 200, """{"libraries":[]}""")
                else -> server.send(exchange, 404)
            }
        }
        launch()
        // The home may be gone before it was looked at: the end of the story is the only thing that is certain.
        compose.waitForText(Words.WHO_READS)
        assertTrue(asked >= 2)
    }

    @Test fun a_personal_library_offers_its_lock_in_the_header() {
        linked()
        server.on("/profiles", 200, two(choosing = false)).on("/health", 200, """{"version":"1.1.0"}""").on("/series", 200, empty)
            .on("/next", 500).on("/libraries", 200, """{"libraries":[{"id":"personal:boss","kind":"personal","state":"locked","color":"ocre"}]}""")
        launch()
        compose.waitForTabs()
        compose.waitUntil(20_000) { runCatching { compose.onAllNodes(clickWithoutWords)[0].performClick() }.isSuccess }
        compose.waitForText(Words.PERSONAL_TITLE)
    }
    /** The server refuses to answer until a profile is chosen (409 on the held question): the phone asks who reads. */
    @Test fun a_server_that_asks_for_a_profile_while_the_home_is_open_sends_the_phone_back_to_the_question() {
        linked()
        var asked = 0
        server.answer = { exchange ->
            when (exchange.requestURI.path) {
                "/profiles" -> server.send(exchange, 200, two(choosing = asked >= 1))
                "/changes" -> if (++asked == 1) server.send(exchange, 409, """{"error":"profile required"}""") else server.send(exchange, 404)
                "/health" -> server.send(exchange, 200, """{"version":"1.1.0"}""")
                "/series" -> server.send(exchange, 200, empty)
                "/libraries" -> server.send(exchange, 200, """{"libraries":[]}""")
                else -> server.send(exchange, 404)
            }
        }
        launch()
        compose.waitForText(Words.WHO_READS)
        assertTrue(asked >= 1)
    }

    /** Another device chose another profile, without asking who reads: this phone takes the new seating and stays on its home. */
    @Test fun a_profile_chosen_on_another_device_is_taken_without_asking_again() {
        linked()
        var asked = 0
        var listed = 0
        server.answer = { exchange ->
            when (exchange.requestURI.path) {
                "/profiles" -> server.send(exchange, 200, two(choosing = false, active = if (++listed > 1) "kid" else "boss"))
                "/changes" -> when (++asked) {
                    1 -> server.send(exchange, 200, counters("t1", 0, 0, 0))
                    2 -> server.send(exchange, 200, counters("t2", 1, 0, 0))
                    else -> server.send(exchange, 404)
                }
                "/health" -> server.send(exchange, 200, """{"version":"1.1.0"}""")
                "/series" -> server.send(exchange, 200, empty)
                "/libraries" -> server.send(exchange, 200, """{"libraries":[]}""")
                else -> server.send(exchange, 404)
            }
        }
        launch()
        compose.waitForTabs()
        compose.waitUntil(20_000) { listed >= 2 }
        // The question held open was asked again after it answered, and the profiles were read a second time.
        assertTrue(asked >= 2)
        assertTrue(listed >= 2)
    }
}
