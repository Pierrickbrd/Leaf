package github.pierrickbrd.leaf

import java.net.URL
import java.security.cert.CertificateException
import java.security.cert.CertificateFactory
import java.security.cert.X509Certificate
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test

/** Trusting one certificate by its fingerprint, and nothing else. */
class PinningTest {
    private val certificate: X509Certificate = javaClass.getResourceAsStream("/pinned-cert.pem")!!.use {
        CertificateFactory.getInstance("X.509").generateCertificate(it) as X509Certificate
    }
    private val pin = Pinning.fingerprint(certificate)

    @Test fun the_fingerprint_is_the_sha256_of_the_der_form_in_lowercase_hex() {
        assertEquals("7275f87a61b2730720833059268a846134dd8901bdc7a2359d4294f3b5ee04b0", pin)
        assertEquals(64, pin.length)
    }

    @Test fun the_pinned_certificate_is_accepted_whatever_it_is_named() {
        Pinning.Pinned(pin).checkServerTrusted(arrayOf(certificate), "RSA")
    }

    @Test fun another_certificate_is_refused_and_so_is_a_prefix_of_the_pin() {
        for (wrong in listOf("0".repeat(64), pin.take(32), "")) {
            try {
                Pinning.Pinned(wrong).checkServerTrusted(arrayOf(certificate), "RSA")
                fail("accepted $wrong")
            } catch (_: CertificateException) { /* refused */ }
        }
    }

    @Test fun an_empty_chain_is_refused() {
        for (chain in listOf(null, emptyArray<X509Certificate>())) {
            try {
                Pinning.Pinned(pin).checkServerTrusted(chain, "RSA")
                fail("accepted an empty chain")
            } catch (_: CertificateException) { /* refused */ }
        }
    }

    @Test fun the_application_presents_no_certificate_and_trusts_no_issuer() {
        val manager = Pinning.Pinned(pin)
        try {
            manager.checkClientTrusted(arrayOf(certificate), "RSA")
            fail("a client certificate was taken")
        } catch (_: CertificateException) { /* refused */ }
        assertEquals(0, manager.acceptedIssuers.size)
    }

    @Test fun a_pinned_https_connection_gets_one_factory_per_pin_and_a_free_hostname() {
        val first = URL("https://leaf.example/").openConnection() as javax.net.ssl.HttpsURLConnection
        val second = URL("https://other.example/").openConnection() as javax.net.ssl.HttpsURLConnection
        Pinning.apply(first, pin)
        Pinning.apply(second, pin)
        assertSame(first.sslSocketFactory, second.sslSocketFactory)
        assertTrue(first.hostnameVerifier.verify("anything", null))
    }

    @Test fun without_a_pin_or_without_tls_the_connection_is_left_alone() {
        val https = URL("https://leaf.example/").openConnection() as javax.net.ssl.HttpsURLConnection
        val before = https.sslSocketFactory
        Pinning.apply(https, "")
        assertSame(before, https.sslSocketFactory)
        val plain = URL("http://127.0.0.1/").openConnection() as java.net.HttpURLConnection
        Pinning.apply(plain, pin)
        assertNotNull(plain)
    }

    @Test fun the_system_judges_with_its_own_trust_manager() {
        assertTrue(Pinning.system().acceptedIssuers.isNotEmpty())
    }

    @Test fun an_address_that_is_no_address_is_an_io_error_whatever_is_wrong_with_it() {
        for (bad in listOf("http://bad host/", "not-absolute", "")) {
            try {
                Pinning.open(bad)
                fail("opened $bad")
            } catch (_: java.io.IOException) { /* said as an I/O error */ }
        }
        assertNotNull(Pinning.open("http://127.0.0.1:1/"))
    }
}
