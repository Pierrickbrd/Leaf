package github.pierrickbrd.leaf

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Deferred
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject

/** One volume (or chapter) of a series, as its page lists it. */
data class Volume(
    val id: String, val chapter: Boolean, val number: Double?, val title: String?, val pages: Int, val published: String?,
    val authors: List<String> = emptyList(), val artists: List<String> = emptyList(),
    val isbn: String? = null, val summary: String? = null, val file: String? = null, val size: Long = 0, val addedAt: Long = 0,
    val borrowedCover: Boolean = false, val chapters: Int = 0,
    /** What orders it in the edition: for a chapter with no number of its own, the chapter it is (see [shown]). */
    val sortKey: Double? = null,
)

/**
 * The number a volume is called by, as the desktop's `Api::numberOf`: its own, else — a chapter — the chapter it is,
 * which is what `sortKey` holds. A webtoon's chapters arrive with no `number` at all, and went by none.
 */
val Volume.shown: Double? get() = number ?: if (chapter) sortKey else null

/** A stretch of the series a name is given to; one with children is a saga, one without is an arc. */
data class Arc(val id: String, val name: String, val unit: String, val from: Double, val to: Double, val position: Int, val parentId: String?)

/** How far the reader stands in one entry. */
data class Mark(val page: Int, val pages: Int, val finished: Boolean)

/** A marker inside a volume: what it is called and the page it begins on (counted from 0), when the file says. */
data class ChapterMark(val label: String, val startPage: Int?)

/** A series that is not this one, offered under « Voir aussi ». */
data class Related(val id: String, val workId: String, val name: String, val line: String, val edition: Boolean)

data class Info(
    val id: String, val workId: String, val name: String, val universe: String?,
    val authors: List<String>, val artists: List<String>,
    val medium: String?, val status: String?, val publisher: String?, val language: String?,
    val summary: String?, val genres: List<String>,
    val direction: String?, val chosenDirection: String?,
    val entries: Int, val read: Int, val owned: Int = 0,
    /** Beside the name, because `/universes/{id}/orders` is addressed by id. */
    val universeId: String? = null,
) {
    val noun: Noun get() = Noun.of(entries, owned, medium)

    /**
     * Read as a strip: its medium says so. The contract knows no direction of that name (`LEFT_TO_RIGHT`, `RIGHT_TO_LEFT`,
     * `VERTICAL`), and the clause that read one was a branch nothing a server sends could reach.
     */
    val webtoon: Boolean get() = medium == "webtoon"
}

data class Detail(
    val info: Info, val volumes: List<Volume>, val arcs: List<Arc>, val marks: Map<String, Mark>,
    val editions: List<Related>, val sameUniverse: List<Related>,
    /** Every series of the universe, this one and its editions included: what a step of a way is drawn from. */
    val universe: List<Related> = emptyList(),
    /** The ways the universe declares through its works, usually none. */
    val orders: List<Order> = emptyList(),
)

/**
 * What the page shows once a mark is made, before the server has answered: the volume (or all of them,
 * with [only] null) read or not, and the count that follows. The answer then replaces it.
 */
fun Detail.marked(finished: Boolean, only: Volume?): Detail {
    val targets = if (only == null) volumes else listOf(only)
    val now = marks + targets.associate { v ->
        val old = marks[v.id]
        v.id to Mark(if (finished) v.pages else 0, v.pages.takeIf { it > 0 } ?: (old?.pages ?: 0), finished)
    }
    return copy(info = info.copy(read = volumes.count { now[it.id]?.finished == true }), marks = now)
}

/** One line of the list of volumes: a header for a saga or an arc, or a volume. */
sealed interface Line {
    data class Saga(val arc: Arc, val collapsed: Boolean) : Line
    data class Stretch(val arc: Arc) : Line
    data class Row(val volume: Volume) : Line
}

/** What the button at the foot of the page does. */
enum class Go { Resume, Start, Again }
data class Target(val volume: Volume, val go: Go, val page: Int)

object SeriesModel {
    private fun text(o: JSONObject, key: String): String? = if (o.isNull(key)) null else o.optString(key).takeIf { it.isNotBlank() }
    private fun words(o: JSONObject, key: String): List<String> =
        o.optJSONArray(key)?.let { a -> (0 until a.length()).map { a.getString(it) } }.orEmpty()

    fun parseInfo(body: String): Info? = try {
        val o = JSONObject(body)
        Info(
            id = o.getString("id"), workId = o.optString("workId"), name = o.getString("name"),
            universe = text(o, "universe"), universeId = text(o, "universeId"),
            authors = words(o, "authors"), artists = words(o, "artists"),
            medium = text(o, "medium"), status = text(o, "status"), publisher = text(o, "publisher"),
            language = text(o, "language"), summary = text(o, "summary"), genres = words(o, "genres"),
            direction = text(o, "readingDirection"), chosenDirection = text(o, "readingDirectionChosen"),
            entries = o.optInt("entryCount", 0), read = o.optInt("readEntries", 0), owned = o.optInt("ownedVolumes", 0),
        )
    } catch (_: JSONException) { null }

    fun parseVolumes(body: String): List<Volume>? = try {
        val a = JSONArray(body)
        (0 until a.length()).map {
            val o = a.getJSONObject(it)
            Volume(
                o.getString("id"), o.optString("type") == "CHAPTER",
                if (o.isNull("number")) null else o.optDouble("number"),
                text(o, "title"), o.optInt("pageCount", 0), text(o, "publishedOn"),
                words(o, "authors"), words(o, "artists"), text(o, "isbn"), text(o, "summary"), text(o, "file"),
                o.optLong("size", 0), if (o.isNull("addedAt")) 0 else o.optLong("addedAt", 0), o.optBoolean("borrowedCover", false), o.optInt("chapterCount", 0),
                if (o.isNull("sortKey")) null else o.optDouble("sortKey"),
            )
        }
    } catch (_: JSONException) { null }

    fun parseChapters(body: String): List<ChapterMark>? = try {
        val a = JSONArray(body)
        (0 until a.length()).map {
            val o = a.getJSONObject(it)
            val said = listOfNotNull(text(o, "label"), text(o, "title")).joinToString(" · ")
            ChapterMark(said.ifEmpty { o.optString("raw") }, if (o.isNull("startPage")) null else o.optInt("startPage"))
        }
    } catch (_: JSONException) { null }

    fun parseArcs(body: String): List<Arc>? = try {
        val a = JSONArray(body)
        (0 until a.length()).map {
            val o = a.getJSONObject(it)
            Arc(
                o.getString("id"), o.getString("name"), o.optString("unit"), o.optDouble("from"), o.optDouble("to"),
                o.optInt("position"), text(o, "parentId"),
            )
        }
    } catch (_: JSONException) { null }

    fun parseMarks(body: String): Map<String, Mark>? = try {
        val a = JSONArray(body)
        (0 until a.length()).associate {
            val o = a.getJSONObject(it)
            o.getString("entryId") to Mark(o.optInt("page"), o.optInt("pageCount"), o.optBoolean("finished"))
        }
    } catch (_: JSONException) { null }

    fun parseRelated(body: String, notThese: Set<String>): List<Related> = try {
        val items = JSONObject(body).getJSONArray("items")
        (0 until items.length()).map { items.getJSONObject(it) }.filter { it.getString("id") !in notThese }.map {
            val by = words(it, "authors").joinToString(", ")
            Related(
                it.getString("id"), it.optString("workId"), it.getString("name"),
                listOf(by, Noun.of(it.optInt("entryCount", 0), it.optInt("ownedVolumes", 0), text(it, "medium")).counted(it.optInt("entryCount", 0))).filter { s -> s.isNotEmpty() }.joinToString(" · "),
                text(it, "edition") != null,
            )
        }
    } catch (_: JSONException) { emptyList() }

    /**
     * The page of a series: the series, its entries and its arcs, where the reader stands, and what
     * else there is of it, asked together. The first three are the page, and any of them missing is
     * a page that cannot be drawn; the others only add to it.
     */
    suspend fun load(api: Api, id: String): Detail? = withContext(Dispatchers.IO) {
        coroutineScope {
            fun get(path: String) = async { api.found(path) }
            val asked = begin(api, id)
            val arcs = get("/series/$id/arcs")
            val standing = asked.read() ?: return@coroutineScope null
            val i = standing.info
            val editions = get("/series?work=${java.net.URLEncoder.encode(i.workId, "UTF-8")}&size=50")
            // Every match (`size=0`): a way missing its third step is not a shorter way, it is a wrong one.
            val universe = i.universe?.let { get("/series?universe=${java.net.URLEncoder.encode(it, "UTF-8")}&size=0") }
            val ways = i.universeId?.let { get("/universes/${java.net.URLEncoder.encode(it, "UTF-8")}/orders") }
            val sameWork = editions.await()?.let { parseRelated(it, setOf(id)) }.orEmpty()
            // A series of the same work is an edition, and is not shown a second time as « same universe ».
            val all = universe?.await()?.let { parseRelated(it, emptySet()) }.orEmpty()
            val others = all.filter { r -> r.id != id && sameWork.none { it.id == r.id } }
            Detail(
                i, standing.volumes, arcs.await()?.let { parseArcs(it) }.orEmpty(), standing.marks, sameWork, others,
                all, ways?.await()?.let { ReadingOrders.parse(it) }.orEmpty(),
            )
        }
    }

    /** What a series stands at: its name and where each volume is read, asked alone and in parallel. */
    data class Standing(val info: Info, val volumes: List<Volume>, val marks: Map<String, Mark>)

    /** The three requests every use of a series makes, begun together: [load] adds to them, [standing] is them. */
    private class Asked(val info: Deferred<String?>, val entries: Deferred<String?>, val marks: Deferred<String?>) {
        suspend fun read(): Standing? {
            val i = info.await()?.let { parseInfo(it) } ?: return null
            val volumes = entries.await()?.let { parseVolumes(it) }?.let { named(it, i.webtoon) } ?: return null
            return Standing(i, volumes, marks.await()?.let { parseMarks(it) }.orEmpty())
        }
    }

    private fun CoroutineScope.begin(api: Api, id: String) =
        Asked(async { api.found("/series/$id") }, async { api.found("/series/$id/entries") }, async { api.found("/series/$id/progress") })

    suspend fun standing(api: Api, id: String): Standing? = withContext(Dispatchers.IO) { coroutineScope { begin(api, id).read() } }

    /** What a file called by its hash (« 4ea6773cb7ddb83d ») is given as a title: nothing, it names nothing. */
    private val hashName = Regex("[0-9a-f]{16,}")

    /**
     * A file with no number is counted by its place in the list, and one whose title is only its hash
     * has none: a webtoon's chapters arrive that way, and the page showed sixteen hexadecimal digits
     * where « Chapitre 12 » belongs.
     */
    fun named(volumes: List<Volume>, webtoon: Boolean): List<Volume> = volumes.mapIndexed { at, v ->
        v.copy(
            title = v.title?.takeUnless { hashName.matches(it) },
            number = v.number ?: (if (v.chapter || webtoon) v.sortKey else null) ?: (at + 1).toDouble(),
            chapter = v.chapter || (webtoon && v.number == null),
        )
    }

    /**
     * The volumes in reading order with their sagas and arcs between them. A saga is an arc that has
     * arcs under it; its volumes stay out of the list while it is folded. Only arcs counted in volumes
     * are drawn here: one counted in chapters can start or end inside a volume, and a header cannot.
     */
    fun lines(volumes: List<Volume>, arcs: List<Arc>, folded: Set<String>): List<Line> {
        val byVolume = arcs.filter { it.unit == "VOLUME" }
        val children = byVolume.filter { it.parentId != null }.groupBy { it.parentId }
        val tops = byVolume.filter { it.parentId == null }.sortedBy { it.position }
        val out = ArrayList<Line>()
        var saga: Arc? = null
        var stretch: Arc? = null
        for (v in volumes) {
            val place = placeOf(v, tops, children)
            if (place.top?.id != saga?.id) {
                saga = place.top
                stretch = null
                place.opening(folded)?.let { out.add(it) }
            }
            if (place.foldedAway(folded)) continue
            if (place.inner?.id != stretch?.id) {
                stretch = place.inner
                place.inner?.let { out.add(Line.Stretch(it)) }
            }
            out.add(Line.Row(v))
        }
        return out
    }

    /** Where a volume stands among the arcs: the one it is under, the stretch inside it, and whether that one is only a stretch. */
    private class Place(val top: Arc?, val inner: Arc?, val asArc: Boolean) {
        /** The header drawn above the volume that opens its arc, if it has one. */
        fun opening(folded: Set<String>): Line? = top?.let { if (asArc) Line.Stretch(it) else Line.Saga(it, it.id in folded) }

        /** A volume of a saga that is folded is left out of the list. */
        fun foldedAway(folded: Set<String>) = top != null && !asArc && top.id in folded
    }

    private fun placeOf(v: Volume, tops: List<Arc>, children: Map<String?, List<Arc>>): Place {
        val n = v.number ?: return Place(null, null, false)
        val top = tops.firstOrNull { n in it.from..it.to } ?: return Place(null, null, false)
        val below = children[top.id]
        return Place(top, below?.firstOrNull { n in it.from..it.to }, below.isNullOrEmpty())
    }

    /** Where the button leads: the volume open in the middle, else the first not finished, else the first again. */
    fun target(volumes: List<Volume>, marks: Map<String, Mark>): Target? {
        if (volumes.isEmpty()) return null
        volumes.firstOrNull { marks[it.id]?.let { m -> m.page > 0 && !m.finished } == true }
            ?.let { return Target(it, Go.Resume, marks.getValue(it.id).page) }
        volumes.firstOrNull { marks[it.id]?.finished != true }
            ?.let { return Target(it, Go.Start, 0) }
        return Target(volumes.first(), Go.Again, 0)
    }

    /** « 2000 – 2021 », or a single year; nothing when no volume says when it came out. */
    fun years(volumes: List<Volume>): String? {
        val all = volumes.mapNotNull { it.published?.take(4)?.toIntOrNull() }
        if (all.isEmpty()) return null
        val a = all.min()
        val b = all.max()
        return if (a == b) "$a" else "$a – $b"
    }
}

/**
 * The pages of series already opened, kept in memory, so that opening one again draws what it showed
 * and asks the server again behind it. Opened a second time, a series showed its skeleton each time:
 * four requests waited for, for a page the reader had just left.
 *
 * Kept per library and per profile — the reading marks are the profile's, and a personal library is not
 * the common one — and never on the disk: nothing of a personal library outlives the application. The
 * last [LIMIT] only, which is a few lines per volume.
 */
object SeriesCache {
    private const val LIMIT = 40
    private val kept = object : LinkedHashMap<String, Detail>(16, 0.75f, true) {
        override fun removeEldestEntry(eldest: MutableMap.MutableEntry<String, Detail>?) = size > LIMIT
    }

    private fun key(library: String?, profile: String?, id: String) = "${library.orEmpty()}|${profile.orEmpty()}|$id"

    @Synchronized fun get(library: String?, profile: String?, id: String): Detail? = kept[key(library, profile, id)]
    @Synchronized fun put(library: String?, profile: String?, id: String, detail: Detail) { kept[key(library, profile, id)] = detail }
    @Synchronized fun forget() = kept.clear()
}

/** The sagas folded when a series is opened: all but the one the reader is in, so that a long series opens where it is read. */
fun foldedAtOpening(detail: Detail): Set<String> {
    val now = SeriesModel.target(detail.volumes, detail.marks)?.volume?.number
    return detail.arcs.filter { a -> a.parentId == null && detail.arcs.any { it.parentId == a.id } }
        .filter { a -> now == null || now !in a.from..a.to }.map { it.id }.toSet()
}
