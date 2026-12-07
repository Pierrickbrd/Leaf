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
import org.junit.Assert.assertNotNull
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** Linking the phone: the two ways in, then the same page — look at the address, name the device, spend the code. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class LinkScreenTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        server = LocalServer()
    }

    @After fun stop() = server.close()

    private fun link() = "leaf://127.0.0.1:${server.port}/lier/ABCD-EFGH"

    private var dispatcher: androidx.activity.OnBackPressedDispatcher? = null

    private fun show(initial: String = "", notice: String? = null, onLinked: (Link, String, String) -> Unit = { _, _, _ -> }) =
        compose.setContent {
            dispatcher = androidx.activity.compose.LocalOnBackPressedDispatcherOwner.current?.onBackPressedDispatcher
            LeafTheme(dark = false) { LinkScreen("Liseuse", initial, notice, onLinked) }
        }


    @Test fun the_first_page_offers_two_ways_in_and_the_way_back_from_the_form_comes_to_it_again() {
        show(notice = null)
        compose.onNodeWithText(Words.NONE_LINKED).assertIsDisplayed()
        compose.onNodeWithText(Words.SCAN_CARD).assertIsDisplayed()
        compose.onNodeWithText(Words.PASTE_CARD).performClick()
        compose.waitForText(Words.LOOK)
        compose.onNodeWithText(Words.LOOK).assertIsDisplayed()
        // The way back leaves the form for the first page.
        compose.runOnUiThread { dispatcher!!.onBackPressed() }
        compose.waitForText(Words.SCAN_CARD)
        compose.onNodeWithText(Words.NONE_LINKED).assertIsDisplayed()
    }

    @Test fun a_link_that_is_not_one_is_said_gently_and_the_look_stays_off() {
        show()
        compose.onNodeWithText(Words.PASTE_CARD).performClick()
        compose.waitForText(Words.LOOK)
        compose.onNode(hasSetTextAction()).performTextInput("not a link")
        compose.waitForText(Words.NOT_A_LINK)
    }

    @Test fun a_link_opened_from_outside_is_looked_at_then_the_device_is_named_and_the_code_spent() {
        var linked: Triple<String, String, String>? = null
        server.on("GET", "/health", 200, """{"status":"ok","library":42}""")
            .on("POST", "/link", 201, """{"key":"k-1","device":{"name":"Liseuse"}}""")
        show(initial = link()) { target, name, key -> linked = Triple(target.host, name, key) }
        compose.waitForText(Words.LINK_TO_THIS)
        compose.onNodeWithText(Words.DEVICE_NAME_FIELD).assertIsDisplayed()
        compose.onNodeWithText(Words.LINK_TO_THIS).performClick()
        compose.waitUntil(15_000) { linked != null }
        assertEquals("127.0.0.1", linked?.first)
        assertEquals("Liseuse" to "k-1", linked?.second to linked?.third)
    }

    @Test fun a_library_nobody_answers_for_is_said_and_can_be_looked_at_again() {
        server.on("GET", "/health", 503)
        show(initial = link())
        compose.waitForText(Words.NO_LIBRARY_ANSWERS)
        compose.onNodeWithText(Words.LOOK).assertIsDisplayed()
    }

    @Test fun a_code_the_server_refuses_is_said_in_its_own_words() {
        server.on("GET", "/health", 200, """{"status":"ok","library":3}""").on("POST", "/link", 410, "{}")
        show(initial = link())
        compose.waitForText(Words.LINK_TO_THIS)
        compose.onNodeWithText(Words.LINK_TO_THIS).performClick()
        compose.waitForText(checkNotNull(Words.said(Linked.NoLongerValid)))
        assertNotNull(server.heard.firstOrNull { it.method == "POST" })
    }

    @Test fun a_notice_given_by_the_caller_is_shown_on_the_first_page_and_stays_on_the_form() {
        show(notice = "This device was unlinked")
        compose.onNodeWithText("This device was unlinked").assertIsDisplayed()
        compose.onNodeWithText(Words.PASTE_CARD).performClick()
        compose.waitForText(Words.LOOK)
        compose.onNodeWithText("This device was unlinked").assertIsDisplayed()
    }

    @Test fun a_link_that_arrives_while_the_screen_is_open_is_also_what_the_field_says() {
        // The field kept the first link, and what was looked at was not what it said (7 December 2026).
        server.on("GET", "/health", 200, """{"status":"ok","library":1}""")
        val initial = androidx.compose.runtime.mutableStateOf(link())
        compose.setContent { LeafTheme(dark = false) { LinkScreen("Liseuse", initial.value, null) { _, _, _ -> } } }
        compose.waitForText(Words.LINK_TO_THIS)
        val second = "leaf://127.0.0.1:${server.port}/lier/WXYZ-2345"
        initial.value = second
        compose.waitUntil(15_000) { compose.onAllNodesWithText(second).fetchSemanticsNodes().isNotEmpty() }
    }
}
