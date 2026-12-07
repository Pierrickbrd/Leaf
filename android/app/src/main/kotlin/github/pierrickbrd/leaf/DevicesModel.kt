package github.pierrickbrd.leaf

import org.json.JSONException
import org.json.JSONObject

/** A linked device as `GET /devices` lists it: what it is called, when it last asked, and the profile it opens on. */
data class DeviceEntry(val id: String, val name: String, val seenAt: Long?, val profile: String, val kept: Boolean, val here: Boolean)

/** A code made for another device to link with: the link that carries it, and when it stops being good. */
data class IssuedCode(val id: String, val code: String, val link: String, val expiresAt: Long, val localNetwork: Boolean)

sealed interface Issued {
    data class Made(val code: IssuedCode) : Issued
    /** The server listens only on its own machine: no other device can reach it. */
    data object OnlyHere : Issued
    data object Refused : Issued
    data class Failed(val reply: Reply) : Issued
}

sealed interface Renamed {
    data class Done(val name: String) : Renamed
    /** Another device carries that name, spelled as it spells it. */
    data class Taken(val name: String) : Renamed
    data object Invalid : Renamed
    data object Refused : Renamed
    data class Failed(val reply: Reply) : Renamed
}

/** What becomes of a code once made: still waiting, or used — and by which device. */
sealed interface Followed {
    data object Waiting : Followed
    data class Served(val name: String?) : Followed
    data object Gone : Followed
}

/** The devices of the library, as the phone asks for them: the list, its own name, and the codes that link another. */
object Devices {
    fun parseList(body: String): List<DeviceEntry>? = try {
        val all = JSONObject(body).getJSONArray("devices")
        (0 until all.length()).map {
            val one = all.getJSONObject(it)
            DeviceEntry(
                one.getString("id"), one.getString("name"),
                if (one.has("seenAt") && !one.isNull("seenAt")) one.getLong("seenAt") else null,
                one.optString("profile"), one.optBoolean("kept"), one.optBoolean("here"),
            )
        }
    } catch (_: JSONException) { null }

    fun parseIssued(body: String): IssuedCode? = try {
        val o = JSONObject(body)
        IssuedCode(o.getString("id"), o.getString("code"), o.getString("link"), o.getLong("expiresAt"), o.optBoolean("localNetwork"))
    } catch (_: JSONException) { null }

    fun parseFollowed(body: String): Followed? = try {
        val o = JSONObject(body)
        if (o.getString("state") == "served") Followed.Served(if (o.isNull("name")) null else o.optString("name").ifBlank { null }) else Followed.Waiting
    } catch (_: JSONException) { null }

    fun list(api: Api): List<DeviceEntry>? {
        val reply = api.call("GET", "/devices") as? Reply.Answered ?: return null
        return if (reply.status == 200) parseList(reply.body) else null
    }

    /** What is sent of a name typed: trimmed, as the desktop's `Bond::rename` does, and nothing at all when nothing is left. */
    fun nameSent(typed: String): String? = typed.trim().ifEmpty { null }

    fun rename(api: Api, name: String): Renamed {
        val sent = nameSent(name) ?: return Renamed.Invalid
        // The device's own name, not a library's: a personal library entered would have made it a refusal (501).
        val reply = api.call("PATCH", "/device", JSONObject().put("name", sent), library = null)
        if (reply !is Reply.Answered) return Renamed.Failed(reply)
        return when (reply.status) {
            200 -> Renamed.Done(try { JSONObject(reply.body).getString("name") } catch (_: JSONException) { name.trim() })
            400 -> Renamed.Invalid
            403 -> Renamed.Refused
            409 -> try {
                val o = JSONObject(reply.body)
                if (o.optString("error") == "name") Renamed.Taken(o.optString("name", name)) else Renamed.Refused
            } catch (_: JSONException) { Renamed.Refused }
            else -> Renamed.Failed(reply)
        }
    }

    fun issue(api: Api): Issued {
        val reply = api.call("POST", "/link/codes", JSONObject())
        if (reply !is Reply.Answered) return Issued.Failed(reply)
        return when (reply.status) {
            201 -> parseIssued(reply.body)?.let { Issued.Made(it) } ?: Issued.Failed(reply)
            409 -> try {
                if (JSONObject(reply.body).optString("error") == "unreachable") Issued.OnlyHere else Issued.Refused
            } catch (_: JSONException) { Issued.Refused }
            403 -> Issued.Refused
            else -> Issued.Failed(reply)
        }
    }

    fun follow(api: Api, id: String): Followed {
        val reply = api.call("GET", "/link/codes/" + java.net.URLEncoder.encode(id, "UTF-8")) as? Reply.Answered ?: return Followed.Waiting
        return when (reply.status) {
            200 -> parseFollowed(reply.body) ?: Followed.Waiting
            404 -> Followed.Gone
            else -> Followed.Waiting
        }
    }

    fun withdraw(api: Api, id: String) { api.call("DELETE", "/link/codes/" + java.net.URLEncoder.encode(id, "UTF-8")) }
}
