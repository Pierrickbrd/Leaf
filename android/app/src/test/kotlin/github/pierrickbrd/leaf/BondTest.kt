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

/** The link between the phone and its server: what is kept, and that the key is kept sealed. */
@RunWith(RobolectricTestRunner::class)
class BondTest {
    private val context: Context get() = ApplicationProvider.getApplicationContext()
    private val vault = SoftVault()
    private val real = Keys.vault

    @Before fun put_the_vault() { Keys.vault = vault }
    @After fun put_it_back() { Keys.vault = real }

    private fun link() = Link("https://leaf.example", "leaf.example", 443, "code", "ab12")

    @Test fun a_fresh_phone_is_not_linked() {
        val bond = Bond(context)
        assertFalse(bond.linked)
        assertNull(bond.address)
        assertNull(bond.key())
        assertEquals("", bond.fingerprint)
        assertFalse(bond.kindKept)
    }

    @Test fun what_is_kept_is_read_back_and_the_key_is_not_kept_in_clear() {
        val bond = Bond(context)
        bond.keep(link(), "Salon", "secret-key")
        assertTrue(bond.linked)
        assertEquals("https://leaf.example", bond.address)
        assertEquals("ab12", bond.fingerprint)
        assertEquals("Salon", bond.name)
        assertEquals("secret-key", bond.key())
        assertTrue(bond.kindKept)
        val stored = context.getSharedPreferences("bond", Context.MODE_PRIVATE).getString("key", "")!!
        assertFalse(stored.contains("secret-key"))
        assertEquals(1, vault.keys.size)
    }

    @Test fun the_name_is_replaced_and_the_kind_is_kept_once() {
        val bond = Bond(context)
        bond.keep(link(), "Salon", "k")
        bond.rename("Chambre")
        assertEquals("Chambre", Bond(context).name)
        bond.forget()
        assertFalse(bond.kindKept)
        bond.keepKind()
        assertTrue(bond.kindKept)
        bond.keepKind()
        assertTrue(bond.kindKept)
    }

    @Test fun forgetting_empties_the_link() {
        val bond = Bond(context)
        bond.keep(link(), "Salon", "k")
        bond.forget()
        assertFalse(bond.linked)
        assertNull(bond.key())
    }

    @Test fun a_key_the_vault_lost_leaves_the_phone_to_be_linked_again() {
        val bond = Bond(context)
        bond.keep(link(), "Salon", "k")
        vault.keys.clear()
        assertNull(bond.key())
        assertFalse(bond.linked)
    }
}
