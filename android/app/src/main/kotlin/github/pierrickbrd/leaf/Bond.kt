package github.pierrickbrd.leaf

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/**
 * What links this phone to a server: the address, the fingerprint to trust, the name, and the key.
 *
 * The key is the only secret. It is sealed with an AES key that lives in the Android Keystore and
 * cannot leave it, and what is kept in the application's private storage is only its ciphertext:
 * a copy of that file, taken off the phone, opens nothing.
 */
class Bond(context: Context) {
    private val file = context.getSharedPreferences("bond", Context.MODE_PRIVATE)

    val address: String? get() = file.getString("address", null)
    val fingerprint: String get() = file.getString("fingerprint", "").orEmpty()
    val name: String? get() = file.getString("name", null)
    val linked: Boolean get() = address != null && file.contains("key")

    fun key(): String? {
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
    val kindKept: Boolean get() = file.getBoolean("kindKept", false)

    fun keepKind() { if (!kindKept) file.edit().putBoolean("kindKept", true).apply() }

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

    private fun secret(): SecretKey {
        val store = KeyStore.getInstance(PROVIDER).apply { load(null) }
        (store.getKey(ALIAS, null) as? SecretKey)?.let { return it }
        val maker = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, PROVIDER)
        maker.init(
            KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .build(),
        )
        return maker.generateKey()
    }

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
        const val PROVIDER = "AndroidKeyStore"
        const val ALIAS = "leaf-device-key"
        const val TRANSFORM = "AES/GCM/NoPadding"
        const val IV = 12
    }
}
