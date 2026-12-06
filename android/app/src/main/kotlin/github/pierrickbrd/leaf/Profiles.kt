package github.pierrickbrd.leaf

import androidx.compose.ui.graphics.Color
import org.json.JSONException
import org.json.JSONObject

/** The three sorts of profile. A word this client has not been taught is read as the narrowest. */
enum class Kind(val word: String) {
    Principal("principal"), Reader("reader"), Restricted("restricted");

    companion object {
        fun of(word: String) = entries.firstOrNull { it.word == word } ?: Restricted
    }
}

/** What a reader may do besides reading: the three rights the principal gives (`rights` of a profile). */
data class Rights(val import: Boolean = false, val edit: Boolean = false, val erase: Boolean = false)

data class Profile(
    val id: String, val name: String, val color: String, val kind: Kind, val maxAge: Int?,
    val rights: Rights = Rights(),
)

/**
 * `GET /profiles`: every profile, and where this device sits (`desktop/src/Profiles.cpp` is the
 * authority on what the fields mean and when the question « Qui lit ? » is asked).
 */
data class Seating(
    val profiles: List<Profile>,
    val active: String,
    val kept: Boolean,
    val choosing: Boolean,
    val held: Boolean,
    /** `none`, `restricted` or `everything`: what the one code of the library is for. */
    val code: String,
) {
    val current: Profile? get() = if (choosing || held) null else profiles.firstOrNull { it.id == active }

    /** Whether the profile it sits on is a restricted one: it leaves it only with the code. */
    val onRestricted: Boolean get() = current?.kind == Kind.Restricted

    /**
     * Left on a profile or held out of one, or not yet asked to stay: this client asks who reads
     * at every connection until the device keeps its profile, even where there is a single one —
     * a first link lands on it, and it is where a profile is added. (The desktop asks only where
     * there is a choice.)
     */
    val asksWhoReads: Boolean get() = choosing || held || (!kept && !onRestricted)

    /** Whether the device may not change profile without the code. */
    val locked: Boolean get() = onRestricted || held

    fun needsCode(target: Profile): Boolean {
        if (locked) return true
        val onPrincipalKept = current?.kind == Kind.Principal && kept
        return target.kind == Kind.Principal && code == "everything" && !onPrincipalKept
    }
}

sealed interface Switched {
    data class Seated(val seating: Seating) : Switched
    data object WrongCode : Switched
    data class TooManyCodes(val seconds: Int?) : Switched
    data class Failed(val reply: Reply) : Switched
}

/** What a new profile is asked to be: the form's fields, before the server judges them. */
data class Draft(
    val name: String,
    val color: String,
    val kind: Kind = Kind.Reader,
    /** A restricted profile's birth month, `YYYY-MM`: its age is worked out from it, by the server. */
    val born: String? = null,
    val import: Boolean = false,
    val edit: Boolean = false,
    val erase: Boolean = false,
    val code: String? = null,
    val codeAgain: String? = null,
    /** The code of the library, when the one who adds is a reader and the code guards everything. */
    val principalCode: String? = null,
)

sealed interface Created {
    data class Made(val profile: Profile) : Created
    data object NameTaken : Created
    data object ColorTaken : Created
    data object BadName : Created
    data object BadCode : Created
    data object CodesDiffer : Created
    data object WrongPrincipalCode : Created
    data class TooManyCodes(val seconds: Int?) : Created
    data class Failed(val reply: Reply) : Created
}

object Profiles {
    /** The ages a birth month may give: the server refuses a month that gives another. */
    const val AGE_MIN = 3
    const val AGE_MAX = 30
    const val AGE_DEFAULT = 10

    /** « 2016-05 », the way the contract writes a birth month. */
    fun born(year: Int, month: Int) = "%04d-%02d".format(year, month)

    /** The age, in whole years, of someone born in `year`/`month` as of `today`: what the server computes. */
    fun ageOf(year: Int, month: Int, today: java.time.YearMonth = java.time.YearMonth.now()): Int =
        Math.floorDiv((today.year * 12 + today.monthValue) - (year * 12 + month), 12)

    /** A birth month that makes someone `age` years old today, for a form that opens on an age. */
    fun bornFor(age: Int, today: java.time.YearMonth = java.time.YearMonth.now()): String {
        val then = today.minusYears(age.toLong())
        return born(then.year, then.monthValue)
    }

    /** The palette in the order the library offers it. */
    val colors: List<String> get() = tints.keys.toList()

    fun draftBody(draft: Draft): JSONObject {
        val body = JSONObject().put("name", draft.name).put("color", draft.color)
            .put("kind", if (draft.kind == Kind.Restricted) "restricted" else "reader")
        if (draft.kind == Kind.Restricted) {
            body.put("born", draft.born ?: bornFor(AGE_DEFAULT))
        } else {
            // A restricted profile has no rights to give: the boxes are a reader's.
            body.put("rights", JSONObject().put("import", draft.import).put("edit", draft.edit).put("delete", draft.erase))
        }
        draft.code?.let { body.put("code", it) }
        draft.codeAgain?.let { body.put("codeAgain", it) }
        draft.principalCode?.let { body.put("principalCode", it) }
        return body
    }

    /**
     * A profile changed: `PATCH /profiles/{id}`. Only what is given is sent — `born` is left out
     * when the age was not touched, since the form only knows the age, and sending a month made up
     * from it would move the day the profile stops being restricted.
     */
    fun update(api: Api, id: String, name: String, color: String, rights: Rights?, born: String?): Created {
        val body = JSONObject().put("name", name).put("color", color)
        rights?.let { body.put("rights", JSONObject().put("import", it.import).put("edit", it.edit).put("delete", it.erase)) }
        born?.let { body.put("born", it) }
        val reply = api.call("PATCH", "/profiles/$id", body)
        if (reply !is Reply.Answered) return Created.Failed(reply)
        return when (reply.status) {
            200 -> try {
                val one = JSONObject(reply.body)
                Created.Made(
                    Profile(
                        one.getString("id"), one.getString("name"), one.getString("color"),
                        Kind.of(one.getString("kind")), if (one.has("maxAge")) one.getInt("maxAge") else null,
                    ),
                )
            } catch (_: JSONException) { Created.Failed(reply) }
            else -> when (errorOf(reply.body)) {
                "name taken" -> Created.NameTaken
                "colour taken" -> Created.ColorTaken
                "a name cannot be empty" -> Created.BadName
                else -> Created.Failed(reply)
            }
        }
    }

    fun create(api: Api, draft: Draft): Created {
        val reply = api.call("POST", "/profiles", draftBody(draft))
        if (reply !is Reply.Answered) return Created.Failed(reply)
        return when (reply.status) {
            201 -> try {
                val one = JSONObject(reply.body)
                Created.Made(
                    Profile(
                        one.getString("id"), one.getString("name"), one.getString("color"),
                        Kind.of(one.getString("kind")), if (one.has("maxAge")) one.getInt("maxAge") else null,
                    ),
                )
            } catch (_: JSONException) { Created.Failed(reply) }
            403 -> if (errorOf(reply.body) == "code") Created.WrongPrincipalCode else Created.Failed(reply)
            429 -> Created.TooManyCodes(reply.retryAfter)
            else -> when (errorOf(reply.body)) {
                "name taken" -> Created.NameTaken
                "colour taken" -> Created.ColorTaken
                "a name cannot be empty" -> Created.BadName
                "the code is 4 to 8 characters" -> Created.BadCode
                "the code is typed twice", "the two codes differ" -> Created.CodesDiffer
                else -> Created.Failed(reply)
            }
        }
    }

    /** What `/profiles` said, read; null when it is not an answer of Leaf's. */
    fun parse(text: String): Seating? = try {
        val found = JSONObject(text)
        val list = found.getJSONArray("profiles")
        Seating(
            profiles = (0 until list.length()).map {
                val one = list.getJSONObject(it)
                Profile(
                    one.getString("id"), one.getString("name"), one.getString("color"),
                    Kind.of(one.getString("kind")),
                    if (one.has("maxAge")) one.getInt("maxAge") else null,
                    one.optJSONObject("rights")?.let { Rights(it.optBoolean("import"), it.optBoolean("edit"), it.optBoolean("delete")) } ?: Rights(),
                )
            },
            active = found.getString("active"),
            kept = found.getBoolean("kept"),
            choosing = found.getBoolean("choosing"),
            held = found.getBoolean("held"),
            code = found.getString("code"),
        )
    } catch (_: JSONException) {
        null
    }

    fun list(api: Api): Pair<Seating?, Reply> {
        val reply = api.call("GET", "/profiles")
        val seating = (reply as? Reply.Answered)?.takeIf { it.status == 200 }?.let { parse(it.body) }
        return seating to reply
    }

    fun switch(api: Api, id: String, code: String?, keep: Boolean): Switched {
        val body = JSONObject().put("id", id).put("keep", keep)
        if (code != null) body.put("code", code)
        val reply = api.call("PUT", "/profiles/active", body)
        if (reply !is Reply.Answered) return Switched.Failed(reply)
        return when (reply.status) {
            200 -> parse(reply.body)?.let { Switched.Seated(it) } ?: Switched.Failed(reply)
            403 -> if (errorOf(reply.body) == "code") Switched.WrongCode else Switched.Failed(reply)
            429 -> Switched.TooManyCodes(reply.retryAfter)
            else -> Switched.Failed(reply)
        }
    }

    /** The recovery code, drawn or spent: shown once, and never again. */
    fun drawRecovery(api: Api, currentCode: String): Recovered =
        recovered(api.call("POST", "/profiles/code/recovery", JSONObject().put("currentCode", currentCode)))

    /** A new code with the recovery code, from any device: the recovery code is spent, and the next one comes back. */
    fun recover(api: Api, recoveryCode: String, code: String, again: String): Recovered =
        recovered(
            api.call(
                "POST", "/profiles/code/recover",
                JSONObject().put("recoveryCode", recoveryCode).put("code", code).put("codeAgain", again),
            ),
        )

    private fun recovered(reply: Reply): Recovered {
        if (reply !is Reply.Answered) return Recovered.Failed(reply)
        return when (reply.status) {
            200 -> try { Recovered.Drawn(JSONObject(reply.body).getString("recoveryCode")) } catch (_: JSONException) { Recovered.Failed(reply) }
            400 -> Recovered.Invalid
            403 -> Recovered.Wrong
            409 -> Recovered.NoCode
            429 -> Recovered.TooMany(reply.retryAfter)
            else -> Recovered.Failed(reply)
        }
    }

    private fun errorOf(body: String) = try { JSONObject(body).optString("error") } catch (_: JSONException) { "" }

    /** The sixteen tints of the palette, light then dark: the desktop's measured values. */
    private val tints = mapOf(
        "emeraude" to (0x0A6A55 to 0x2FB98B), "sapin" to (0x2E5E2A to 0x7CC46F),
        "sauge" to (0x4A6650 to 0x9DBEA2), "olive" to (0x5E6216 to 0xC2C55A),
        "ocre" to (0x855A0C to 0xE5B04A), "ambre" to (0x8F4A0A to 0xF0A050),
        "corail" to (0xA23B2A to 0xF2846E), "framboise" to (0xA3264A to 0xF07A95),
        "rose" to (0xA33C7A to 0xEB8CC4), "prune" to (0x6E2A63 to 0xD58BCB),
        "violet" to (0x5B3A8E to 0xB49AEE), "indigo" to (0x3B4392 to 0x949DF0),
        "bleu" to (0x1F5590 to 0x6FA8EE), "azur" to (0x0C6283 to 0x4FBCE4),
        "ardoise" to (0x4A5768 to 0xA6B4C6), "terre" to (0x6B4E3A to 0xC9A58A),
    )

    fun tint(name: String, dark: Boolean): Color {
        val (light, night) = tints[name] ?: tints.getValue("emeraude")
        return Color(0xFF000000L or (if (dark) night else light).toLong())
    }
}

sealed interface Recovered {
    data class Drawn(val code: String) : Recovered
    /** Not the code asked for: the current one, or the recovery code. */
    data object Wrong : Recovered
    /** The two new codes differ, or one is outside the length a code has. */
    data object Invalid : Recovered
    /** There is no code, so nothing to recover. */
    data object NoCode : Recovered
    data class TooMany(val seconds: Int?) : Recovered
    data class Failed(val reply: Reply) : Recovered
}
