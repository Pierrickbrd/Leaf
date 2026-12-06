package github.pierrickbrd.leaf

import com.sun.net.httpserver.HttpExchange
import com.sun.net.httpserver.HttpServer
import java.net.InetSocketAddress

/**
 * The JVM's `HttpURLConnection` refuses the verb PATCH, which the phone's own (the platform's, over OkHttp) speaks.
 * A test that talks to a server of the machine's own lets it through, as the phone's would.
 */
private object AllowPatch {
    init {
        val field = java.net.HttpURLConnection::class.java.getDeclaredField("methods")
        field.isAccessible = true
        @Suppress("UNCHECKED_CAST")
        val known = field.get(null) as Array<String>
        // The field is final, the array is not: the verb nobody here sends takes the place of the one this needs.
        if ("PATCH" !in known) known[known.indexOf("TRACE")] = "PATCH"
    }
    fun now() = Unit
}

/** A server of the machine's own, answering as the test says and keeping what it heard: the network of a unit test. */
class LocalServer : AutoCloseable {
    class Heard(val method: String, val path: String, val headers: Map<String, String>, val body: String)

    private val server = HttpServer.create(InetSocketAddress("127.0.0.1", 0), 0)
    val heard = mutableListOf<Heard>()
    var answer: (HttpExchange) -> Unit = { it.sendResponseHeaders(204, -1) }
    val address: String get() = "http://127.0.0.1:${server.address.port}"

    init {
        AllowPatch.now()
        server.createContext("/") { exchange ->
            heard += Heard(
                exchange.requestMethod, exchange.requestURI.path,
                exchange.requestHeaders.entries.associate { it.key.lowercase() to it.value.first() },
                exchange.requestBody.readBytes().toString(Charsets.UTF_8),
            )
            answer(exchange)
        }
        server.start()
    }

    private val routes = HashMap<String, Pair<Int, String>>()

    /** Answers a path (whatever its query) with this status and body; any path it was not told about is a 404. */
    fun on(path: String, status: Int, body: String = ""): LocalServer = route(path, status, body)

    /** The same, for one verb of the path: what a list asked with GET says is not what a creation made with POST says. */
    fun on(method: String, path: String, status: Int, body: String = ""): LocalServer = route("$method $path", status, body)

    private fun route(key: String, status: Int, body: String): LocalServer {
        routes[key] = status to body
        answer = { exchange ->
            val path = exchange.requestURI.path
            val (code, text) = routes["${exchange.requestMethod} $path"] ?: routes[path] ?: (404 to "")
            send(exchange, code, text)
        }
        return this
    }

    /** Answers every request with this status and body, and these headers. */
    fun says(status: Int, body: String = "", headers: Map<String, String> = emptyMap()) {
        answer = { send(it, status, body, headers) }
    }

    fun send(exchange: HttpExchange, status: Int, body: String = "", headers: Map<String, String> = emptyMap()) {
        headers.forEach { (k, v) -> exchange.responseHeaders.add(k, v) }
        val bytes = body.toByteArray()
        exchange.sendResponseHeaders(status, if (bytes.isEmpty()) -1 else bytes.size.toLong())
        if (bytes.isNotEmpty()) exchange.responseBody.use { it.write(bytes) }
        exchange.close()
    }

    override fun close() = server.stop(0)

    /** The port, for tests that need an address nobody answers at once the server is stopped. */
    val port: Int get() = server.address.port
}

/** The link to a [LocalServer], as a screen would have made it from a scanned code. */
fun linkTo(address: String, fingerprint: String = "", code: String = "ABCDEFGH"): Link {
    val rest = address.removePrefix("http://").removePrefix("https://")
    return Link(address, rest.substringBefore(":"), rest.substringAfter(":").toInt(), code, fingerprint)
}

/** The link carried by [Wire] in a test: nothing but what a request reads of it. */
class FixedWire(override var address: String?, override val fingerprint: String = "", private val key: String? = "the-key") : Wire {
    override var kindKept = true
    override fun key() = key
    override fun keepKind() { kindKept = true }
}
