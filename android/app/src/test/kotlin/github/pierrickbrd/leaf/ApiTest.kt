package github.pierrickbrd.leaf

import com.sun.net.httpserver.HttpExchange
import com.sun.net.httpserver.HttpServer
import org.json.JSONObject
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import java.net.InetSocketAddress

/** The calls of a linked device, against a server of the machine's own: what goes out, and what is made of what comes back. */
class ApiTest {
    @get:Rule val french = French()

    private class Link(override var address: String?, override val fingerprint: String = "", var key: String? = "the-key") : Wire {
        override var kindKept = true
        override fun key() = key
        override fun keepKind() { kindKept = true }
    }

    /** What the server last heard. */
    private class Heard(val method: String, val path: String, val headers: Map<String, String>, val body: String)

    private lateinit var server: HttpServer
    private var heard: Heard? = null
    private var answer: (HttpExchange) -> Unit = { it.sendResponseHeaders(204, -1) }

    private fun send(exchange: HttpExchange, status: Int, body: ByteArray = ByteArray(0), headers: Map<String, String> = emptyMap()) {
        headers.forEach { (k, v) -> exchange.responseHeaders.add(k, v) }
        exchange.sendResponseHeaders(status, if (body.isEmpty()) -1 else body.size.toLong())
        if (body.isNotEmpty()) exchange.responseBody.use { it.write(body) }
        exchange.close()
    }

    @Before fun start() {
        server = HttpServer.create(InetSocketAddress("127.0.0.1", 0), 0)
        server.createContext("/") { exchange ->
            heard = Heard(
                exchange.requestMethod, exchange.requestURI.path,
                exchange.requestHeaders.entries.associate { it.key.lowercase() to it.value.first() },
                exchange.requestBody.readBytes().toString(Charsets.UTF_8),
            )
            answer(exchange)
        }
        server.start()
    }

    @After fun stop() { server.stop(0) }

    private fun api(link: Link = Link("http://127.0.0.1:${server.address.port}")) = Api(link)

    @Test fun a_device_that_is_not_linked_asks_nobody() {
        assertEquals(Reply.NobodyAnswers, api(Link(null)).call("GET", "/series"))
        assertEquals(Reply.NobodyAnswers, api(Link("http://127.0.0.1:${server.address.port}", key = null)).call("GET", "/series"))
        assertNull(api(Link(null)).image("/entries/a/cover"))
        assertNull(heard)
    }

    @Test fun the_key_and_what_is_wanted_go_out_as_headers_and_the_answer_comes_back_whole() {
        answer = { send(it, 200, """{"a":1}""".toByteArray(), mapOf("Retry-After" to " 7 ")) }
        val reply = api().call("GET", "/series") as Reply.Answered
        assertEquals(200, reply.status)
        assertEquals("""{"a":1}""", reply.body)
        assertEquals(7, reply.retryAfter)
        assertEquals("the-key", heard!!.headers["x-leaf-key"])
        assertEquals("application/json", heard!!.headers["accept"])
        assertNull("the common library is not named", heard!!.headers["x-leaf-library"])
        assertTrue(reply.landed)
    }

    @Test fun the_library_on_screen_is_named_and_a_write_kept_waiting_names_the_one_it_was_made_in() {
        val calling = api().also { it.library = "personal:p1" }
        calling.call("GET", "/series")
        assertEquals("personal:p1", heard!!.headers["x-leaf-library"])
        calling.call("GET", "/series", library = "personal:p2")
        assertEquals("personal:p2", heard!!.headers["x-leaf-library"])
        calling.call("GET", "/series", library = null)
        assertNull(heard!!.headers["x-leaf-library"])
    }

    @Test fun a_body_goes_out_as_json() {
        api().call("POST", "/profiles", JSONObject().put("name", "Camille"))
        assertEquals("POST", heard!!.method)
        assertEquals("""{"name":"Camille"}""", heard!!.body)
        assertEquals("application/json", heard!!.headers["content-type"])
    }

    @Test fun a_refusal_is_read_from_the_error_stream_and_does_not_land() {
        answer = { send(it, 404, """{"error":"not found"}""".toByteArray()) }
        val reply = api().call("GET", "/series/x") as Reply.Answered
        assertEquals(404, reply.status)
        assertEquals("""{"error":"not found"}""", reply.body)
        assertFalse(reply.landed)
        assertNull(reply.retryAfter)
    }

    @Test fun a_server_of_another_api_is_not_read() {
        answer = { send(it, 200, "{}".toByteArray(), mapOf("Leaf-Api" to "2")) }
        assertEquals(Reply.OtherApi(2), api().call("GET", "/series"))
        // Even a refusal: the first thing asked may be refused, and says nothing of this contract.
        answer = { send(it, 403, "{}".toByteArray(), mapOf("Leaf-Api" to "9")) }
        assertEquals(Reply.OtherApi(9), api().call("GET", "/series"))
        answer = { send(it, 200, "{}".toByteArray(), mapOf("Leaf-Api" to "${Api.VERSION}")) }
        assertTrue(api().call("GET", "/series") is Reply.Answered)
        // A header that is not a number says nothing, and is read as a server that predates it.
        answer = { send(it, 200, "{}".toByteArray(), mapOf("Leaf-Api" to "x")) }
        assertTrue(api().call("GET", "/series") is Reply.Answered)
    }

    @Test fun only_the_server_not_knowing_the_key_unlinks() {
        var unlinked = 0
        val calling = api().also { it.keyUnknown = { unlinked++ } }
        answer = { send(it, 403, """{"error":"unknown key"}""".toByteArray()) }
        calling.call("GET", "/series")
        assertEquals(1, unlinked)
        answer = { send(it, 403, """{"error":"read-only key"}""".toByteArray()) }
        calling.call("GET", "/series")
        answer = { send(it, 403, "not json at all".toByteArray()) }
        calling.call("GET", "/series")
        assertEquals("a refusal of a right, or a body that is no JSON, unlinks nobody", 1, unlinked)
        assertTrue(Api.unknownKey("""{"error":"unknown key"}"""))
        assertFalse(Api.unknownKey("{"))
    }

    @Test fun the_kind_is_said_until_the_server_has_answered_one_and_not_for_a_format_check() {
        val link = Link("http://127.0.0.1:${server.address.port}").also { it.kindKept = false }
        val calling = Api(link)
        answer = { send(it, 200, "{}".toByteArray()) }
        calling.call("GET", "/format")
        assertEquals(Linking.KIND, heard!!.headers["x-leaf-kind"])
        assertFalse("an answer from /format says nothing of the key", link.kindKept)
        answer = { send(it, 500, "{}".toByteArray()) }
        calling.call("GET", "/series")
        assertFalse("a refusal is not the server taking the word", link.kindKept)
        answer = { send(it, 200, "{}".toByteArray()) }
        calling.call("GET", "/series")
        assertTrue(link.kindKept)
        calling.call("GET", "/series")
        assertNull("said once, and not again", heard!!.headers["x-leaf-kind"])
    }

    @Test fun an_image_is_asked_with_the_key_and_is_nothing_but_an_answer_with_a_body() {
        answer = { send(it, 200, byteArrayOf(1, 2, 3)) }
        assertEquals(listOf<Byte>(1, 2, 3), api().image("/entries/a/cover")!!.toList())
        assertEquals("image/*", heard!!.headers["accept"])
        assertEquals("the-key", heard!!.headers["x-leaf-key"])
        answer = { send(it, 404, """{"error":"gone"}""".toByteArray()) }
        assertNull(api().image("/entries/a/cover"))
    }

    @Test fun nobody_at_the_address_is_said_and_why() {
        val port = server.address.port
        server.stop(0)
        val calling = api(Link("http://127.0.0.1:$port"))
        assertEquals(Reply.NobodyAnswers, calling.call("GET", "/series"))
        assertNotNull(calling.lastFailure)
        assertNull(calling.image("/entries/a/cover"))
    }

    @Test fun a_certificate_that_is_not_the_pinned_one_is_a_server_that_is_not_the_one_linked() {
        // A server that speaks no TLS at all, reached over https: the handshake fails as a refused certificate would.
        val port = server.address.port
        val pinned = Api(Link("https://127.0.0.1:$port", fingerprint = "ab".repeat(32)))
        assertEquals(Reply.WrongCertificate, pinned.call("GET", "/series"))
        val unpinned = Api(Link("https://127.0.0.1:$port"))
        assertEquals(Reply.NobodyAnswers, unpinned.call("GET", "/series"))
    }

    @Test fun an_address_that_is_no_address_is_nobody() {
        assertEquals(Reply.NobodyAnswers, Api(Link("not an address")).call("GET", "/series"))
    }
}
