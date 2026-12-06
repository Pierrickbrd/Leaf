package github.pierrickbrd.leaf

import androidx.compose.foundation.border
import androidx.annotation.DrawableRes
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp

/** A pill that says one choice: lit in the accent when it is the one, quiet otherwise. */
@Composable
fun Chip(label: String, on: Boolean, onClick: () -> Unit) {
    Box(
        Modifier.height(36.dp).defaultMinSize(minWidth = 48.dp)
            .background(if (on) Leaf.colors.accent else Leaf.colors.onPaper, RoundedCornerShape(18.dp))
            .clickable(remember { MutableInteractionSource() }, indication = null, onClick = onClick)
            .padding(horizontal = 14.dp),
        contentAlignment = Alignment.Center,
    ) {
        Text(label, style = Leaf.type.label13, color = if (on) Leaf.colors.onAccent else Leaf.colors.ink, maxLines = 1)
    }
}

/** A square button of the page's header or of its chip row: an icon on a pill of its own. */
@Composable
fun IconPill(@DrawableRes icon: Int, lit: Boolean = false, onClick: () -> Unit) {
    Box(
        Modifier.size(36.dp)
            .background(if (lit) Leaf.colors.accentWash else Leaf.colors.onPaper, RoundedCornerShape(18.dp))
            .clickable(remember { MutableInteractionSource() }, indication = null, onClick = onClick),
        contentAlignment = Alignment.Center,
    ) { Glyph(icon, if (lit) Leaf.colors.accent else Leaf.colors.inkSoft, 20.dp) }
}

/**
 * A tab of a strip under the page's title, as the desktop's settings and search have them: text
 * only, an outline in the accent when it is the one shown. The search and the settings use this one.
 */
@Composable
fun PillTab(text: String, on: Boolean, padding: androidx.compose.ui.unit.Dp = 14.dp, onClick: () -> Unit) {
    androidx.compose.foundation.layout.Box(
        Modifier.height(34.dp)
            .then(if (on) Modifier.border(1.dp, Leaf.colors.accent, androidx.compose.foundation.shape.RoundedCornerShape(17.dp)) else Modifier)
            .clickable(remember { androidx.compose.foundation.interaction.MutableInteractionSource() }, indication = null, onClick = onClick)
            .padding(horizontal = padding),
        contentAlignment = Alignment.Center,
    ) {
        androidx.compose.material3.Text(text, maxLines = 1, softWrap = false, style = Leaf.type.label13, color = if (on) Leaf.colors.accent else Leaf.colors.inkSoft)
    }
}
