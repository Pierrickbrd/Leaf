package github.pierrickbrd.leaf

import android.content.Context
import android.hardware.biometrics.BiometricManager
import android.hardware.biometrics.BiometricPrompt
import android.os.CancellationSignal
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyPermanentlyInvalidatedException
import android.security.keystore.KeyProperties
import android.util.Base64
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/**
 * Opening the personal library with a fingerprint, for one profile on this phone and no more.
 *
 * What is kept is the password, sealed under a key of the phone's keystore that only a recognised
 * fingerprint releases and that dies when a fingerprint is added or removed. The server knows
 * nothing of it: it is still given the password. There is **one** place: Android does not say
 * which of the fingerprints enrolled on the phone was laid, so two profiles could not each have
 * "their own", and the second to turn it on takes it over from the first.
 */
class Fingerprint(context: Context) {
    private val app = context.applicationContext
    private val file = app.getSharedPreferences("fingerprint", Context.MODE_PRIVATE)

    /** The profile whose library the fingerprint opens, if any is set up. */
    val owner: String? get() = file.getString("owner", null)

    /** Whether the phone has a strong fingerprint (or face) enrolled that an application may ask for. */
    fun available(): Boolean =
        app.getSystemService(BiometricManager::class.java)
            .canAuthenticate(BiometricManager.Authenticators.BIOMETRIC_STRONG) == BiometricManager.BIOMETRIC_SUCCESS

    fun clear() {
        file.edit().clear().apply()
        forgetKey()
    }

    /** Seals [password] for [profileId], after a fingerprint; [done] says whether it was kept. */
    fun enable(context: Context, profileId: String, password: String, title: String, cancel: String, done: (Boolean) -> Unit) {
        val cipher = try {
            forgetKey()
            Cipher.getInstance(TRANSFORM).also { it.init(Cipher.ENCRYPT_MODE, newKey()) }
        } catch (_: Exception) { return done(false) }
        ask(context, cipher, title, cancel, onFail = { done(false) }) { sealed ->
            try {
                val bytes = sealed.doFinal(password.toByteArray(Charsets.UTF_8))
                file.edit().putString("owner", profileId)
                    .putString("iv", Base64.encodeToString(sealed.iv, Base64.NO_WRAP))
                    .putString("sealed", Base64.encodeToString(bytes, Base64.NO_WRAP)).apply()
                done(true)
            } catch (_: Exception) { done(false) }
        }
    }

    /** The password, after a fingerprint; [failed] when it cannot be given (and the place is emptied if it never will be). */
    fun open(context: Context, title: String, cancel: String, failed: () -> Unit, got: (String) -> Unit) {
        val iv = file.getString("iv", null)?.let { Base64.decode(it, Base64.NO_WRAP) }
        val sealed = file.getString("sealed", null)?.let { Base64.decode(it, Base64.NO_WRAP) }
        if (iv == null || sealed == null) { clear(); return failed() }
        val cipher = try {
            val key = keystore().getKey(ALIAS, null) as? SecretKey ?: run { clear(); return failed() }
            Cipher.getInstance(TRANSFORM).also { it.init(Cipher.DECRYPT_MODE, key, GCMParameterSpec(128, iv)) }
        } catch (_: KeyPermanentlyInvalidatedException) {
            // A fingerprint was added or removed: the key is gone for good, and the password is asked again.
            clear(); return failed()
        } catch (_: Exception) { return failed() }
        ask(context, cipher, title, cancel, onFail = failed) { opened ->
            try { got(String(opened.doFinal(sealed), Charsets.UTF_8)) } catch (_: Exception) { failed() }
        }
    }

    private fun ask(context: Context, cipher: Cipher, title: String, cancel: String, onFail: () -> Unit, then: (Cipher) -> Unit) {
        val executor = context.mainExecutor
        val prompt = BiometricPrompt.Builder(context)
            .setTitle(title)
            .setAllowedAuthenticators(BiometricManager.Authenticators.BIOMETRIC_STRONG)
            .setNegativeButton(cancel, executor) { _, _ -> onFail() }
            .build()
        prompt.authenticate(
            BiometricPrompt.CryptoObject(cipher), CancellationSignal(), executor,
            object : BiometricPrompt.AuthenticationCallback() {
                override fun onAuthenticationSucceeded(result: BiometricPrompt.AuthenticationResult) {
                    result.cryptoObject?.cipher?.let(then) ?: onFail()
                }
                override fun onAuthenticationError(errorCode: Int, errString: CharSequence?) = onFail()
            },
        )
    }

    private fun forgetKey() {
        try { keystore().deleteEntry(ALIAS) } catch (_: Exception) { /* nothing to delete */ }
    }

    private fun keystore() = KeyStore.getInstance("AndroidKeyStore").also { it.load(null) }

    private fun newKey(): SecretKey {
        val generator = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore")
        generator.init(
            KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .setUserAuthenticationRequired(true)
                .setUserAuthenticationParameters(0, KeyProperties.AUTH_BIOMETRIC_STRONG)
                .setInvalidatedByBiometricEnrollment(true)
                .build(),
        )
        return generator.generateKey()
    }

    private companion object {
        const val ALIAS = "leaf-personal-library"
        const val TRANSFORM = "AES/GCM/NoPadding"
    }
}
