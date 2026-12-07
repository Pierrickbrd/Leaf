package github.pierrickbrd.leaf

import android.content.Context
import android.content.Intent
import android.content.pm.PackageInstaller
import androidx.test.core.app.ApplicationProvider
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import java.security.MessageDigest

/** The later release: asked for once, taken from beside its tag, and handed to the system's installer only if it is the one listed. */
@RunWith(RobolectricTestRunner::class)
class ReleasesTest {
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private lateinit var server: LocalServer
    private val project = "/Pierrickbrd/Leaf/releases"
    private val apk = "the application".toByteArray()
    private val name = Versions.apk("99.0.0")

    private fun sha(bytes: ByteArray) = MessageDigest.getInstance("SHA-256").digest(bytes).joinToString("") { "%02x".format(it) }

    @Before fun start() {
        Strings.use(context)
        Releases.reset()
        server = LocalServer()
        Releases.origin = server.address
    }

    @After fun stop() {
        server.close()
        Releases.origin = "https://github.com"
        Releases.reset()
    }

    /** What GitHub does: the latest address redirects to a tag, whose files are listed under `download`. */
    private fun publish(location: String = "$project/tag/v99.0.0", listing: String = "${sha(apk)}  $name\n", file: ByteArray = apk, status: Int = 200) {
        server.answer = { exchange ->
            val path = exchange.requestURI.path
            when {
                path == "$project/latest" -> server.send(exchange, 302, "", mapOf("Location" to if (location.startsWith("/")) server.address + location else location))
                path.endsWith("/SHA256SUMS") -> server.send(exchange, status, listing)
                path.endsWith(name) -> {
                    exchange.sendResponseHeaders(status, if (file.isEmpty()) -1 else file.size.toLong())
                    if (file.isNotEmpty()) exchange.responseBody.use { it.write(file) }
                    exchange.close()
                }
                else -> server.send(exchange, 404)
            }
        }
    }

    @Test fun a_later_release_is_found_once_by_the_redirect_of_the_latest_address() = runBlocking {
        publish()
        Releases.ask()
        assertEquals("99.0.0", Releases.newer)
        Releases.ask()
        assertEquals(1, server.heard.count { it.path == "$project/latest" })
    }

    @Test fun nothing_is_offered_for_an_older_release_a_stranger_or_no_answer() = runBlocking {
        publish(location = "$project/tag/v0.0.1")
        Releases.ask()
        assertNull(Releases.newer)
        Releases.reset(); publish(location = "https://elsewhere.example/tag/v99.0.0")
        Releases.ask()
        assertNull(Releases.newer)
        Releases.reset(); server.answer = { server.send(it, 404) }
        Releases.ask()
        assertNull(Releases.newer)
        Releases.reset(); Releases.origin = "http://127.0.0.1:1"
        Releases.ask()
        assertNull(Releases.newer)
    }

    @Test fun the_switch_is_kept_and_turning_it_off_forgets_what_was_found() = runBlocking {
        Releases.keep(context)
        publish()
        Releases.ask()
        assertNotNull(Releases.newer)
        Releases.check(false)
        assertNull(Releases.newer)
        assertFalse(Releases.checking)
        Releases.ask()
        assertEquals(1, server.heard.count { it.path == "$project/latest" })
        Releases.check(false)
        Releases.reset()
        Releases.keep(context)
        assertFalse(Releases.checking)
        Releases.check(true)
        assertTrue(Releases.checking)
    }

    @Test fun a_server_older_than_the_application_is_behind() {
        Releases.heardServer("0.0.1")
        assertTrue(Releases.behind)
        Releases.heardServer(null)
        assertFalse(Releases.behind)
    }

    @Test fun without_the_right_to_install_the_settings_are_opened_and_nothing_is_downloaded() = runBlocking {
        publish()
        Releases.ask()
        shadowOf(context.packageManager).setCanRequestPackageInstalls(false)
        Releases.install(context)
        assertEquals(Words.UPDATE_ALLOW, Releases.trouble)
        assertEquals(0, server.heard.count { it.path.endsWith(name) })
        assertNotNull(shadowOf(context as android.app.Application).nextStartedActivity)
    }

    @Test fun a_file_that_is_the_one_listed_is_handed_to_the_installer() = runBlocking {
        publish()
        Releases.ask()
        shadowOf(context.packageManager).setCanRequestPackageInstalls(true)
        Releases.install(context)
        assertNull(Releases.trouble)
        assertFalse(Releases.busy)
        assertEquals(1, context.packageManager.packageInstaller.allSessions.size)
    }

    @Test fun a_file_that_is_not_the_one_listed_is_never_handed_on() = runBlocking {
        publish(file = "another file".toByteArray())
        Releases.ask()
        shadowOf(context.packageManager).setCanRequestPackageInstalls(true)
        Releases.install(context)
        assertEquals(Words.UPDATE_UNVERIFIED, Releases.trouble)
        assertEquals(0, context.packageManager.packageInstaller.allSessions.size)
    }

    @Test fun a_release_that_does_not_list_its_file_is_unverified_and_a_failing_server_is_said() = runBlocking {
        publish(listing = "")
        Releases.ask()
        shadowOf(context.packageManager).setCanRequestPackageInstalls(true)
        Releases.install(context)
        assertEquals(Words.UPDATE_UNVERIFIED, Releases.trouble)
        publish(status = 500)
        Releases.install(context)
        assertTrue(Releases.trouble!!.contains("500"))
    }

    @Test fun nothing_is_installed_when_nothing_was_found() = runBlocking {
        Releases.install(context)
        assertNull(Releases.trouble)
    }

    @Test fun the_installers_answer_asks_the_person_or_says_why_it_did_not_install() {
        val receiver = UpdateResult()
        val ask = Intent("ask")
        receiver.onReceive(context, Intent().putExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_PENDING_USER_ACTION).putExtra(Intent.EXTRA_INTENT, ask))
        assertNotNull(shadowOf(context as android.app.Application).nextStartedActivity)
        receiver.onReceive(context, Intent().putExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_SUCCESS))
        assertNull(Releases.trouble)
        receiver.onReceive(context, Intent().putExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE).putExtra(PackageInstaller.EXTRA_STATUS_MESSAGE, "blocked"))
        assertEquals(Words.updateRefused("blocked"), Releases.trouble)
        receiver.onReceive(context, Intent())
        assertEquals(Words.updateRefused("?"), Releases.trouble)
        Releases.answered(null)
        assertNull(Releases.trouble)
    }

    @Test fun leaving_while_the_file_comes_is_no_failure_to_say() = runBlocking {
        // The settings were left during the download: the cancellation was caught with the rest and said
        // « échec », on a screen nobody was looking at any more (7 December 2026).
        publish()
        Releases.ask()
        shadowOf(context.packageManager).setCanRequestPackageInstalls(true)
        val slow = server.answer
        server.answer = { exchange ->
            if (exchange.requestURI.path.endsWith(name)) Thread.sleep(1_000)
            slow(exchange)
        }
        val installing = launch(kotlinx.coroutines.Dispatchers.Default) { Releases.install(context) }
        while (server.heard.none { it.path.endsWith(name) }) kotlinx.coroutines.delay(10)
        installing.cancelAndJoin()
        assertNull(Releases.trouble)
        assertFalse(Releases.busy)
        assertEquals(0, context.packageManager.packageInstaller.allSessions.size)
    }

    @Test fun a_switch_turned_off_and_on_asks_again_in_the_same_run() = runBlocking {
        publish()
        Releases.ask()
        Releases.check(false)
        Releases.check(true)
        Releases.ask()
        assertEquals(2, server.heard.count { it.path == "$project/latest" })
        assertEquals("99.0.0", Releases.newer)
    }

    @Test fun the_switch_of_the_settings_asks_at_once_when_it_is_turned_on() = runBlocking {
        // Turned on at the launch it was off at, the answer waited for the next launch (7 December 2026).
        publish()
        Releases.check(false)
        turnCheck(this, true)
        kotlinx.coroutines.withTimeout(10_000) { while (Releases.newer == null) kotlinx.coroutines.delay(10) }
        assertEquals("99.0.0", Releases.newer)
    }
}
