package github.pierrickbrd.leaf

import org.json.JSONObject
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import javax.net.ssl.SSLException

/** What came of asking an address whether a Leaf library answers there. */
sealed interface Looked {
    /** [series] is how many series it holds: the one number that says the library is really there. */
    data class Found(val series: Int) : Looked
    data object WrongCertificate : Looked
    data object NobodyAnswers : Looked
}

/**
 * `GET /health`, before any code is spent: the same certificate pinning as the link itself, and an
 * answer that says whether this is a library and how big (`desktop/src/Linking.cpp` does the same).
 */
object Looking {
    fun look(link: Link): Looked {
        val connection = try {
            URL(link.address + "/health").openConnection() as HttpURLConnection
        } catch (_: IOException) {
            return Looked.NobodyAnswers
        }
        try {
            Pinning.apply(connection, link.fingerprint)
            connection.connectTimeout = 8_000
            connection.readTimeout = 8_000
            connection.setRequestProperty("Accept", "application/json")
            if (connection.responseCode != 200) return Looked.NobodyAnswers
            val text = connection.inputStream.use { it.readBytes().toString(Charsets.UTF_8) }
            return answer(text)
        } catch (_: SSLException) {
            return if (link.fingerprint.isNotEmpty()) Looked.WrongCertificate else Looked.NobodyAnswers
        } catch (_: IOException) {
            return Looked.NobodyAnswers
        } finally {
            connection.disconnect()
        }
    }

    /** What `/health` said, read; apart from [look] so that it is tested without a network. */
    fun answer(text: String): Looked = try {
        val found = JSONObject(text)
        if (found.getString("status") != "ok") Looked.NobodyAnswers
        else Looked.Found(found.getInt("library"))
    } catch (_: org.json.JSONException) {
        Looked.NobodyAnswers
    }
}
