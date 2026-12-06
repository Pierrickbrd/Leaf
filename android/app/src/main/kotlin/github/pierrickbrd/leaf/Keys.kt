package github.pierrickbrd.leaf

import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import java.security.KeyStore
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey

/** Where the phone's AES keys live: the keys that seal the device key and the fingerprint's password. */
interface KeyVault {
    fun find(alias: String): SecretKey?

    /** A key that cannot leave the vault; [fingerprint] makes it one that only a recognised fingerprint releases, and dies when one is enrolled. */
    fun create(alias: String, fingerprint: Boolean): SecretKey

    fun delete(alias: String)
}

/** The Android Keystore, whose keys are held by the hardware where there is any and cannot be copied off the phone. */
object AndroidVault : KeyVault {
    private const val PROVIDER = "AndroidKeyStore"

    private fun store() = KeyStore.getInstance(PROVIDER).also { it.load(null) }

    override fun find(alias: String): SecretKey? = store().getKey(alias, null) as? SecretKey

    override fun create(alias: String, fingerprint: Boolean): SecretKey {
        val maker = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, PROVIDER)
        val spec = KeyGenParameterSpec.Builder(alias, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
            .setKeySize(256)
        if (fingerprint) {
            spec.setUserAuthenticationRequired(true)
                .setUserAuthenticationParameters(0, KeyProperties.AUTH_BIOMETRIC_STRONG)
                .setInvalidatedByBiometricEnrollment(true)
        }
        maker.init(spec.build())
        return maker.generateKey()
    }

    override fun delete(alias: String) = store().deleteEntry(alias)
}

/** The vault the application uses; a unit test, which has no Keystore, puts its own. */
object Keys {
    @Volatile var vault: KeyVault = AndroidVault
}
