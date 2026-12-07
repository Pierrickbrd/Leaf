package github.pierrickbrd.leaf

import com.sun.net.httpserver.HttpsConfigurator
import com.sun.net.httpserver.HttpsServer
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File
import java.net.InetSocketAddress
import java.security.KeyStore
import java.security.cert.X509Certificate
import javax.net.ssl.KeyManagerFactory
import javax.net.ssl.SSLContext

/** The pin against a real server of TLS: the certificate it presents is the one that was pinned, or nothing is said. */
class PinningTlsTest {
    @get:Rule val folder = TemporaryFolder()
    @get:Rule val french = French()
    private lateinit var server: HttpsServer
    private lateinit var pin: String

    @Before fun start() {
        val store = File(folder.root, "server.p12")
        val keytool = File(System.getProperty("java.home"), "bin/keytool").path
        val made = ProcessBuilder(
            keytool, "-genkeypair", "-alias", "leaf", "-keyalg", "RSA", "-keysize", "2048", "-storetype", "PKCS12",
            "-keystore", store.path, "-storepass", "changeit", "-dname", "CN=a-name-that-is-not-the-address", "-validity", "2",
        ).redirectErrorStream(true).start()
        assertEquals(made.inputStream.readBytes().toString(Charsets.UTF_8), 0, made.waitFor())
        val keys = KeyStore.getInstance("PKCS12").also { k -> store.inputStream().use { k.load(it, "changeit".toCharArray()) } }
        pin = Pinning.fingerprint(keys.getCertificate("leaf") as X509Certificate)
        val factory = KeyManagerFactory.getInstance(KeyManagerFactory.getDefaultAlgorithm()).also { it.init(keys, "changeit".toCharArray()) }
        val context = SSLContext.getInstance("TLSv1.3").also { it.init(factory.keyManagers, null, null) }
        server = HttpsServer.create(InetSocketAddress("127.0.0.1", 0), 0)
        server.httpsConfigurator = HttpsConfigurator(context)
        server.createContext("/") { exchange ->
            val body = """{"status":"ok"}""".toByteArray()
            exchange.sendResponseHeaders(200, body.size.toLong())
            exchange.responseBody.use { it.write(body) }
            exchange.close()
        }
        server.start()
    }

    @After fun stop() = server.stop(0)

    private val address get() = "https://127.0.0.1:${server.address.port}"

    @Test fun the_certificate_that_was_pinned_is_trusted_whatever_it_is_named() {
        val reply = Api(FixedWire(address, fingerprint = pin)).call("GET", "/health") as Reply.Answered
        assertEquals(200, reply.status)
    }

    @Test fun another_certificate_is_a_server_that_is_not_the_one_linked() {
        assertEquals(Reply.WrongCertificate, Api(FixedWire(address, fingerprint = "ab".repeat(32))).call("GET", "/health"))
    }

    @Test fun without_a_pin_the_system_judges_and_a_self_made_certificate_does_not_pass() {
        assertEquals(Reply.NobodyAnswers, Api(FixedWire(address)).call("GET", "/health"))
    }

    @Test fun the_same_pin_reuses_one_factory_for_every_connection() {
        val first = Pinning.open("$address/a").also { Pinning.apply(it, pin) } as javax.net.ssl.HttpsURLConnection
        val second = Pinning.open("$address/b").also { Pinning.apply(it, pin) } as javax.net.ssl.HttpsURLConnection
        assertTrue(first.sslSocketFactory === second.sslSocketFactory)
    }
}
