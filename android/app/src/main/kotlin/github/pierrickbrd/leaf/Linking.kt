package github.pierrickbrd.leaf

import org.json.JSONObject
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import javax.net.ssl.SSLException

/** What came of exchanging a code for a key. */
sealed interface Linked {
    data class Done(val key: String, val deviceName: String) : Linked
    /** 409: the code is still good, choose another name. */
    data class NameTaken(val name: String) : Linked
    /** 400: the name is empty, too long, or holds a control character. */
    data object NameNotAccepted : Linked
    /** 410: expired, already used, or never issued — the server answers the three the same. */
    data object NoLongerValid : Linked
    /** 429, with the server's own `Retry-After` when it gave one. */
    data class TooManyTries(val seconds: Int?) : Linked
    /** The certificate is not the pinned one. No way past it: it is a different server. */
    data object WrongCertificate : Linked
    /** Nothing answered at the address, or what answered is not a Leaf server. */
    data object NobodyAnswers : Linked
}

/**
 * `POST /link`: the code in the link, and the name of this device, which says it is a phone — once,
 * here, so the server keeps it and refuses this device whatever writes (`contract/openapi.yaml`).
 */
object Linking {
    const val KIND = "phone"

    fun request(link: Link, name: String): Linked {
        val connection = try {
            URL(link.address + "/link").openConnection() as HttpURLConnection
        } catch (_: IOException) {
            return Linked.NobodyAnswers
        }
        try {
            Pinning.apply(connection, link.fingerprint)
            connection.requestMethod = "POST"
            connection.connectTimeout = 10_000
            connection.readTimeout = 15_000
            connection.doOutput = true
            connection.setRequestProperty("Content-Type", "application/json")
            connection.setRequestProperty("Accept", "application/json")
            val body = JSONObject().put("code", link.code).put("name", name).put("kind", KIND)
            connection.outputStream.use { it.write(body.toString().toByteArray(Charsets.UTF_8)) }
            val status = connection.responseCode
            val stream = if (status in 200..299) connection.inputStream else connection.errorStream
            val text = stream?.use { it.readBytes().toString(Charsets.UTF_8) }.orEmpty()
            return answer(status, text, connection.getHeaderField("Retry-After"))
        } catch (_: SSLException) {
            return if (link.fingerprint.isNotEmpty()) Linked.WrongCertificate else Linked.NobodyAnswers
        } catch (_: IOException) {
            return Linked.NobodyAnswers
        } finally {
            connection.disconnect()
        }
    }

    /** What the server said, read; apart from [request] so that it is tested without a network. */
    fun answer(status: Int, text: String, retryAfter: String?): Linked = try {
        when (status) {
            201 -> {
                val found = JSONObject(text)
                Linked.Done(found.getString("key"), found.getJSONObject("device").getString("name"))
            }
            400 -> Linked.NameNotAccepted
            409 -> Linked.NameTaken(JSONObject(text).getString("name"))
            410 -> Linked.NoLongerValid
            429 -> Linked.TooManyTries(retryAfter?.trim()?.toIntOrNull())
            else -> Linked.NobodyAnswers
        }
    } catch (_: org.json.JSONException) {
        Linked.NobodyAnswers
    }
}
