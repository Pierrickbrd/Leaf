package github.pierrickbrd.leaf

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.offset
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.draw.clip
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp

/** The heading of a group of fields: small, in capitals, in the soft ink. */
@Composable
fun FormSection(title: String) {
    Text(title.uppercase(), style = Leaf.type.label13, color = Leaf.colors.inkSoft)
}

/** A line of words and an inline error, as a field shows it under itself. */
@Composable
fun FieldError(said: String) {
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
        Glyph(R.drawable.ic_error, Leaf.colors.alert, 18.dp)
        Text(said, style = Leaf.type.body13, color = Leaf.colors.alert)
    }
}

/** A label on the left and a switch on the right. */
@Composable
fun SwitchRow(label: String, on: Boolean, onChange: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth().height(44.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(label, style = Leaf.type.body14, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
        LeafSwitch(on, onChange)
    }
}

/**
 * One choice among a few, as a single piece: the washed, outlined zone of the chosen one slides to
 * the next with the same bounce as the switch, and the labels stay put.
 */
@Composable
fun <T> Segmented(options: List<Pair<T, String>>, chosen: T, onChoose: (T) -> Unit) {
    val shape = RoundedCornerShape(12.dp)
    val index = options.indexOfFirst { it.first == chosen }.coerceAtLeast(0)
    val place by animateFloatAsState(index.toFloat(), spring(dampingRatio = 0.55f, stiffness = 420f), label = "segment")
    BoxWithConstraints(
        Modifier.fillMaxWidth().height(48.dp).border(1.dp, Leaf.colors.rule, shape).clip(shape),
    ) {
        val cell = maxWidth / options.size
        Box(
            Modifier.offset(cell * place, 0.dp).size(cell, 48.dp).padding(3.dp)
                .background(Leaf.colors.accentWash, RoundedCornerShape(9.dp))
                .border(1.dp, Leaf.colors.accent, RoundedCornerShape(9.dp)),
        )
        Row(Modifier.fillMaxWidth()) {
            options.forEach { (value, label) ->
                Box(
                    Modifier.weight(1f).height(48.dp).clickable(indication = null, interactionSource = remember { MutableInteractionSource() }) { onChoose(value) },
                    contentAlignment = Alignment.Center,
                ) {
                    Text(label, style = Leaf.type.label14, color = if (value == chosen) Leaf.colors.accent else Leaf.colors.ink)
                }
            }
        }
    }
}

/** A small note with an information mark, for what holds without being a field. */
@Composable
fun InfoNote(text: String) {
    Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
        Glyph(R.drawable.ic_info, Leaf.colors.inkSoft, 18.dp)
        Text(text, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
    }
}

/** A number between two bounds, moved by a button on each side. */
@Composable
fun Stepper(value: Int, min: Int, max: Int, format: (Int) -> String, onChange: (Int) -> Unit) {
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        StepButton(R.drawable.ic_remove, value > min) { onChange(value - 1) }
        Text(
            format(value), style = Leaf.type.label15, color = Leaf.colors.ink,
            textAlign = TextAlign.Center, modifier = Modifier.weight(1f),
        )
        StepButton(R.drawable.ic_add, value < max) { onChange(value + 1) }
    }
}

@Composable
private fun StepButton(icon: Int, enabled: Boolean, onClick: () -> Unit) {
    val (press, _) = pressable(onClick, enabled)
    Box(
        Modifier.size(44.dp).then(press).alpha(if (enabled) 1f else 0.4f)
            .background(Leaf.colors.surface, CircleShape).border(1.dp, Leaf.colors.rule, CircleShape),
        contentAlignment = Alignment.Center,
    ) { Glyph(icon, Leaf.colors.ink, 22.dp) }
}

/**
 * The palette as a grid of discs. A colour another profile already has is faded and shows that
 * profile's initial, and cannot be chosen; the chosen one wears a ring.
 */
@Composable
fun ColorGrid(names: List<String>, chosen: String?, takenBy: Map<String, String>, onChoose: (String) -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
        names.chunked(8).forEach { row ->
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                row.forEach { name ->
                    val owner = takenBy[name]
                    val ring = if (name == chosen) Leaf.colors.ink else Color.Transparent
                    Box(
                        Modifier.size(40.dp).border(2.dp, ring, CircleShape).padding(4.dp)
                            .alpha(if (owner != null) 0.45f else 1f)
                            .background(Profiles.tint(name, Leaf.colors.dark), CircleShape)
                            .clickable(enabled = owner == null) { onChoose(name) },
                        contentAlignment = Alignment.Center,
                    ) {
                        if (owner != null) Text(owner, style = Leaf.type.label13, color = Leaf.colors.onAccent)
                    }
                }
            }
        }
    }
}
