package github.pierrickbrd.leaf

import javax.crypto.KeyGenerator
import javax.crypto.SecretKey

/** A vault in memory: the JVM has no Keystore, and what is tested is what Leaf does with the keys. */
class SoftVault : KeyVault {
    val keys = mutableMapOf<String, SecretKey>()
    val madeForFingerprint = mutableListOf<String>()

    override fun find(alias: String): SecretKey? = keys[alias]

    override fun create(alias: String, fingerprint: Boolean): SecretKey {
        if (fingerprint) madeForFingerprint += alias
        return KeyGenerator.getInstance("AES").also { it.init(256) }.generateKey().also { keys[alias] = it }
    }

    override fun delete(alias: String) { keys.remove(alias) }
}
