package github.pierrickbrd.leaf

import androidx.compose.runtime.getValue
import androidx.annotation.DrawableRes
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.asPaddingValues
import androidx.compose.foundation.layout.statusBars
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.text.input.TextFieldLineLimits
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.spring
import androidx.compose.foundation.layout.offset
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.scale
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp

/** An icon of the application's own set, tinted: the same glyphs as the desktop's. */
@Composable
fun Glyph(@DrawableRes id: Int, tint: Color, size: Dp = 24.dp, modifier: Modifier = Modifier) {
    androidx.compose.material3.Icon(painterResource(id), null, modifier.size(size), tint)
}

/** The top bar of the mockup: the surface colour, a rule under it, and the brand or a way back. */
@Composable
fun LeafBar(onBack: (() -> Unit)? = null, title: String? = null) {
    // A way back with a title replaces the brand; a way back without one sits beside it.
    // The status bar is tall and its icons sit in its upper half: the bar starts a little inside it,
    // so that the logo is not left floating far under them.
    val top = (WindowInsets.statusBars.asPaddingValues().calculateTopPadding() - 6.dp).coerceAtLeast(0.dp)
    Column(Modifier.fillMaxWidth().background(Leaf.colors.surface).padding(top = top)) {
        Row(
            Modifier.fillMaxWidth().height(46.dp).padding(horizontal = 16.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            if (onBack != null) {
                Box(
                    Modifier.size(40.dp).clickable(onClick = onBack),
                    contentAlignment = Alignment.CenterStart,
                ) { Glyph(R.drawable.ic_arrow_back, Leaf.colors.ink) }
            }
            if (title != null) {
                Text(title, style = Leaf.type.title20, color = Leaf.colors.ink)
            } else {
                Image(
                    painterResource(if (Leaf.colors.dark) R.drawable.leaf_mark_dark else R.drawable.leaf_mark_light),
                    null, Modifier.size(30.dp),
                )
                Text("Leaf", style = Leaf.type.title20, color = Leaf.colors.ink)
            }
        }
        Box(Modifier.fillMaxWidth().height(1.dp).background(Leaf.colors.rule.copy(alpha = 0.6f)))
    }
}

/** A surface that gives a little under the finger, as the mockup's pressed states do. */
@Composable
fun pressable(onClick: () -> Unit, enabled: Boolean = true): Pair<Modifier, Float> {
    val source = remember { MutableInteractionSource() }
    val pressed by source.collectIsPressedAsState()
    val scale by animateFloatAsState(if (pressed) 0.97f else 1f, tween(110), label = "press")
    return Modifier.scale(scale).clickable(source, null, enabled = enabled, onClick = onClick) to scale
}

@Composable
fun ChoiceCard(@DrawableRes icon: Int, title: String, help: String, onClick: () -> Unit) {
    val (press, _) = pressable(onClick)
    Row(
        Modifier
            .fillMaxWidth()
            .then(press)
            .background(Leaf.colors.surface, RoundedCornerShape(16.dp))
            .border(1.dp, Leaf.colors.rule.copy(alpha = 0.7f), RoundedCornerShape(16.dp))
            .padding(16.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        Box(
            Modifier.size(44.dp).background(Leaf.colors.accentWash, CircleShape),
            contentAlignment = Alignment.Center,
        ) { Glyph(icon, Leaf.colors.accent, 24.dp) }
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(3.dp)) {
            Text(title, style = Leaf.type.label15, color = Leaf.colors.ink)
            Text(help, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
        }
        Glyph(R.drawable.ic_chevron_right, Leaf.colors.inkSoft, 22.dp)
    }
}

@Composable
fun Card(content: @Composable () -> Unit) {
    Column(
        Modifier
            .fillMaxWidth()
            .background(Leaf.colors.surface, RoundedCornerShape(16.dp))
            .border(1.dp, Leaf.colors.rule.copy(alpha = 0.7f), RoundedCornerShape(16.dp))
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) { content() }
}

@Composable
fun LeafButton(label: String, enabled: Boolean, filled: Boolean = true, @DrawableRes icon: Int? = null, onClick: () -> Unit) {
    val (press, _) = pressable(onClick, enabled)
    val fill by animateFloatAsState(if (enabled) 1f else 0.45f, tween(200), label = "enabled")
    val shape = RoundedCornerShape(26.dp)
    val base = Modifier.fillMaxWidth().height(52.dp).then(press).alpha(fill)
    Row(
        if (filled) base.background(Leaf.colors.accent, shape)
        else base.background(Leaf.colors.surface, shape).border(1.dp, Leaf.colors.rule, shape),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(10.dp, Alignment.CenterHorizontally),
    ) {
        val ink = if (filled) Leaf.colors.onAccent else Leaf.colors.ink
        if (icon != null) Glyph(icon, ink, 22.dp)
        Text(label, style = Leaf.type.label15, color = ink)
    }
}

@Composable
fun LeafField(label: String, state: TextFieldState, placeholder: String, keyboard: KeyboardType, enabled: Boolean = true, help: String? = null, secret: Boolean = false) {
    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
        if (label.isNotEmpty()) Text(label, style = Leaf.type.label13, color = Leaf.colors.ink)
        Box(
            Modifier
                .fillMaxWidth()
                .background(Leaf.colors.paper, RoundedCornerShape(12.dp))
                .border(1.dp, Leaf.colors.rule, RoundedCornerShape(12.dp))
                .padding(horizontal = 14.dp, vertical = 14.dp),
        ) {
            if (state.text.isEmpty() && placeholder.isNotEmpty()) {
                Text(placeholder, style = Leaf.type.body14, color = Leaf.colors.inkFaint)
            }
            if (secret) {
                androidx.compose.foundation.text.BasicSecureTextField(
                    state = state,
                    enabled = enabled,
                    textStyle = Leaf.type.body14.copy(color = Leaf.colors.ink),
                    cursorBrush = SolidColor(Leaf.colors.accent),
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Password),
                    modifier = Modifier.fillMaxWidth(),
                )
            } else BasicTextField(
                state = state,
                enabled = enabled,
                lineLimits = TextFieldLineLimits.SingleLine,
                textStyle = Leaf.type.body14.copy(color = Leaf.colors.ink),
                cursorBrush = SolidColor(Leaf.colors.accent),
                keyboardOptions = KeyboardOptions(keyboardType = keyboard),
                modifier = Modifier.fillMaxWidth(),
            )
        }
        help?.let { Text(it, style = Leaf.type.body12, color = Leaf.colors.inkFaint) }
    }
}

/**
 * A switch with some life in it: the thumb stretches under the finger and springs past where it
 * is going before it settles, and the track takes its colour on the way. The thumb may overshoot
 * the track's end, but only under the border: it is clipped to the track, so it is never seen
 * on the other side of it.
 */
@Composable
fun LeafSwitch(on: Boolean, onChange: (Boolean) -> Unit) {
    val source = remember { MutableInteractionSource() }
    val pressed by source.collectIsPressedAsState()
    val bounce = spring<Float>(dampingRatio = 0.42f, stiffness = 380f)
    val travel by animateFloatAsState(if (on) 1f else 0f, bounce, label = "travel")
    val stretch by animateFloatAsState(if (pressed) 1f else 0f, spring(dampingRatio = 0.5f, stiffness = 600f), label = "stretch")
    val track by animateColorAsState(
        if (on) Leaf.colors.accent else Leaf.colors.onPaper, tween(220), label = "track",
    )
    val shape = RoundedCornerShape(16.dp)
    val width = 56.dp
    val height = 32.dp
    val thumb = 22.dp + 4.dp * travel.coerceIn(0f, 1.2f) + 8.dp * stretch
    val thumbHeight = 22.dp + 4.dp * travel.coerceIn(0f, 1f)
    val left = 4.dp + (width - 8.dp - thumb) * travel
    Box(
        Modifier
            .size(width, height)
            .background(track, shape)
            .border(1.dp, Leaf.colors.rule.copy(alpha = 0.8f * (1f - travel.coerceIn(0f, 1f))), shape)
            .clip(shape)
            .clickable(interactionSource = source, indication = null) { onChange(!on) },
    ) {
        Box(
            Modifier
                .offset(left, (height - thumbHeight) / 2)
                .size(thumb, thumbHeight)
                .background(if (on) Leaf.colors.onAccent else Leaf.colors.inkSoft, shape),
        )
    }
}
