package github.pierrickbrd.leaf

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.LruCache
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject

/** One page of a volume: the number the server knows it by, and its shape when the archive said it. */
data class PageInfo(val number: Int, val width: Int?, val height: Int?, val spread: Boolean)

/**
 * What the reader needs of a volume, asked once when it opens: the series it belongs to, its place in
 * it, its pages and chapters, and where the reader stood.
 */
class ReaderBook(
    val entry: Volume,
    val info: Info,
    val volumes: List<Volume>,
    val pages: List<PageInfo>,
    val chapters: List<ChapterMark>,
    /** The page index to open on. */
    val start: Int,
    /** The page index the server holds, or -1 when the reader had never opened it. */
    val held: Int,
    /** Opened again after being read to the end: the first write moves backwards and says so. */
    val finishedBefore: Boolean,
) {
    val last: Int get() = pages.size - 1
    val webtoon: Boolean get() = info.medium == "webtoon" || info.direction == "WEBTOON"

    /** The entry that follows this one in the series' own order, if there is one. */
    val next: Volume? get() = volumes.indexOfFirst { it.id == entry.id }.let { at -> if (at in 0 until volumes.size - 1) volumes[at + 1] else null }

    /** The way the pages turn: what the reader chose for this series, else what it declares. */
    val direction: ReadingDirection
        get() = when (info.chosenDirection ?: info.direction) {
            "RIGHT_TO_LEFT" -> ReadingDirection.RightToLeft
            "VERTICAL" -> ReadingDirection.Vertical
            else -> ReadingDirection.LeftToRight
        }
}

object ReaderModel {
    fun parsePages(body: String): List<PageInfo>? = try {
        val a = JSONArray(body)
        (0 until a.length()).map {
            val o = a.getJSONObject(it)
            PageInfo(
                o.getInt("number"),
                if (o.isNull("width")) null else o.optInt("width"),
                if (o.isNull("height")) null else o.optInt("height"),
                o.optBoolean("spread", false),
            )
        }
    } catch (_: Exception) { null }

    /** `null` for a volume never opened (204), a record otherwise. */
    fun parseProgress(body: String): Mark? = try {
        val o = JSONObject(body)
        Mark(o.getInt("page"), o.optInt("pageCount"), o.optBoolean("finished"))
    } catch (_: Exception) { null }

    /** The page to open on: where the reader was, the cover for a volume never opened or read to the end. */
    fun startOf(mark: Mark?, count: Int): Int =
        if (mark == null || mark.finished) 0 else mark.page.coerceIn(0, (count - 1).coerceAtLeast(0))

    /**
     * What to tell the server when the reader is on [page]. Every page turned is recorded, backwards too:
     * a reader gone back from page 46 to 40 and leaving must find 40 at the next opening, which the
     * server only does when told `rewind`. The last page is the end.
     */
    fun record(page: Int, count: Int, held: Int, rewindFirst: Boolean): JSONObject {
        val body = JSONObject().put("page", page)
        val rewind = rewindFirst || page < held
        if (page >= count - 1) body.put("finished", true) else if (rewind) body.put("finished", false)
        if (rewind) body.put("rewind", true)
        return body
    }

    /** Where chapters begin, from the page index of each, in order, ignoring the ones the file did not place. */
    fun starts(chapters: List<ChapterMark>): List<Int> = chapters.mapNotNull { it.startPage }.distinct().sorted()

    /** The chapter a page falls in: the last that begins on or before it. */
    fun chapterAt(chapters: List<ChapterMark>, page: Int): ChapterMark? =
        chapters.filter { it.startPage != null && it.startPage <= page }.maxByOrNull { it.startPage!! }

    /** The page to go to for the chapter before or after [page]; the beginning of this one is « before » when past it. */
    fun chapterStep(starts: List<Int>, page: Int, forward: Boolean, last: Int): Int =
        if (forward) starts.firstOrNull { it > page } ?: last
        else starts.lastOrNull { it < page } ?: 0

    suspend fun load(api: Api, seriesId: String, entryId: String, width: Int): ReaderBook? = withContext(Dispatchers.IO) {
        coroutineScope {
            fun get(path: String) = async { api.call("GET", path) as? Reply.Answered }
            val pages = get("/entries/$entryId/pages?width=$width")
            val chapters = get("/entries/$entryId/chapters")
            val progress = get("/entries/$entryId/progress")
            val standing = async { SeriesModel.standing(api, seriesId) }
            val list = pages.await()?.takeIf { it.status == 200 }?.body?.let { parsePages(it) } ?: return@coroutineScope null
            val series = standing.await() ?: return@coroutineScope null
            val entry = series.volumes.firstOrNull { it.id == entryId } ?: return@coroutineScope null
            val marks = progress.await()?.takeIf { it.status == 200 }?.body?.let { parseProgress(it) }
            ReaderBook(
                entry, series.info, series.volumes, list,
                chapters.await()?.takeIf { it.status == 200 }?.body?.let { SeriesModel.parseChapters(it) }.orEmpty(),
                startOf(marks, list.size), marks?.page ?: -1, marks?.finished == true,
            )
        }
    }
}

/**
 * The pages, decoded and kept while the reader is open, a few behind and a few ahead: asked for at the
 * width of the screen, which the server rounds up to its step and never upscales.
 */
object PageImages {
    private val kept = object : LruCache<String, Bitmap>(64 * 1024 * 1024) {
        override fun sizeOf(key: String, value: Bitmap) = value.byteCount
    }

    private fun key(entry: String, number: Int, width: Int) = "$entry/$number@$width"

    fun peek(entry: String, number: Int, width: Int): Bitmap? = kept.get(key(entry, number, width))

    fun forget() = kept.evictAll()

    fun load(api: Api, entry: String, number: Int, width: Int): Bitmap? {
        peek(entry, number, width)?.let { return it }
        val bytes = api.image("/entries/$entry/pages/$number?width=$width") ?: return null
        val bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.size) ?: return null
        kept.put(key(entry, number, width), bitmap)
        return bitmap
    }
}
