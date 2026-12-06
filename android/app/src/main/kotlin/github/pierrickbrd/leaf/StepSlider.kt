package github.pierrickbrd.leaf

import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.width
import androidx.compose.ui.unit.IntOffset
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import kotlin.math.roundToInt

private val THUMB = 20.dp

/**
 * A line of eleven steps, 0 to [LAST_STEP], the desktop's `StepSlider`: a dot at each step, the one chosen
 * lit, and the names of its two ends under it. A touch or a drag anywhere on the line picks the nearest.
 */
@Composable
fun StepSlider(value: Int, label: String, ends: Pair<String, String>, onChange: (Int) -> Unit) {
    var widthPx by remember { mutableFloatStateOf(1f) }
    val density = androidx.compose.ui.platform.LocalDensity.current
    // The notches are centred on the line, inset by the thumb's radius so that the end ones are whole: a dot of each size
    // laid out side by side shifted every notch after the lit one, and the thumb stood off the mark it stood for.
    val inset = with(density) { THUMB.toPx() / 2 }
    fun stepOf(x: Float) = (((x - inset) / (widthPx - 2 * inset).coerceAtLeast(1f)).coerceIn(0f, 1f) * LAST_STEP).roundToInt()
    fun centre(step: Int) = inset + (widthPx - 2 * inset) * step / LAST_STEP
    Column(Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(2.dp)) {
        Box(
            Modifier.fillMaxWidth().height(36.dp).onSizeChanged { widthPx = it.width.toFloat().coerceAtLeast(1f) }
                .semantics { contentDescription = label }
                .pointerInput(Unit) { detectTapGestures { onChange(stepOf(it.x)) } }
                .pointerInput(Unit) { detectHorizontalDragGestures { change, _ -> change.consume(); onChange(stepOf(change.position.x)) } },
            contentAlignment = Alignment.CenterStart,
        ) {
            Box(Modifier.offset { IntOffset(inset.roundToInt(), 0) }.width(with(density) { (widthPx - 2 * inset).toDp() }).height(4.dp).clip(RoundedCornerShape(2.dp)).background(Leaf.colors.rule))
            Box(Modifier.offset { IntOffset(inset.roundToInt(), 0) }.width(with(density) { (centre(value) - inset).toDp() }).height(4.dp).clip(RoundedCornerShape(2.dp)).background(Leaf.colors.accent))
            repeat(LAST_STEP + 1) { at ->
                val size = if (at == value) THUMB else 8.dp
                val half = with(density) { size.toPx() / 2 }
                Box(Modifier.offset { IntOffset((centre(at) - half).roundToInt(), 0) }.size(size).background(if (at <= value) Leaf.colors.accent else Leaf.colors.rule, CircleShape))
            }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            Text(ends.first, style = Leaf.type.body12, color = Leaf.colors.inkFaint)
            Text(ends.second, style = Leaf.type.body12, color = Leaf.colors.inkFaint)
        }
    }
}
