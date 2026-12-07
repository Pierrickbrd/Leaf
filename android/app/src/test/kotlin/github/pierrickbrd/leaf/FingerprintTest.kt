package github.pierrickbrd.leaf

import android.content.Context
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

/** What is kept for the fingerprint, and what is emptied when it cannot be used. The prompt itself is the phone's. */
@RunWith(RobolectricTestRunner::class)
class FingerprintTest {
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private val vault = SoftVault()
    private val real = Keys.vault

    @Before fun put_the_vault() { Keys.vault = vault }
    @After fun put_it_back() { Keys.vault = real }

    private fun kept() = context.getSharedPreferences("fingerprint", Context.MODE_PRIVATE)

    @Test fun nothing_is_set_up_on_a_fresh_phone() {
        assertNull(Fingerprint(context).owner)
    }

    @Test fun opening_with_nothing_kept_fails_and_empties_the_place() {
        var failed = false
        Fingerprint(context).open(context, "t", "c", failed = { failed = true }, got = { error("no password") })
        assertTrue(failed)
        assertNull(Fingerprint(context).owner)
    }

    @Test fun opening_when_the_key_is_gone_fails_and_empties_the_place() {
        kept().edit().putString("owner", "p").putString("iv", "AAAAAAAAAAAAAAAA").putString("sealed", "AAAA").commit()
        var failed = false
        Fingerprint(context).open(context, "t", "c", failed = { failed = true }, got = { error("no password") })
        assertTrue(failed)
        assertNull(Fingerprint(context).owner)
    }

    @Test fun an_iv_that_cannot_open_the_cipher_fails_without_emptying_the_place() {
        vault.create("leaf-personal-library", fingerprint = true)
        kept().edit().putString("owner", "p").putString("iv", "").putString("sealed", "AAAA").commit()
        var failed = false
        Fingerprint(context).open(context, "t", "c", failed = { failed = true }, got = { error("no password") })
        assertTrue(failed)
        assertEquals("p", Fingerprint(context).owner)
    }

    @Test fun clearing_forgets_the_owner_and_the_key() {
        vault.create("leaf-personal-library", fingerprint = true)
        kept().edit().putString("owner", "p").commit()
        Fingerprint(context).clear()
        assertNull(Fingerprint(context).owner)
        assertFalse(vault.keys.containsKey("leaf-personal-library"))
    }

    @Test fun enabling_asks_for_a_key_that_only_a_fingerprint_releases() {
        // The prompt does not exist on the JVM and refuses: what is checked is that the key was made for it.
        var done: Boolean? = null
        try {
            Fingerprint(context).enable(context, "p", "pw", "t", "c") { done = it }
        } catch (_: Throwable) { /* the phone's prompt is not here */ }
        assertEquals(listOf("leaf-personal-library"), vault.madeForFingerprint)
        assertTrue(done != true)
    }

    // The phone's prompt is replaced by one that says what the person did: laid a finger (the cipher is handed on) or refused.
    private val laid: Asker = { _, cipher, _, _, _, then -> then(cipher) }
    private val refused: Asker = { _, _, _, _, onFail, _ -> onFail() }

    @Test fun a_prompt_the_person_refuses_empties_the_place_the_new_key_was_made_in() {
        kept().edit().putString("owner", "old").putString("iv", "AAAA").putString("sealed", "AAAA").commit()
        var done: Boolean? = null
        Fingerprint(context, refused).enable(context, "p", "pw", "t", "c") { done = it }
        assertEquals(false, done)
        assertNull(Fingerprint(context).owner)
        assertFalse(vault.keys.containsKey("leaf-personal-library"))
    }

    @Test fun a_fingerprint_laid_seals_the_password_and_opens_it_again() {
        var done: Boolean? = null
        val print = Fingerprint(context, laid)
        print.enable(context, "p", "the password", "t", "c") { done = it }
        assertEquals(true, done)
        assertEquals("p", print.owner)
        var got: String? = null
        print.open(context, "t", "c", failed = { error("failed") }) { got = it }
        assertEquals("the password", got)
    }

    @Test fun a_key_that_does_not_open_what_is_kept_empties_the_place_for_good() {
        Fingerprint(context, laid).enable(context, "p", "pw", "t", "c") {}
        // Another profile took the key's place over: the sealed text is no longer the one this key opens.
        vault.create("leaf-personal-library", fingerprint = true)
        var failed = false
        Fingerprint(context, laid).open(context, "t", "c", failed = { failed = true }) { error("opened") }
        assertTrue(failed)
        assertNull(Fingerprint(context).owner)
    }

    @Test fun what_is_kept_but_not_base64_is_a_failure_and_not_a_crash() {
        kept().edit().putString("owner", "p").putString("iv", "***").putString("sealed", "***").commit()
        var failed = false
        Fingerprint(context, laid).open(context, "t", "c", failed = { failed = true }) { error("opened") }
        assertTrue(failed)
    }
}
