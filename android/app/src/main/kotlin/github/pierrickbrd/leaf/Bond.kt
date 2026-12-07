package github.pierrickbrd.leaf

import android.content.Context
import android.util.Base64
import javax.crypto.Cipher
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/** What a request needs of the link: where to send it, whom to trust there, and the key to send. */
interface Wire {
    val address: String?
    val fingerprint: String
    val kindKept: Boolean
    fun key(): String?
    fun keepKind()
}

/**
 * What links this phone to a server: the address, the fingerprint to trust, the name, and the key.
 *
 * The key is the only secret. It is sealed with an AES key that lives in the Android Keystore and
 * cannot leave it, and what is kept in the application's private storage is only its ciphertext:
 * a copy of that file, taken off the phone, opens nothing.
 */
class Bond(context: Context) : Wire {
    private val file = context.getSharedPreferences("bond", Context.MODE_PRIVATE)

    override val address: String? get() = file.getString("address", null)
    override val fingerprint: String get() = file.getString("fingerprint", "").orEmpty()
    val name: String? get() = file.getString("name", null)
    /**
     * Whether a server is linked *and* its key can still be read. A key the Keystore lost leaves the ciphertext in place:
     * counted as linked on its presence, the phone started on a server it could not speak to and said « unreachable » for
     * good, where it is said to link again (7 December 2026).
     */
    val linked: Boolean get() = address != null && key() != null

    override fun key(): String? {
        val sealed = file.getString("key", null) ?: return null
        return try {
            open(sealed)
        } catch (_: Exception) {
            // The Keystore lost its key (a restored backup, a changed lock screen): the
            // ciphertext is now unreadable and the phone has to be linked again.
            null
        }
    }

    /**
     * Whether the server has the word « phone » for this device. A link made now says it in the request that
     * makes it; one made before the server had the word has not, and says it with `X-Leaf-Kind` on each
     * request until the server has answered one.
     */
    override val kindKept: Boolean get() = file.getBoolean("kindKept", false)

    override fun keepKind() { if (!kindKept) file.edit().putBoolean("kindKept", true).apply() }

    fun keep(link: Link, name: String, key: String) {
        file.edit()
            .putBoolean("kindKept", true)
            .putString("address", link.address)
            .putString("fingerprint", link.fingerprint)
            .putString("name", name)
            .putString("key", seal(key))
            .apply()
    }

    /** The name the server now keeps for this device. */
    fun rename(name: String) { file.edit().putString("name", name).apply() }

    fun forget() {
        file.edit().clear().apply()
    }

    private fun secret(): SecretKey = Keys.vault.find(ALIAS) ?: Keys.vault.create(ALIAS, fingerprint = false)

    private fun seal(clear: String): String {
        val cipher = Cipher.getInstance(TRANSFORM).apply { init(Cipher.ENCRYPT_MODE, secret()) }
        val body = cipher.doFinal(clear.toByteArray(Charsets.UTF_8))
        return Base64.encodeToString(cipher.iv + body, Base64.NO_WRAP)
    }

    private fun open(sealed: String): String {
        val bytes = Base64.decode(sealed, Base64.NO_WRAP)
        val cipher = Cipher.getInstance(TRANSFORM).apply {
            init(Cipher.DECRYPT_MODE, secret(), GCMParameterSpec(128, bytes, 0, IV))
        }
        return cipher.doFinal(bytes, IV, bytes.size - IV).toString(Charsets.UTF_8)
    }

    private companion object {
        const val ALIAS = "leaf-device-key"
        const val TRANSFORM = "AES/GCM/NoPadding"
        const val IV = 12
    }
}
