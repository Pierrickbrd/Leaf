package github.pierrickbrd.leaf

import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject
import java.net.URLEncoder

/** The four chips under the shelf's title: what is asked of a series' reading, one at a time. */
enum class ReadFilter(val api: String?, val label: String) {
    All(null, Words.READ_ALL),
    InProgress("IN_PROGRESS", Words.READ_IN_PROGRESS),
    Unread("UNREAD", Words.READ_UNREAD),
    Done("READ", Words.READ_DONE),
}

/** The shelf's order, with the direction each criterion keeps when none is named. */
enum class Sorting(val api: String, val label: String) {
    Name("name", Words.SORT_NAME),
    Added("added", Words.SORT_ADDED),
    Read("read", Words.SORT_READ),
    Volumes("volumes", Words.SORT_VOLUMES),
}

/** What a series can be narrowed by besides its reading: the query's name for it, and the sheet's heading. */
enum class Axis(val param: String, val heading: String, val open: Boolean) {
    Medium("medium", Words.AXIS_MEDIUM, true),
    Status("status", Words.AXIS_STATUS, true),
    Genre("genre", Words.AXIS_GENRE, true),
    Author("author", Words.AXIS_AUTHOR, false),
    Publisher("publisher", Words.AXIS_PUBLISHER, false),
    Language("language", Words.AXIS_LANGUAGE, false),
}

/** What the filter sheet has picked: several values of one axis widen, a second axis narrows. */
data class Narrowing(val picked: Map<Axis, Set<String>> = emptyMap()) {
    val count: Int get() = picked.values.sumOf { it.size }
    val active: Boolean get() = count > 0

    fun has(axis: Axis, value: String) = picked[axis].orEmpty().contains(value)

    fun toggled(axis: Axis, value: String): Narrowing {
        val now = picked[axis].orEmpty()
        val next = if (value in now) now - value else now + value
        return Narrowing(if (next.isEmpty()) picked - axis else picked + (axis to next))
    }
}

/** One value a filter offers, with how many series carry it: a chip can never return an empty shelf. */
data class Facet(val value: String, val count: Int)

data class SeriesCard(
    val id: String,
    val name: String,
    val volumes: Int,
    val noun: Noun,
    val started: Boolean,
    val finished: Boolean,
    /** Eleven volumes read and 0.82 of a twelfth, out of twenty-one: the share the bar draws. */
    val howFar: Float,
)

data class SeriesPage(val cards: List<SeriesCard>, val total: Int)

/** A thing the search found: an edition, a file, or a chapter inside one. */
data class Hit(
    val kind: String,
    val id: String,
    val label: String,
    val seriesId: String?,
    val seriesName: String?,
    val entryId: String?,
    val entryKind: String?,
    val entryNumber: Double?,
    val pages: Int?,
    val chapterLabel: String?,
    val approximate: Boolean,
) {
    val isSeries: Boolean get() = kind == "EDITION"
    /** The file whose cover stands for this hit. */
    val coverEntry: String? get() = entryId ?: id.takeIf { kind == "ENTRY" }
}

data class SearchResult(val hits: List<Hit>, val total: Int, val files: Int)

object ShelfModel {
    const val PAGE = 60

    private fun enc(v: String) = URLEncoder.encode(v, "UTF-8")

    /** The filters of both routes, written the one way: `/series` and `/search` read them alike. */
    fun filters(read: ReadFilter, narrowing: Narrowing): String = buildString {
        read.api?.let { append("&read=").append(it) }
        narrowing.picked.forEach { (axis, values) -> values.forEach { append('&').append(axis.param).append('=').append(enc(it)) } }
    }

    fun seriesPath(read: ReadFilter, narrowing: Narrowing, sort: Sorting, page: Int, size: Int = PAGE) =
        "/series?sort=${sort.api}&page=$page&size=$size" + filters(read, narrowing)

    fun searchPath(q: String, kinds: List<String>, read: ReadFilter, narrowing: Narrowing, size: Int = 40) =
        "/search?q=${enc(q)}&page=0&size=$size" + kinds.joinToString("") { "&kind=$it" } + filters(read, narrowing)

    fun parseSeries(text: String): SeriesPage? = try {
        val page = JSONObject(text)
        val items = page.getJSONArray("items")
        SeriesPage((0 until items.length()).map { card(items.getJSONObject(it)) }, page.getInt("total"))
    } catch (_: JSONException) {
        null
    }

    /** One series as the shelf draws it, from `GET /series/{id}`. */
    fun parseCard(text: String): SeriesCard? = try { card(JSONObject(text)) } catch (_: JSONException) { null }

    /** Whether a card still belongs under the read filter chosen: a series just marked read leaves « Non lues ». */
    fun fits(card: SeriesCard, read: ReadFilter): Boolean = when (read) {
        ReadFilter.All -> true
        ReadFilter.InProgress -> card.started
        ReadFilter.Unread -> !card.started && !card.finished
        ReadFilter.Done -> card.finished
    }

    private fun card(row: JSONObject): SeriesCard {
        val count = row.optInt("entryCount", 0)
        val status = row.optString("readStatus", "UNREAD")
        val read = row.optDouble("readEntries", 0.0) + row.optDouble("partRead", 0.0)
        return SeriesCard(
            id = row.getString("id"),
            name = row.getString("name"),
            volumes = count,
            noun = Noun.of(count, row.optInt("ownedVolumes", 0), row.optString("medium").takeIf { it.isNotEmpty() }),
            started = status == "IN_PROGRESS",
            finished = status == "READ",
            howFar = if (count <= 0) 0f else (read / count).toFloat().coerceIn(0f, 1f),
        )
    }

    fun parseFacets(text: String): Map<Axis, List<Facet>>? = try {
        val facets = JSONObject(text)
        fun of(key: String): List<Facet> {
            val rows = facets.optJSONArray(key) ?: JSONArray()
            return (0 until rows.length()).map { Facet(rows.getJSONObject(it).getString("value"), rows.getJSONObject(it).optInt("count", 0)) }
        }
        mapOf(
            Axis.Medium to of("media"), Axis.Status to of("statuses"), Axis.Genre to of("genres"),
            Axis.Author to of("authors"), Axis.Publisher to of("publishers"), Axis.Language to of("languages"),
        )
    } catch (_: JSONException) {
        null
    }

    fun parseSearch(text: String): SearchResult? = try {
        val page = JSONObject(text)
        val items = page.getJSONArray("items")
        val hits = (0 until items.length()).map { hit(items.getJSONObject(it)) }
        SearchResult(hits, page.getInt("total"), page.optInt("fileTotal", 0))
    } catch (_: JSONException) {
        null
    }

    private fun text(row: JSONObject, key: String) = if (row.isNull(key)) null else row.optString(key)

    private fun hit(row: JSONObject) = Hit(
        kind = row.getString("kind"),
        id = row.getString("id"),
        label = row.getString("label"),
        seriesId = text(row, "seriesId"),
        seriesName = text(row, "seriesName"),
        entryId = text(row, "entryId"),
        entryKind = text(row, "entryKind"),
        entryNumber = if (row.isNull("entryNumber")) null else row.optDouble("entryNumber"),
        pages = if (row.isNull("entryPageCount")) null else row.optInt("entryPageCount"),
        chapterLabel = text(row, "chapterLabel"),
        approximate = row.optBoolean("approximate", false),
    )

    /** « Manga », « BD »: the words the desktop gives each medium; one it was not taught is shown as it came. */
    fun mediumWord(value: String) = when (value) {
        "manga" -> "Manga"; "bd" -> "BD"; "comics" -> "Comics"; "manhwa" -> "Manhwa"; "manhua" -> "Manhua"
        "webtoon" -> "Webtoon"; "artbook" -> "Artbook"; "other" -> Words.mediumOther()
        else -> value
    }

    fun statusWord(value: String) = Words.statusWord(value)

    /** The language codes a library carries, in words, in the language the person reads. */
    fun languageWord(value: String) = Words.languageName(value)

    fun facetWord(axis: Axis, value: String) = when (axis) {
        Axis.Medium -> mediumWord(value)
        Axis.Status -> statusWord(value)
        Axis.Language -> languageWord(value)
        else -> value
    }

    /** « Tome 1 », « Chapitre 98 » under a file's name. */
    fun fileLine(hit: Hit): String {
        val which = hit.chapterLabel ?: hit.entryNumber?.let { Words.entryLabel(hit.entryKind == "CHAPTER", it, null) }
        return listOfNotNull(hit.seriesName, which).joinToString(" · ")
    }
}
