package github.pierrickbrd.leaf

import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.LayoutCoordinates
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.layout.onPlaced
import androidx.compose.ui.layout.positionInRoot

/**
 * What a scrolling page knows for its elements to leave by: where its top is, and a number that
 * changes when it scrolls (so that what reads it is drawn again).
 *
 * A gradient laid over the top of the page reads as a veil. Here each *element* goes, whole, as it
 * leaves, from the moment its top goes past the top of the page to the moment its bottom does: a
 * small one (a row, a tile) goes quickly, a tall one slowly, and none is gone while part of it is
 * still in the page.
 */
class Vanishing(val scrolled: () -> Int) {
    var top by mutableFloatStateOf(0f)
}

val LocalVanishing = staticCompositionLocalOf<Vanishing?> { null }

/** On the scrolling area: tells its elements where the top of the page is. */
fun Modifier.vanishingHost(host: Vanishing): Modifier = onGloballyPositioned { host.top = it.positionInRoot().y }

/** On an element of a page that scrolls: it fades, over its own height, as it goes past the top of the page. */
@Composable
fun Modifier.vanishes(): Modifier {
    val host = LocalVanishing.current ?: return this
    val where = remember { arrayOfNulls<LayoutCoordinates>(1) }
    return this
        .onPlaced { where[0] = it }
        .graphicsLayer {
            val scrolled = host.scrolled()
            val at = where[0]
            alpha = if (scrolled < 0 || at == null || !at.isAttached) 1f else {
                val height = at.size.height.toFloat()
                val left = at.positionInRoot().y + height - host.top
                (left / height.coerceAtLeast(1f)).coerceIn(0f, 1f)
            }
        }
}
