package github.pierrickbrd.leaf

import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject

/** One volume (or chapter) the home offers: where it is, and how far the reader has got in it. */
data class Offer(
    val seriesId: String,
    val seriesName: String,
    val entryId: String,
    val label: String,
    val page: Int,
    val pageCount: Int,
    val inProgress: Boolean,
    /** The volume's own number, when its cover is the series' picture and says nothing of which one it is. */
    val coverNumber: String? = null,
    /** A strip has no pages to count: it is read from where it stands, and says which chapter it is. */
    val webtoon: Boolean = false,
    /** Whether the entry is a chapter, for the word written on a cover that is the series' picture. */
    val chapter: Boolean = false,
    /** « TOME » or « CHAPITRE » over the number, only when the edition mixes both, as the series page does. */
    val coverWord: String? = null,
) {
    /** 0 when nothing was read, 1 when finished: the bar under a cover. */
    val fraction: Float get() = if (pageCount <= 0) 0f else (page.toFloat() / pageCount).coerceIn(0f, 1f)
}

/** A series just added: what the empty-handed home shows instead of a reading. */
data class Added(val seriesId: String, val name: String, val volumes: Int, val noun: Noun = Noun.Volume, val addedAt: Long = 0)

/** What the home stands on, one case per screen of the mockup. */
sealed interface Home {
    data object Loading : Home
    data object Unreachable : Home
    /** The library holds nothing for this profile: no reading and no shelf either. */
    data object EmptyShelf : Home
    /** There is a shelf and no reading: the newest series stand in. */
    data class NothingStarted(val added: List<Added>) : Home
    /**
     * `resume` is absent when only the following volumes are known: nothing is in the middle. [added] is
     * the shelf's newest series, kept when there is so little to take up again that the page would end under it.
     */
    data class Reading(val resume: Offer?, val inProgress: List<Offer>, val upNext: List<Offer>, val added: List<Added> = emptyList()) : Home
}

/** Reads what `/next` and `/series` say into the home's cases; a broken answer is `null`. */
object HomeModel {
    /** How often the home is asked again while the application is in front, whichever place is shown: another device's reading reaches it no other way. */
    const val WATCH_MS = 10_000L

    private const val ADDED_LIMIT = 12
    private const val RECENT_MS = 30L * 24 * 60 * 60 * 1000

    fun parseNext(text: String): List<Offer>? = try {
        val rows = JSONArray(text)
        (0 until rows.length()).map { offer(rows.getJSONObject(it)) }
    } catch (_: JSONException) {
        null
    }

    /** `Api::numberOf` of the desktop: the number, else — a chapter — its sort key. */
    private fun shownNumber(entry: JSONObject): Double? = when {
        !entry.isNull("number") -> entry.optDouble("number")
        entry.optString("type") == "CHAPTER" && !entry.isNull("sortKey") -> entry.optDouble("sortKey")
        else -> null
    }

    /** What a series is made of: a strip or not, and whether its entries mix volumes and chapters. */
    data class Shape(val webtoon: Boolean, val mixed: Boolean)

    private val shapes = java.util.concurrent.ConcurrentHashMap<String, Shape>()

    /** What was kept is let go: the catalogue changed, and a series may have gained its first chapter. */
    fun forgetShapes() = shapes.clear()

    /** Asked once and kept: neither changes under a reader's hand. A series that cannot be read stays unasked. */
    private fun shapeOf(api: Api, seriesId: String): Shape {
        shapes[seriesId]?.let { return it }
        fun get(path: String) = api.found(path)
        val info = get("/series/$seriesId")?.let { SeriesModel.parseInfo(it) } ?: return Shape(false, false)
        val volumes = get("/series/$seriesId/entries")?.let { SeriesModel.parseVolumes(it) } ?: return Shape(info.webtoon, false)
        return Shape(info.webtoon, mixesKinds(volumes)).also { shapes[seriesId] = it }
    }

    /** Volumes and chapters in one edition: the case where a number alone does not say which it is. */
    fun mixesKinds(volumes: List<Volume>) = volumes.any { it.chapter } && volumes.any { !it.chapter }

    private fun offer(row: JSONObject): Offer {
        val entry = row.getJSONObject("entry")
        val progress = row.optJSONObject("progress")
        val inProgress = row.getString("reason") == "IN_PROGRESS"
        return Offer(
            seriesId = row.getString("seriesId"),
            seriesName = row.getString("seriesName"),
            entryId = entry.getString("id"),
            label = Words.entryLabel(
                chapter = entry.optString("type") == "CHAPTER",
                number = shownNumber(entry),
                title = if (entry.isNull("title")) null else entry.optString("title"),
            ),
            page = progress?.optInt("page", 0) ?: 0,
            pageCount = progress?.optInt("pageCount", 0) ?: entry.optInt("pageCount", 0),
            inProgress = inProgress,
            coverNumber = if (entry.optBoolean("borrowedCover", false)) shownNumber(entry)?.let { Words.numberWord(it) } else null,
            chapter = entry.optString("type") == "CHAPTER",
            // Said by the server on every line: a webtoon beyond the sixth is drawn without pages as well.
            webtoon = row.optString("seriesMedium") == "webtoon",
        )
    }

    fun parseAdded(text: String): Pair<List<Added>, Int>? = try {
        val page = JSONObject(text)
        val items = page.getJSONArray("items")
        (0 until items.length()).map {
            val row = items.getJSONObject(it)
            Added(row.getString("id"), row.getString("name"), row.optInt("entryCount", 0), Noun.of(row.optInt("entryCount", 0), row.optInt("ownedVolumes", 0), row.optString("medium").takeIf { m -> m.isNotEmpty() }), if (row.isNull("addedAt")) 0 else row.optLong("addedAt", 0))
        } to page.getInt("total")
    } catch (_: JSONException) {
        null
    }

    /**
     * « Reprendre » is the first line the server offers, which is the series read last: the volume still
     * open in it, or — the volume just finished — the one that follows. A half-read volume of another series
     * left earlier must not stand in front of that. The other readings in the middle fill « En cours », and
     * what follows a finished volume « À suivre ». Without any of them the shelf's newest series stand in,
     * and without a shelf the library is said to be empty.
     */
    fun settle(next: List<Offer>, added: Pair<List<Added>, Int>?, now: Long = System.currentTimeMillis()): Home {
        val resume = next.firstOrNull()
        if (resume != null) {
            val rest = next.drop(1)
            return Home.Reading(resume, rest.filter { it.inProgress }, rest.filter { !it.inProgress }, recent(added?.first.orEmpty(), now))
        }
        return if (added == null || added.second == 0) Home.EmptyShelf else Home.NothingStarted(added.first)
    }

    /** The series that arrived within the last thirty days, newest first: a shelf that did not change in a month has nothing new to say. */
    private fun recent(added: List<Added>, now: Long) = added.filter { it.addedAt >= now - RECENT_MS }.take(ADDED_LIMIT)

    /**
     * What the home offers of one series now: the volume open in the middle, else the one that follows
     * a finished volume, else nothing (not begun, or all read).
     */
    fun offerOf(s: SeriesModel.Standing): Offer? {
        val started = s.marks.values.any { it.finished || it.page > 0 }
        if (!started) return null
        val target = SeriesModel.target(s.volumes, s.marks) ?: return null
        if (target.go == Go.Again) return null
        val v = target.volume
        val mark = s.marks[v.id]
        return Offer(
            seriesId = s.info.id, seriesName = s.info.name, entryId = v.id,
            label = Words.entryLabel(v.chapter, v.shown, v.title),
            page = mark?.page ?: 0, pageCount = mark?.pages?.takeIf { it > 0 } ?: v.pages,
            inProgress = target.go == Go.Resume,
            coverNumber = if (v.borrowedCover) v.shown?.let { Words.numberWord(it) } else null,
            webtoon = s.info.webtoon,
            chapter = v.chapter,
            coverWord = if (v.borrowedCover && mixesKinds(s.volumes)) Words.coverWord(v.chapter) else null,
        )
    }

    /**
     * The home with one series' offer replaced and nothing else touched, or `null` when the change
     * leaves nothing to stand on (a reload then says what the home becomes).
     */
    fun patched(home: Home, seriesId: String, offer: Offer?): Home? {
        if (home !is Home.Reading) return null
        // As the server orders them: the series just acted on is the one read last, so it leads whatever it offers.
        val kept = (listOfNotNull(home.resume) + home.inProgress + home.upNext).filter { it.seriesId != seriesId }
        val now = listOfNotNull(offer) + kept
        if (now.isEmpty()) return null
        return (settle(now, null) as? Home.Reading)?.copy(added = home.added)
    }

    /**
     * What the home becomes when [loaded] comes back while it shows [standing]: an answer that is only « nobody
     * answers » does not blank a home that is drawn — the last answer stays on screen, as the screens say — and only a
     * home with nothing to stand on takes it. A connection that dropped for a moment emptied the home of the book
     * being read (7 December 2026).
     */
    fun keeping(standing: Home, loaded: Home): Home =
        if (loaded == Home.Unreachable && standing != Home.Loading && standing != Home.Unreachable) standing else loaded

    /** What the screen asks the server, in one place so a test can name it. */
    fun load(api: Api): Home {
        val listed = api.found("/next?limit=20")?.let { parseNext(it) } ?: return Home.Unreachable
        val next = listed.mapIndexed { at, o ->
            if (at >= 6) o else shapeOf(api, o.seriesId).let { shape ->
                o.copy(webtoon = o.webtoon || shape.webtoon, coverWord = if (shape.mixed && o.coverNumber != null) Words.coverWord(o.chapter) else null)
            }
        }
        // Always asked: the newest series stand under what is taken up again, as well as in its place.
        val added = api.found("/series?sort=added&size=$ADDED_LIMIT")?.let { parseAdded(it) }
        return settle(next, added)
    }
}
