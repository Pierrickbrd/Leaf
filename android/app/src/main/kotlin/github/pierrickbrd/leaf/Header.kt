package github.pierrickbrd.leaf

import androidx.compose.foundation.Image
import androidx.compose.ui.graphics.Color
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.border
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp

/** The way into the personal library, when this profile may have one: what the header shows beside who reads. */
class PersonalButton(val open: Boolean, val onClick: () -> Unit)

val LocalPersonal = compositionLocalOf<PersonalButton?> { null }

/**
 * The head of each of the places in the bar, one and the same for all of them: the title on the
 * left — the logo and the name of the application on the home, the place's name elsewhere — and
 * on the right whatever the place has to offer, then who is reading. Same height, same margins,
 * no rule under it: three places drawn three ways read as three applications.
 */
@Composable
fun PageHeader(
    title: String, seating: Seating, onWho: () -> Unit, brand: Boolean = false,
    actions: @Composable RowScope.() -> Unit = {},
) {
    Row(
        Modifier.fillMaxWidth().statusBarsPadding().heightIn(min = 56.dp).padding(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        if (brand) {
            Image(
                painterResource(if (Leaf.colors.dark) R.drawable.leaf_mark_dark else R.drawable.leaf_mark_light),
                null, Modifier.size(32.dp),
            )
        }
        Text(title, style = Leaf.type.title30, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
        actions()
        LocalPersonal.current?.let { mine ->
            Box(
                Modifier.size(36.dp).clickable(onClick = mine.onClick),
                contentAlignment = Alignment.Center,
            ) { Glyph(if (mine.open) R.drawable.ic_lock_open else R.drawable.ic_lock, if (mine.open) Leaf.colors.accent else Leaf.colors.inkSoft, 24.dp) }
        }
        seating.current?.let { who ->
            // The same face as « Qui lit ? », at the size of the bar, with what the profile is: a crown for the
            // principal, a lock for a restricted one, nothing for a reader.
            Box(Modifier.size(36.dp).clickable(onClick = onWho)) {
                Box(
                    Modifier.fillMaxSize().background(Profiles.tint(who.color, Leaf.colors.dark), RoundedCornerShape(10.dp)),
                    contentAlignment = Alignment.Center,
                ) { Text(who.name.take(1).uppercase(), style = Leaf.type.label15, color = Leaf.colors.onAccent) }
                val badge = when (who.kind) {
                    Kind.Principal -> R.drawable.ic_crown
                    Kind.Restricted -> R.drawable.ic_lock
                    Kind.Reader -> null
                }
                if (badge != null) {
                    Box(
                        Modifier.align(Alignment.BottomEnd).offset(5.dp, 5.dp).size(18.dp).background(Leaf.colors.surface, CircleShape)
                            .border(0.5.dp, Color.White.copy(alpha = 0.4f), CircleShape),
                        contentAlignment = Alignment.Center,
                    ) { Glyph(badge, Leaf.colors.ink, 12.dp) }
                }
            }
        }
    }
}
