package github.pierrickbrd.leaf

import org.json.JSONException
import org.json.JSONObject

/**
 * What this phone shares of its reading with the profile (`GET`/`PUT /profile/reading`): the backdrop
 * behind the pages and the way a page changes. The rest — how a page fits the screen, the webtoon's
 * controls, whether the screen stays on — depends on this screen and stays on it.
 *
 * The server keeps the object as sent and never reads it, and the desktop writes keys the phone does
 * not know (`layout`, `fit`, `volumesAsGrid`): a write is therefore made over what the server holds at
 * that moment, never over a copy kept since, or a choice made here would erase one made there.
 */
object SharedReading {
    const val PATH = "/profile/reading"
    private const val BACKDROP = "backdrop"
    private const val MOTION = "motion"

    fun parse(body: String): JSONObject? = try { JSONObject(body) } catch (_: JSONException) { null }

    /** A word this version does not know is no answer: the phone keeps the one it has. */
    fun backdropOf(held: JSONObject): Backdrop? = Backdrop.entries.firstOrNull { it.word == held.optString(BACKDROP) }
    fun changeOf(held: JSONObject): PageChange? = PageChange.entries.firstOrNull { it.word == held.optString(MOTION) }

    /** [held] with what the phone shares written over it; every other key stays as it was. */
    fun merged(held: JSONObject, backdrop: Backdrop, change: PageChange): JSONObject =
        JSONObject(held.toString()).put(BACKDROP, backdrop.word).put(MOTION, change.word)

    fun fetch(api: Api): JSONObject? =
        (api.call("GET", PATH) as? Reply.Answered)?.takeIf { it.status == 200 }?.let { parse(it.body) }

    /** Reads what the server holds, writes the choice over it. False when either step did not land. */
    fun keep(api: Api, backdrop: Backdrop, change: PageChange): Boolean {
        val held = fetch(api) ?: return false
        return api.call("PUT", PATH, merged(held, backdrop, change)).landed
    }
}
