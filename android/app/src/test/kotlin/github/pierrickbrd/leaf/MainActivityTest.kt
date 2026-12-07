package github.pierrickbrd.leaf

import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.compose.ui.test.junit4.v2.createEmptyComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.test.core.app.ActivityScenario
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The activity is remade by a change of language, theme or text size, and what it was opened with is read once. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class MainActivityTest {
    @get:Rule val compose = createEmptyComposeRule()
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private lateinit var server: LocalServer
    private val real = Keys.vault
    private var scenario: ActivityScenario<MainActivity>? = null

    @Before fun start() {
        Keys.vault = SoftVault()
        Strings.use(context)
        Session.api = null
        server = LocalServer()
        server.on("GET", "/health", 200, """{"status":"ok","library":1}""")
    }

    @After fun stop() {
        scenario?.close()
        server.close()
        Keys.vault = real
        Session.api = null
    }

    @Test fun a_link_the_application_was_opened_with_is_not_looked_at_again_when_the_activity_is_remade() {
        // The link of a launch long past came back with every remaking and was looked at again, on a code
        // that had been spent (7 December 2026).
        val link = Uri.parse("leaf://127.0.0.1:${server.port}/lier/ABCD-EFGH")
        scenario = ActivityScenario.launch(Intent(context, MainActivity::class.java).setData(link))
        compose.waitUntil(20_000) { server.heard.count { it.path == "/health" } == 1 }
        scenario!!.recreate()
        compose.waitForIdle()
        // Long enough for a second look to have been sent: the page waits a second at least before it answers.
        Thread.sleep(2_500)
        compose.waitForIdle()
        assertEquals(1, server.heard.count { it.path == "/health" })
    }

    @Test fun a_link_not_yet_confirmed_is_still_in_the_field_when_the_activity_is_remade() {
        // The link waiting to be confirmed was dropped by the remaking (a change of language or theme): the page came
        // back at its home with nothing to confirm (7 December 2026).
        val text = "leaf://127.0.0.1:${server.port}/lier/ABCD-EFGH"
        scenario = ActivityScenario.launch(Intent(context, MainActivity::class.java).setData(Uri.parse(text)))
        compose.waitUntil(20_000) { server.heard.count { it.path == "/health" } == 1 }
        scenario!!.recreate()
        compose.waitUntil(10_000) { compose.onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }
        compose.onNodeWithText(text).assertExists()
        Thread.sleep(2_500)
        compose.waitForIdle()
        assertEquals(1, server.heard.count { it.path == "/health" })
    }

    private fun enterPersonalLibrary() {
        Bond(context).keep(linkTo(server.address), "Liseuse", "k")
        server.on("POST", "/libraries/personal/lock", 204).on("GET", "/health", 200, """{"version":"1.1.0"}""")
        scenario = ActivityScenario.launch(MainActivity::class.java)
        compose.waitUntil(20_000) { Session.api != null }
        Session.inPersonal = true
    }

    @Test fun leaving_the_application_for_good_locks_the_personal_library_on_the_server() {
        // A library still unlocked when nobody is in the application any more stays so for thirty minutes.
        enterPersonalLibrary()
        scenario!!.close()
        scenario = null
        compose.waitUntil(20_000) { server.heard.any { it.path == "/libraries/personal/lock" } }
        assertFalse(Session.inPersonal)
    }

    @Test fun turning_the_screen_does_not_lock_it() {
        enterPersonalLibrary()
        scenario!!.recreate()
        compose.waitForIdle()
        Thread.sleep(500)
        assertTrue(Session.inPersonal)
        assertTrue(server.heard.none { it.path == "/libraries/personal/lock" })
    }
}
