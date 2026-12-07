package github.pierrickbrd.leaf

import java.net.HttpURLConnection
import java.security.MessageDigest
import java.security.cert.CertificateException
import java.security.cert.X509Certificate
import javax.net.ssl.HttpsURLConnection
import javax.net.ssl.SSLContext
import javax.net.ssl.TrustManager
import javax.net.ssl.X509TrustManager

/**
 * Trusting one certificate by its fingerprint, as the desktop does (`desktop/src/Pinning.cpp`).
 *
 * A server Leaf generated the certificate of has one nobody signed, whose name is not the address
 * it is reached at: the system refuses it every time. The link carries the SHA-256 of the DER
 * certificate, and that one certificate is accepted whatever its name, and nothing else is. With
 * no fingerprint, the system judges, as for any public site.
 */
object Pinning {
    /**
     * A connection to [url]. `URL(String)` is deprecated, and `URI(...).toURL()` refuses what it cannot parse with an
     * exception that is not an I/O one: said here as one, so that every caller that already answers « nobody » for a
     * failed connection answers it for an address that is no address.
     */
    fun open(url: String): HttpURLConnection = try {
        java.net.URI(url).toURL().openConnection() as HttpURLConnection
    } catch (e: java.net.URISyntaxException) {
        throw java.io.IOException(e)
    } catch (e: IllegalArgumentException) {
        throw java.io.IOException(e)
    }

    /**
     * One request to a server the link names, begun and let go of the same way whatever it asks: the pinned
     * certificate applied, a certificate that is not the one pinned as [wrongCertificate], and no answer — an address
     * that is none, a connection refused, a timeout — as [nobody]. `Looking` and `Linking` had each their copy of it.
     */
    fun <T> asked(url: String, pin: String, nobody: T, wrongCertificate: T, request: (HttpURLConnection) -> T): T {
        val connection = try {
            open(url)
        } catch (_: java.io.IOException) {
            return nobody
        }
        try {
            apply(connection, pin)
            return request(connection)
        } catch (_: javax.net.ssl.SSLException) {
            return if (pin.isNotEmpty()) wrongCertificate else nobody
        } catch (_: java.io.IOException) {
            return nobody
        } finally {
            connection.disconnect()
        }
    }

    /** 64 lowercase hexadecimal characters: the SHA-256 of the DER form, the whole of it. */
    fun fingerprint(certificate: X509Certificate): String =
        MessageDigest.getInstance("SHA-256").digest(certificate.encoded)
            .joinToString("") { "%02x".format(it) }

    private val factories = java.util.concurrent.ConcurrentHashMap<String, javax.net.ssl.SSLSocketFactory>()

    /** Accepts the server whose certificate is [pin], whatever it is named, and no other. */
    class Pinned(private val pin: String) : X509TrustManager {
        // The whole string, compared whole: never a prefix. Not in constant time: a fingerprint
        // is printed in a link and in the server's log, and is no secret to guess at.
        override fun checkServerTrusted(chain: Array<out X509Certificate>?, authType: String?) {
            val leaf = chain?.firstOrNull() ?: throw CertificateException("no certificate")
            if (fingerprint(leaf) != pin) throw CertificateException("not the pinned certificate")
        }

        override fun checkClientTrusted(chain: Array<out X509Certificate>?, authType: String?) =
            throw CertificateException("this application presents no certificate")

        override fun getAcceptedIssuers(): Array<X509Certificate> = emptyArray()
    }

    /**
     * Makes [connection] trust [pin], or leaves it to the system when [pin] is empty. The name in
     * the certificate is not checked in the pinned case: the fingerprint says which certificate,
     * which is stronger than which name.
     */
    fun apply(connection: HttpURLConnection, pin: String) {
        if (pin.isEmpty() || connection !is HttpsURLConnection) return
        // One factory per fingerprint, kept: the connections of the platform are pooled by the factory
        // they were made with, so one made anew for every request meant a full handshake for every
        // request — and no session to resume — on a screen of thirty covers.
        connection.sslSocketFactory = factories.getOrPut(pin) {
            val context = SSLContext.getInstance("TLSv1.3")
            context.init(null, arrayOf<TrustManager>(Pinned(pin)), null)
            context.socketFactory
        }
        connection.hostnameVerifier = javax.net.ssl.HostnameVerifier { _, _ -> true }
    }
}
