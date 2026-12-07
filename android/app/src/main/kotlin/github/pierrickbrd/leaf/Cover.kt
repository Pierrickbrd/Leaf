package github.pierrickbrd.leaf

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.LruCache
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.ui.unit.sp
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/**
 * Covers, fetched with the device's key and kept in memory for as long as the application runs.
 * A cover is asked for at 400 px: the server rounds up to a step of 200 and never upscales, so
 * two tiles of one series share the answer, and a phone's tile never pulls a page's full size.
 */
object Covers {
    private const val WIDTH = 400
    private val kept = object : LruCache<String, Bitmap>(24 * 1024 * 1024) {
        override fun sizeOf(key: String, value: Bitmap) = value.byteCount
    }

    fun ofEntry(id: String) = "/entries/$id/cover?width=$WIDTH"
    fun ofSeries(id: String) = "/series/$id/cover?width=$WIDTH"

    fun peek(path: String): Bitmap? = kept.get(path)

    /** What a personal library showed is not kept once it is left. */
    fun forget() = kept.evictAll()

    fun load(api: Api, path: String): Bitmap? {
        if (path.isEmpty()) return null // a step of a way whose series is not known draws its initial, and asks for nothing
        kept.get(path)?.let { return it }
        val bytes = api.image(path) ?: return null
        val bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.size) ?: return null
        kept.put(path, bitmap)
        return bitmap
    }
}

/** The corner of every cover, as the desktop's `Theme.coverRadius`. */
private val COVER_RADIUS = 12.dp

/** The desktop's `Theme.coverAccent`: the same vivid green on a cover in both themes. */
private val COVER_ACCENT = Color(0xFF2FB98B)

/**
 * A cover dressed as the desktop dresses one (`RoundedCover`, `CoverVeil`, `ReadBar`, `CoverSkin`):
 * rounded to twelve, a soft shadow, a shade along the foot that gives the bar a ground, the bar
 * itself when the reading is started, and two hairlines — a dark one all round and a pale one on
 * the top edge, the light a book catches. A volume that borrows its series' picture carries its
 * number on the foot, over a stronger shade, since the picture does not say which volume it is.
 *
 * While the picture comes the block is blank, and the initial only stands for a cover that does
 * not exist: a letter drawn first and then painted over is two things shown for one.
 */
@Composable
fun Cover(
    api: Api, path: String, name: String, modifier: Modifier = Modifier,
    progress: Float? = null, number: String? = null, word: String? = null,
) {
    val gate = LocalCoverGate.current
    val asked by produceState<Pair<Boolean, Bitmap?>>(Covers.peek(path)?.let { true to it } ?: (false to null), path) {
        // A cover already kept is not waited for; one that has to come is counted until it has.
        val wait = gate != null && Covers.peek(path) == null
        if (wait) gate.begin()
        try {
            value = true to withContext(Dispatchers.IO) { Covers.load(api, path) }
        } finally {
            if (wait) gate.end()
        }
    }
    val bitmap = asked.second
    val shape = RoundedCornerShape(COVER_RADIUS)
    val dark = Leaf.colors.dark
    val tint = remember(name, dark) { Profiles.tint(tintName(name), dark) }
    Box(modifier.shadow(6.dp, shape, clip = false)) {
        Box(Modifier.fillMaxSize().clip(shape).background(Leaf.colors.onPaper)) {
            if (bitmap != null) {
                Image(bitmap.asImageBitmap(), null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
            } else if (asked.first) {
                Box(Modifier.fillMaxSize().background(tint), contentAlignment = Alignment.Center) {
                    Text(name.trim().take(1).uppercase(), style = Leaf.type.title44, color = Leaf.colors.onAccent)
                }
            }
            // 64 of 224, or half the cover under a number: the mockup's shares of it.
            val full = number != null
            Box(
                Modifier.fillMaxWidth().fillMaxHeight(if (full) 0.5f else 64f / 224f).align(Alignment.BottomCenter)
                    .background(Brush.verticalGradient(listOf(Color.Transparent, Color.Black.copy(alpha = if (full) 0.72f else 0.38f)))),
            )
            if (number != null) CoverNumber(number, word, bitmap)
            if (progress != null) {
                Box(Modifier.align(Alignment.BottomCenter).fillMaxWidth().height(4.dp).background(Color.Black.copy(alpha = 0.45f))) {
                    Box(Modifier.fillMaxHeight().fillMaxWidth(progress.coerceIn(0.04f, 1f)).background(COVER_ACCENT))
                }
            }
            Box(Modifier.fillMaxSize().border(1.dp, Color.Black.copy(alpha = 0.35f), shape))
            Box(
                Modifier.align(Alignment.TopCenter).fillMaxWidth().padding(horizontal = COVER_RADIUS / 2, vertical = 1.dp)
                    .height(1.dp).background(Color.White.copy(alpha = 0.10f)),
            )
        }
    }
}

/** The same series, the same colour, on every launch: a hash of the name, not a random pick. */
internal fun tintName(name: String): String {
    val colors = Profiles.colors
    return colors[Math.floorMod(name.hashCode(), colors.size)]
}

/**
 * A volume's number over the foot of the series' cover it borrows, as the desktop's `CoverNumber`: large, at the
 * bottom left, sized with the cover (44 at 150 wide), with the word above it when the edition holds both volumes
 * and chapters. White, or dark over a picture whose foot is pale even under the veil (`CoverTone`).
 */
@Composable
internal fun BoxScope.CoverNumber(number: String, word: String?, bitmap: Bitmap?) {
    val light = remember(bitmap) { bitmap?.let { lightUnderVeil(it) } ?: false }
    val ink = if (light) Color(0xFF1A1D1B) else Color.White
    androidx.compose.foundation.layout.BoxWithConstraints(Modifier.matchParentSize()) {
        val unit = maxWidth.value / 150f
        Column(
            Modifier.align(Alignment.BottomStart).padding(start = (10 * unit).dp, bottom = (10 * unit).dp),
            verticalArrangement = Arrangement.spacedBy((-2 * unit).dp),
        ) {
            if (word != null) Text(
                word, style = Leaf.type.title20.copy(fontSize = (14 * unit).sp, letterSpacing = (0.6 * unit).sp), color = ink.copy(alpha = 0.88f),
            )
            Text(number, style = Leaf.type.title44.copy(fontSize = (44 * unit).sp, lineHeight = (44 * unit).sp), color = ink)
        }
    }
}

/** `CoverTone::lightUnderVeil` of the desktop: whether the band the number sits on is pale enough, once veiled, for dark ink to read better. */
internal fun lightUnderVeil(cover: Bitmap): Boolean {
    fun linear(c: Double) = if (c <= 0.04045) c / 12.92 else Math.pow((c + 0.055) / 1.055, 2.4)
    val small = Bitmap.createScaledBitmap(cover, 48, (48.0 * cover.height / cover.width).toInt().coerceAtLeast(1), true)
    val h = small.height
    var total = 0.0
    var counted = 0
    for (y in (h * 0.75).toInt() until minOf(Math.ceil(h * 0.96).toInt(), h)) {
        val down = (y + 0.5) / h
        val left = 1.0 - 0.72 * ((down - 0.5) / 0.5).coerceIn(0.0, 1.0)
        for (x in 0 until small.width) {
            val p = small.getPixel(x, y)
            total += 0.2126 * linear(android.graphics.Color.red(p) / 255.0 * left) + 0.7152 * linear(android.graphics.Color.green(p) / 255.0 * left) + 0.0722 * linear(android.graphics.Color.blue(p) / 255.0 * left)
            counted++
        }
    }
    if (counted == 0) return false
    val under = total / counted
    return (under + 0.05) / (0.0118 + 0.05) > 1.05 / (under + 0.05)
}
