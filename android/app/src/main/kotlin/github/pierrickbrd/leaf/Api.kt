package github.pierrickbrd.leaf

import org.json.JSONObject
import java.io.IOException
import java.net.HttpURLConnection
import javax.net.ssl.SSLException

/** What the server said to one request, or why nothing was said. */
sealed interface Reply {
    data class Answered(val status: Int, val body: String, val retryAfter: Int?) : Reply
    /**
     * A server that speaks another API than this application (`Leaf-Api`): whatever it says would be read by the
     * wrong contract, so nothing it said is kept. [theirs] is the number it announced.
     */
    data class OtherApi(val theirs: Int) : Reply
    /** Not the pinned certificate: a different server, and nothing was sent. */
    data object WrongCertificate : Reply
    data object NobodyAnswers : Reply
}

/** The server took it: only then is a change worth announcing to the places that draw it. */
val Reply.landed: Boolean get() = this is Reply.Answered && status in 200..299

/**
 * The calls of a linked device: the address and the fingerprint it was linked to, and its key,
 * which only goes out as the `X-Leaf-Key` header of a request to that address.
 */
class Api(private val bond: Wire) {
    /**
     * The library every request reads, as the `X-Leaf-Library` header says it: `null` is the common
     * one. Set at the moment the screen changes library, so that nothing asked for afterwards reads
     * the other.
     */
    @Volatile
    var library: String? = null

    /** Why the last request got no answer: the kind of failure and how long it had waited, for whoever has to find out. */
    @Volatile
    var lastFailure: String? = null

    /**
     * Called, on the thread that asked, when the server refused the key as one it does not know: this device was
     * removed from the library from another one. Said once per refusal, and what to do about it is the screen's.
     */
    @Volatile
    var keyUnknown: (() -> Unit)? = null

    /**
     * [patience]: how long a request may stay silent, for the one that is held open on purpose. [library]: the one
     * this request reads, taken from [Api.library] when it is made; a write kept waiting passes the one it was
     * made in, which the screen may have left by the time it is sent.
     */
    fun call(method: String, path: String, json: JSONObject? = null, patience: Int? = null, library: String? = this.library): Reply =
        exchange(Asked(method, path, "application/json", json, patience, library), failed = { it }) { connection, status ->
            val stream = if (status in 200..399) connection.inputStream else connection.errorStream
            val text = stream?.use { it.readBytes().toString(Charsets.UTF_8) }.orEmpty()
            val theirs = connection.getHeaderField("Leaf-Api")?.trim()?.toIntOrNull()
            when {
                // Said whatever the status, since the first thing asked may be refused. A server older than the
                // header says nothing, and is read as before.
                theirs != null && theirs != VERSION -> Reply.OtherApi(theirs)
                else -> Reply.Answered(status, text, connection.getHeaderField("Retry-After")?.trim()?.toIntOrNull())
                    .also { if (it.status == 403 && unknownKey(it.body)) keyUnknown?.invoke() }
            }
        }

    /**
     * What a GET said, when the server answered it with a 200: the body, and nothing for any other answer or for none.
     * The same four words were written out at fifteen places.
     */
    fun found(path: String): String? = (call("GET", path) as? Reply.Answered)?.takeIf { it.status == 200 }?.body

    /**
     * An image, which cannot be asked for by address alone: the key goes out as a header, so a
     * loader that only takes a URL would be refused. `null` for anything but an answer with a body.
     */
    fun image(path: String): ByteArray? =
        exchange(Asked("GET", path, "image/*", null, null, library), failed = { null }) { connection, status ->
            if (status == 200) connection.inputStream.use { it.readBytes() }
            else { connection.errorStream?.use { drain -> val sink = ByteArray(8192); while (drain.read(sink) >= 0) { /* read to the end so the connection can be reused */ } }; null }
        }

    /** What one request says, before it is sent: the same six things whatever is asked for. */
    private data class Asked(
        val method: String, val path: String, val accept: String, val json: JSONObject?, val patience: Int?, val library: String?,
    )

    private fun <T> exchange(asked: Asked, failed: (Reply) -> T, read: (HttpURLConnection, Int) -> T): T {
        val (method, path, accept, json, patience, library) = asked
        val address = bond.address ?: return failed(Reply.NobodyAnswers)
        val started = System.nanoTime()
        fun why(e: Exception) { lastFailure = Words.failureAfter(e.javaClass.simpleName, (System.nanoTime() - started) / 1_000_000_000) }
        val key = bond.key() ?: return failed(Reply.NobodyAnswers)
        val connection = try {
            Pinning.open(address + path)
        } catch (_: IOException) {
            return failed(Reply.NobodyAnswers)
        }
        var reusable = false
        try {
            Pinning.apply(connection, bond.fingerprint)
            connection.requestMethod = method
            // The server never redirects, and a redirect that came would carry `X-Leaf-Key` to wherever it pointed: a
            // server that has been tampered with could take the key by it. It is answered as it is, a status like another.
            connection.instanceFollowRedirects = false
            connection.connectTimeout = 10_000
            // A password is sealed with a deliberately slow function, and on a modest server that is seconds.
            connection.readTimeout = patience ?: if (path.startsWith("/libraries/")) 90_000 else 20_000
            connection.setRequestProperty("Accept", accept)
            connection.setRequestProperty("X-Leaf-Key", key)
            library?.let { connection.setRequestProperty("X-Leaf-Library", it) }
            val saying = !bond.kindKept
            if (saying) connection.setRequestProperty("X-Leaf-Kind", Linking.KIND)
            if (json != null) {
                connection.doOutput = true
                connection.setRequestProperty("Content-Type", "application/json")
                connection.outputStream.use { it.write(json.toString().toByteArray(Charsets.UTF_8)) }
            }
            val answered = read(connection, connection.responseCode)
            // The answer was read to its end: the connection goes back to the pool, to be reused by the
            // next request rather than closed and opened again (a handshake each, 0.15 s on a good
            // network and several times that on a mobile one).
            reusable = true
            // The server took the word this request carried: it is not said again. Only a request that asks who is
            // calling says anything about a key, so an answer from `/format` does not count.
            if (saying && answered is Reply.Answered && answered.status in 200..299 && !path.startsWith("/format")) bond.keepKind()
            return answered
        } catch (e: SSLException) {
            why(e)
            return failed(if (bond.fingerprint.isNotEmpty()) Reply.WrongCertificate else Reply.NobodyAnswers)
        } catch (e: IOException) {
            why(e)
            return failed(Reply.NobodyAnswers)
        } finally {
            if (!reusable) connection.disconnect()
        }
    }

    companion object {
        /** The API this application speaks, as `/health` and every answer's `Leaf-Api` header say it. */
        const val VERSION = 1

        /** Whether a 403's body is the server not knowing the key, which is the only refusal that unlinks. */
        fun unknownKey(body: String): Boolean = try {
            JSONObject(body).optString("error") == "unknown key"
        } catch (_: org.json.JSONException) { false }
    }
}
