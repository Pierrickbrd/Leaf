package github.pierrickbrd.leaf

import org.json.JSONException
import org.json.JSONObject

/** One sort of thing the last scan could not classify or read, with what it found (`GET /scan`). */
data class Finding(val kind: String, val total: Int, val items: List<String>)

/** What the last scan counted, and how it ended. */
data class Counts(
    val universes: Int, val editions: Int, val entries: Int, val chapters: Int, val pages: Int,
    val carried: Int, val lost: Int,
)

/**
 * What the settings say of the library: the server's answer to `/health` and what the last scan
 * found (`/scan`). Both are reads, so a phone has them. `null` is an answer not understood, which
 * is not the same as a server that did not answer.
 */
data class LibraryInfo(
    val serverVersion: String,
    val scanState: String,
    val finishedAt: Long?,
    val counts: Counts?,
    val findings: List<Finding>,
)

object LibraryModel {
    fun parse(health: String, scan: String): LibraryInfo? = try {
        val server = JSONObject(health)
        val last = JSONObject(scan)
        val report = last.optJSONObject("report")
        val counted = report?.optJSONObject("counts")
        val found = report?.optJSONArray("findings")
        LibraryInfo(
            serverVersion = server.getString("version"),
            scanState = last.optString("state"),
            finishedAt = if (last.isNull("finishedAt")) null else last.optLong("finishedAt"),
            counts = counted?.let {
                Counts(
                    it.optInt("universes"), it.optInt("editions"), it.optInt("entries"), it.optInt("chapters"),
                    it.optInt("pages"), it.optInt("progressCarried"), it.optInt("progressLost"),
                )
            },
            findings = (0 until (found?.length() ?: 0)).map { i ->
                val one = found!!.getJSONObject(i)
                val items = one.optJSONArray("items")
                Finding(one.getString("kind"), one.optInt("total"), (0 until (items?.length() ?: 0)).map { items!!.getString(it) })
            },
        )
    } catch (_: JSONException) {
        null
    }

    /** The release a server says it is (`/health`), or nothing for an answer that does not say. */
    fun versionOf(health: String): String? = try { JSONObject(health).optString("version").takeIf { it.isNotEmpty() } } catch (_: JSONException) { null }

    /** `null` for a server that did not answer either request. */
    fun load(api: Api): Pair<Boolean, LibraryInfo?> {
        val health = api.found("/health") ?: return false to null
        // Only once the server has answered the first: the scan was asked for even when `/health` had said nobody was
        // there, and its answer thrown away (7 December 2026).
        val scan = api.found("/scan")
        return true to scan?.let { parse(health, it) }
    }
}
