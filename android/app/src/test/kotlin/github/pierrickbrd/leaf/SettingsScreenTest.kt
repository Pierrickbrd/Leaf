package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onLast
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.test.core.app.ApplicationProvider
import kotlinx.coroutines.runBlocking
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The settings: each tab, what it shows of the phone and the library, and what a touch on a line changes. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class SettingsScreenTest {
    @get:Rule val compose = createComposeRule()
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private lateinit var server: LocalServer
    private lateinit var bond: Bond
    private val vault = SoftVault()
    private val real = Keys.vault

    @Before fun start() {
        Keys.vault = vault
        Strings.use(context)
        Releases.reset()
        server = LocalServer()
        bond = Bond(context).also { it.keep(linkTo(server.address), "Liseuse", "k") }
    }

    @After fun stop() {
        server.close()
        Keys.vault = real
        Releases.origin = "https://github.com"
        Releases.reset()
    }

    private val boss = Profile("boss", "Pierrick", "ocre", Kind.Principal, null)
    private val kid = Profile("kid", "Camille", "lagon", Kind.Reader, null)
    private val tight = Profile("tight", "Zoe", "rose", Kind.Restricted, 9)
    private fun seating(active: Profile = boss) = Seating(listOf(boss, kid, tight), active.id, false, false, false, "none")
    private fun api() = Api(FixedWire(server.address))

    private class Spy {
        var theme: ThemeChoice? = null; var who = 0; var add = 0; var seating: Seating? = null; var unlinked = 0
    }

    private val health = """{"status":"ok","version":"1.1.0","library":4}"""
    private val scan = """{"state":"IDLE","finishedAt":1790000000000,"report":{"counts":{"universes":1,"editions":6,"entries":21,"chapters":2,"pages":168,"progressCarried":6,"progressLost":0},""" +
        """"findings":[{"kind":"MISSING_METADATA","total":10,"items":["a","b","c","d","e","f","g","h","i","j"]}]}}"""

    private fun show(
        first: Part, who: Profile = boss, spy: Spy = Spy(), reading: ReadingPrefs = ReadingPrefs(context),
        control: PersonalControls = PersonalControls(null, false, {}, {}, {}, {}),
    ) {
        compose.setContent {
            var part by remember { mutableStateOf(first) }
            LeafTheme(dark = false) {
                SettingsScreen(
                    bond, api(), seating(who), ThemeChoice.System, { spy.theme = it }, part, { part = it }, reading,
                    { spy.who++ }, { spy.add++ }, { spy.seating = it }, { spy.unlinked++ }, control,
                )
            }
        }
    }


    @Test fun the_general_tab_chooses_the_theme_and_the_ways_of_reading_from_sheets() {
        val spy = Spy()
        val reading = ReadingPrefs(context)
        show(Part.General, spy = spy, reading = reading)
        compose.onNodeWithText(Words.SETTINGS_THEME).performClick()
        compose.waitForText(Words.THEME_DARK)
        compose.onNodeWithText(Words.THEME_DARK).performClick()
        assertEquals(ThemeChoice.Dark, spy.theme)
        compose.onNodeWithText(Words.SETTINGS_DIRECTION).performClick()
        compose.waitForText(Words.DIRECTION_RTL)
        compose.onNodeWithText(Words.DIRECTION_RTL).performClick()
        assertEquals(ReadingDirection.RightToLeft, reading.direction)
        compose.onNodeWithText(Words.SETTINGS_FIT).performClick()
        compose.waitForText(Words.FIT_WIDTH)
        compose.onNodeWithText(Words.FIT_WIDTH).performClick()
        assertEquals(PageFit.Width, reading.fit)
        compose.onNodeWithText(Words.SETTINGS_BACKDROP).performClick()
        compose.waitForText(Words.BACKDROP_GREY)
        compose.onNodeWithText(Words.BACKDROP_GREY).performClick()
        assertEquals(Backdrop.Grey, reading.backdrop)
        compose.onNodeWithText(Words.SETTINGS_PAGE_CHANGE).performClick()
        compose.waitForText(Words.CHANGE_FADE)
        compose.onNodeWithText(Words.CHANGE_FADE).performClick()
        assertEquals(PageChange.Fade, reading.change)
        compose.onNodeWithText(Words.SETTINGS_KEEP_AWAKE).performClick()
        assertFalse(reading.keepAwake)
    }

    @Test fun the_language_is_chosen_from_a_sheet_and_kept() {
        show(Part.General)
        compose.onAllNodesWithText(Words.SETTINGS_LANGUAGE).onLast().performClick()
        compose.waitForText("Deutsch")
        compose.onNodeWithText("Deutsch").performClick()
        compose.waitForIdle()
        assertEquals("de", Language.tag(context))
        Language.choose(context, "")
    }

    @Test fun the_principal_sees_every_tab_and_another_profile_only_three() {
        show(Part.General, who = kid)
        compose.onNodeWithText(Words.SETTINGS_PROFILES).assertDoesNotExist()
        compose.onNodeWithText(Words.SETTINGS_DEVICES).assertDoesNotExist()
        compose.onNodeWithText(Words.SETTINGS_LIBRARY).assertIsDisplayed()
    }

    @Test fun a_tab_remembered_from_the_principal_is_not_reachable_by_anyone_else() {
        show(Part.Profiles, who = kid)
        compose.onAllNodesWithText(Words.SETTINGS_LANGUAGE)[0].assertIsDisplayed()
    }

    @Test fun the_profiles_are_listed_added_and_edited_in_a_sheet() {
        val spy = Spy()
        server.on("PATCH", "/profiles/kid", 200, """{"id":"kid","name":"Camille","color":"lagon","kind":"reader"}""")
            .on("GET", "/profiles", 200, """{"profiles":[{"id":"boss","name":"Pierrick","color":"ocre","kind":"principal"}],"active":"boss","kept":false,"choosing":false,"held":false,"code":"none"}""")
        show(Part.Profiles, spy = spy)
        compose.onNodeWithText("Camille").assertIsDisplayed()
        compose.onNodeWithText("Zoe").assertIsDisplayed()
        compose.onNodeWithText(Words.SETTINGS_MANAGED).assertIsDisplayed()
        compose.onNodeWithText("Camille").performClick()
        compose.waitForText(Words.EDIT_PROFILE)
        compose.onNodeWithText(Words.SAVE).performClick()
        compose.waitUntil(15_000) { spy.seating != null }
        compose.onAllNodesWithText(Words.SETTINGS_PROFILES)[0].assertIsDisplayed()
    }

    @Test fun the_devices_tab_lists_the_devices_of_the_library() {
        server.on("/devices", 200, """{"devices":[{"id":"d1","name":"Liseuse","here":true},{"id":"d2","name":"Tablette"}]}""")
        show(Part.Devices)
        compose.waitForText("Tablette")
    }

    @Test fun the_library_tab_says_what_the_server_holds_what_the_scan_found_and_follows_a_scan_asked() {
        server.on("GET", "/health", 200, health).on("GET", "/scan", 200, scan).on("POST", "/scan", 202, "{}")
        show(Part.Library)
        compose.waitForText(Words.SETTINGS_CONNECTED)
        compose.onNodeWithText("1.1.0").assertIsDisplayed()
        compose.onNodeWithText(Words.SETTINGS_CONTENT).assertIsDisplayed()
        compose.onNodeWithText(Words.finding("MISSING_METADATA")).performClick()
        compose.waitForText("h")
        compose.onNodeWithText(Words.andOthers(2)).assertIsDisplayed()
        compose.onNodeWithText(Words.SETTINGS_SCAN).performClick()
        compose.waitUntil(20_000) { server.heard.any { it.method == "POST" && it.path == "/scan" } }
        compose.waitUntil(20_000) { server.heard.count { it.path == "/scan" && it.method == "GET" } >= 3 }
    }

    @Test fun a_library_nobody_answers_for_is_said_unreachable() {
        server.on("/health", 500)
        show(Part.Library)
        compose.waitForText(Words.SETTINGS_UNREACHABLE)
    }

    @Test fun a_server_that_never_scanned_says_so() {
        server.on("GET", "/health", 200, health).on("GET", "/scan", 200, """{"state":"IDLE","finishedAt":null}""")
        show(Part.Library)
        compose.waitForText(Words.SETTINGS_NEVER_SCANNED)
    }

    @Test fun unlinking_asks_the_server_to_forget_the_device_then_forgets_it_here() {
        server.on("GET", "/health", 200, health).on("GET", "/scan", 200, scan).on("DELETE", "/device", 204)
        val spy = Spy()
        show(Part.Library, spy = spy)
        compose.waitForText(Words.SETTINGS_CONNECTED)
        compose.onNodeWithText(Words.SETTINGS_UNLINK).performClick()
        compose.waitUntil(15_000) { spy.unlinked == 1 }
        assertFalse(bond.linked)
        assertTrue(server.heard.any { it.method == "DELETE" && it.path == "/device" })
    }

    @Test fun the_personal_library_is_drawn_in_the_library_tab_when_the_profile_has_one() {
        server.on("/health", 200, health).on("GET", "/scan", 200, scan)
        val control = PersonalControls(Library("personal:boss", true, LibraryState.Locked, "ocre"), false, {}, {}, {}, {})
        show(Part.Library, control = control)
        compose.waitForText(Words.PERSONAL_TITLE)
    }

    @Test fun the_about_tab_says_the_version_and_this_phone_and_the_check_for_a_later_release_is_a_switch() {
        show(Part.About)
        compose.onNodeWithText(Words.SETTINGS_VERSION).assertIsDisplayed()
        compose.onNodeWithText("Liseuse").assertIsDisplayed()
        compose.onNodeWithText(Words.CHECK_UPDATES).performClick()
        assertFalse(Releases.checking)
        compose.onNodeWithText(Words.CHECK_UPDATES).performClick()
        assertTrue(Releases.checking)
    }

    @Test fun a_later_release_is_said_and_a_server_behind_the_application_is_told_how_to_be_updated() {
        val project = "/Pierrickbrd/Leaf/releases"
        server.answer = { exchange ->
            if (exchange.requestURI.path == "$project/latest") server.send(exchange, 302, "", mapOf("Location" to "${server.address}$project/tag/v99.0.0"))
            else server.send(exchange, 404)
        }
        Releases.origin = server.address
        runBlocking { Releases.ask() }
        Releases.heardServer("0.0.1")
        assertNotNull(Releases.newer)
        show(Part.About)
        compose.onNodeWithText(Words.updateAvailable("99.0.0")).assertIsDisplayed()
        compose.onNodeWithText(Words.SERVER_BEHIND).assertIsDisplayed()
        compose.onNodeWithText(Words.SERVER_UPDATE_HOW).assertIsDisplayed()
        compose.onNodeWithText(Words.UPDATE_INSTALL).performClick()
        compose.waitUntil(15_000) { Releases.trouble != null }
    }
}
