package github.pierrickbrd.leaf

import org.json.JSONException
import org.json.JSONObject

/** Where a library stands for this device, as `GET /libraries` says it. */
enum class LibraryState {
    Open, Locked, Opening, Absent, Suspended;

    companion object {
        fun of(word: String) = when (word) {
            "open" -> Open
            "locked" -> Locked
            "opening" -> Opening
            "absent" -> Absent
            "suspended" -> Suspended
            else -> Locked
        }
    }
}

data class Library(val id: String, val personal: Boolean, val state: LibraryState, val color: String?)

sealed interface Entered {
    data class Made(val recoveryKey: String) : Entered
    data object Done : Entered
    data object WrongSecret : Entered
    data object TooShort : Entered
    data class TooMany(val seconds: Int?) : Entered
    data class Failed(val reply: Reply) : Entered
}

/**
 * The personal library, as the phone asks for it: the list, the creation, the password at every
 * entry, the way out and the recovery key. What a request then reads is `Api.library`, set by the
 * screen when the answer says it is open.
 */
object Libraries {
    fun parse(body: String): List<Library>? = try {
        val all = JSONObject(body).getJSONArray("libraries")
        (0 until all.length()).map { i ->
            val one = all.getJSONObject(i)
            Library(
                one.getString("id"), one.getString("kind") == "personal",
                LibraryState.of(one.getString("state")), if (one.has("color")) one.getString("color") else null,
            )
        }
    } catch (_: JSONException) { null }

    /**
     * The server closes a personal library thirty minutes after the last request that names it, and
     * tells nobody: a phone left locked would keep drawing it until the first touch met a 423. The
     * list says it, and it is no activity to the server, so it is asked while inside.
     */
    fun closedBehindUs(inside: Boolean, listed: Library?) = inside && listed?.state == LibraryState.Locked

    /** How often the list is asked while inside a personal library. */
    const val WATCH_MS = 30_000L

    /** The personal library of the profile, if it may have one; `null` for a server that did not answer. */
    fun personal(api: Api): Library? {
        val reply = api.call("GET", "/libraries") as? Reply.Answered ?: return null
        if (reply.status != 200) return null
        return parse(reply.body)?.firstOrNull { it.personal }
    }

    fun create(api: Api, password: String, color: String): Entered =
        answer(api.call("POST", "/libraries/personal", JSONObject().put("password", password).put("color", color)), 201)

    /**
     * Whether the answer to the unlock says the library is still being opened: `202`, the password was
     * right and a big library takes minutes to build, or no answer at all, which on a mobile network
     * is the first thing a long request loses. Either way the answer is asked for again in small
     * requests — whether it is open now — rather than taken for a refusal.
     */
    fun stillOpening(reply: Reply) =
        reply is Reply.NobodyAnswers || (reply is Reply.Answered && reply.status == 202)

    /** Three seconds apart, for ten minutes: longer than any library has taken to open. */
    private const val OPENING_ROUNDS = 200
    private const val OPENING_PAUSE_MS = 3000L

    fun unlock(api: Api, password: String, pause: (Long) -> Unit = Thread::sleep): Entered {
        val reply = api.call("POST", "/libraries/personal/unlock", JSONObject().put("password", password))
        if (!stillOpening(reply)) return answer(reply, 204)
        repeat(OPENING_ROUNDS) {
            pause(OPENING_PAUSE_MS)
            val mine = personal(api)
            if (mine?.state == LibraryState.Open) return Entered.Done
            // Locked again: it could not be built, and waiting longer will not change that.
            if (mine?.state == LibraryState.Locked) return Entered.Failed(reply)
        }
        return Entered.Failed(reply)
    }

    fun changePassword(api: Api, current: String, next: String): Entered =
        answer(api.call("PUT", "/libraries/personal/password", JSONObject().put("current", current).put("next", next)), 204)

    /** `Done` when the colour is kept; not a secret, so the library need not be open. */
    fun chooseColor(api: Api, color: String): Entered =
        answer(api.call("PUT", "/libraries/personal/color", JSONObject().put("color", color)), 204)

    /** The principal's alone, and for ever: the library, its envelopes and every session that held it. */
    fun delete(api: Api, profileId: String): Entered =
        answer(api.call("DELETE", "/libraries/personal/" + java.net.URLEncoder.encode(profileId, "UTF-8")), 204)

    fun lock(api: Api): Entered = answer(api.call("POST", "/libraries/personal/lock"), 204)

    fun recover(api: Api, recoveryKey: String, password: String): Entered =
        answer(
            api.call("POST", "/libraries/personal/recover", JSONObject().put("recoveryKey", recoveryKey).put("password", password)),
            200,
        )

    private fun answer(reply: Reply, success: Int): Entered {
        if (reply !is Reply.Answered) return Entered.Failed(reply)
        return when {
            reply.status == success -> if (reply.body.isBlank()) Entered.Done else try {
                Entered.Made(JSONObject(reply.body).getString("recoveryKey"))
            } catch (_: JSONException) { Entered.Done }
            reply.status == 401 -> Entered.WrongSecret
            reply.status == 429 -> Entered.TooMany(reply.retryAfter)
            reply.status == 400 -> Entered.TooShort
            else -> Entered.Failed(reply)
        }
    }
}
