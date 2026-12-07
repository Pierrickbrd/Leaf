package github.pierrickbrd.leaf

import android.content.Context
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

/** The devices tab: this one, who it opens on, the others seen, the name and the link that relates another. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class DevicesSettingsTest {
    @get:Rule val compose = createComposeRule()
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private lateinit var server: LocalServer
    private lateinit var bond: Bond
    private val vault = SoftVault()
    private val real = Keys.vault

    @Before fun start() {
        Keys.vault = vault
        Strings.use(context)
        server = LocalServer()
        bond = Bond(context).also { it.keep(linkTo(server.address), "Liseuse", "k") }
    }

    @After fun stop() {
        server.close()
        Keys.vault = real
    }

    private val boss = Profile("boss", "Pierrick", "ocre", Kind.Principal, null)
    private val seating = Seating(listOf(boss), "boss", true, false, false, "none")

    private fun api() = Api(FixedWire(server.address))

    private fun show(ui: DevicesUi = DevicesUi(), onWho: () -> Unit = {}): DevicesUi {
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) {
                    Column { DevicesPart(api(), bond, seating, ui, onWho) }
                    DevicesSheets(api(), bond, ui)
                }
            }
        }
        return ui
    }


    private val others = """{"devices":[{"id":"d1","name":"Liseuse","seenAt":5,"profile":"boss","kept":true,"here":true},""" +
        """{"id":"d2","name":"Tablette","seenAt":1790000000000,"profile":"boss","kept":true},{"id":"d3","name":"Portable","seenAt":null}]}"""

    @Test fun the_others_are_listed_with_who_they_open_on_and_when_they_were_seen() {
        server.on("/devices", 200, others)
        var who = 0
        show(onWho = { who++ })
        compose.waitForText("Tablette")
        compose.onNodeWithText("Portable").assertIsDisplayed()
        compose.onNodeWithText(Words.DEVICES_AT_OPENING).performClick()
        assertEquals(1, who)
    }

    @Test fun a_list_alone_or_unreadable_is_said_so() {
        server.on("/devices", 200, """{"devices":[{"id":"d1","name":"Liseuse","here":true}]}""")
        show()
        compose.waitForText(Words.DEVICES_NONE_OTHER)
    }

    @Test fun an_unreadable_list_is_said_and_the_computer_is_named_as_the_place_to_manage_them() {
        server.on("/devices", 403)
        show()
        compose.waitForText(Words.DEVICES_UNREADABLE)
        compose.onNodeWithText(Words.DEVICES_ONLY_ON_COMPUTER).assertIsDisplayed()
    }

    @Test fun the_name_is_changed_in_a_sheet_and_kept_on_the_phone() {
        server.on("/devices", 200, others).on("PATCH", "/device", 200, """{"name":"Salon"}""")
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_NAME).performClick()
        compose.waitUntil(10_000) { compose.onAllNodesWithText(Words.DEVICES_RENAME_TITLE).fetchSemanticsNodes().isNotEmpty() }
        compose.onNode(hasSetTextAction()).performTextClearance()
        compose.onNode(hasSetTextAction()).performTextInput("Salon")
        compose.onNodeWithText(Words.DEVICES_RENAME).performClick()
        compose.waitUntil(10_000) { bond.name == "Salon" }
    }

    private fun renameRefused(status: Int, body: String, words: String) {
        server.on("/devices", 200, others).on("PATCH", "/device", status, body)
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_NAME).performClick()
        compose.waitForText(Words.DEVICES_RENAME_TITLE)
        compose.onNode(hasSetTextAction()).performTextInput(" bis")
        compose.onNodeWithText(Words.DEVICES_RENAME).performClick()
        compose.waitForText(words)
        compose.onNodeWithText(Words.CANCEL).performClick()
    }

    @Test fun a_name_taken_is_said() = renameRefused(409, """{"error":"name","name":"Portable"}""", Words.DEVICES_NAME_TAKEN)

    @Test fun a_name_that_is_invalid_is_said() = renameRefused(400, "{}", Words.DEVICES_NAME_INVALID)

    @Test fun a_rename_the_server_leaves_to_the_computer_is_said() = renameRefused(403, "{}", Words.DEVICES_ONLY_THE_COMPUTER)

    private fun issued(seconds: Long = 60) =
        """{"id":"c1","code":"ABCDEFGH","link":"leaf://h/lier/ABCDEFGH","expiresAt":${System.currentTimeMillis() + seconds * 1000},"localNetwork":true}"""

    @Test fun a_link_is_offered_as_a_qr_code_followed_and_withdrawn_when_the_sheet_closes() {
        server.on("/devices", 200, others).on("POST", "/link/codes", 201, issued())
            .on("GET", "/link/codes/c1", 200, """{"state":"waiting"}""").on("DELETE", "/link/codes/c1", 204)
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER).performClick()
        compose.waitForText(Words.DEVICES_LINK_INTRO)
        compose.onNodeWithText(Words.DEVICES_LINK_SAME_NETWORK).assertIsDisplayed()
        compose.onNodeWithText(Words.DEVICES_LINK_COPY).performClick()
        compose.waitForText(Words.DEVICES_LINK_COPIED)
        compose.onNodeWithText(Words.CLOSE).performClick()
        compose.waitUntil(10_000) { server.heard.any { it.method == "DELETE" } }
    }

    @Test fun a_device_that_took_the_code_is_named_and_another_can_be_offered() {
        server.on("/devices", 200, others).on("POST", "/link/codes", 201, issued())
            .on("GET", "/link/codes/c1", 200, """{"state":"served","name":"Tablette 2"}""")
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER).performClick()
        compose.waitForText(Words.devicesLinked("Tablette 2"))
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER_ONE).performClick()
        compose.waitForText(Words.devicesLinked("Tablette 2"))
        assertTrue(server.heard.count { it.method == "POST" } >= 2)
    }

    @Test fun a_code_that_is_gone_is_said_expired_and_can_be_asked_again() {
        server.on("/devices", 200, others).on("POST", "/link/codes", 201, issued())
            .on("GET", "/link/codes/c1", 404)
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER).performClick()
        compose.waitForText(Words.DEVICES_LINK_EXPIRED)
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER_ONE).performClick()
    }

    @Test fun a_server_that_cannot_be_reached_from_a_phone_or_refuses_is_said() {
        server.on("/devices", 200, others).on("POST", "/link/codes", 409, """{"error":"unreachable"}""")
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER).performClick()
        compose.waitForText(Words.DEVICES_LINK_ONLY_HERE)
    }

    @Test fun a_refused_code_and_a_failing_server_are_said() {
        server.on("/devices", 200, others).on("POST", "/link/codes", 403, "{}")
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER).performClick()
        compose.waitForText(Words.DEVICES_LINK_REFUSED)
    }

    @Test fun a_code_that_runs_out_is_said_expired() {
        server.on("/devices", 200, others).on("POST", "/link/codes", 201, issued(seconds = 1))
            .on("GET", "/link/codes/c1", 200, """{"state":"waiting"}""").on("DELETE", "/link/codes/c1", 204)
        show()
        compose.waitForText("Tablette")
        compose.onNodeWithText(Words.DEVICES_LINK_ANOTHER).performClick()
        compose.waitForText(Words.DEVICES_LINK_EXPIRED)
    }
}
