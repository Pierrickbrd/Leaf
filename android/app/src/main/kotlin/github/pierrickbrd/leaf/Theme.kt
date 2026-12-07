package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.ReadOnlyComposable
import androidx.compose.runtime.remember
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

/**
 * The colours of the mockup, which are the desktop's (`desktop/src/Theme.cpp`, which is the
 * authority for every value here): the same tokens under the same names, light and dark.
 */
class LeafColors(
    /** Whether these are the dark colours: what picks the artwork made for one or the other. */
    val dark: Boolean,
    val paper: Color,
    val surface: Color,
    val onPaper: Color,
    val rule: Color,
    val ink: Color,
    val inkSoft: Color,
    val inkFaint: Color,
    val accent: Color,
    val accentWash: Color,
    val onAccent: Color,
    val alert: Color,
    val alertWash: Color,
)

/** The same colours, the page and the accent of a personal library's palette in their place. */
private fun LeafColors.within(p: PaletteTokens) = LeafColors(
    dark = dark, paper = p.paper, surface = p.surface, onPaper = p.onPaper, rule = p.rule, ink = p.ink,
    inkSoft = p.inkSoft, inkFaint = p.inkFaint, accent = p.accent, accentWash = p.wash, onAccent = p.on,
    alert = alert, alertWash = alertWash,
)

/** The green of the dark theme's accent, which the ISBN key is also made of in both themes. */
internal val Emerald = Color(0xFF2FB98B)

private val Light = LeafColors(
    dark = false,
    paper = Color(0xFFE9E3D6),
    surface = Color(0xFFF0ECE3),
    onPaper = Color(0xFFDFD6C9),
    rule = Color(0xFFC2BEB5),
    ink = Color(0xFF1A1D1B),
    inkSoft = Color(0xFF555C56),
    inkFaint = Color(0xFF666C63),
    accent = Color(0xFF0A6A55),
    accentWash = Color(0xFFC9DCD3),
    onAccent = Color(0xFFF0ECE3),
    alert = Color(0xFF8E1F2B),
    alertWash = Color(0xFFF2DCE0),
)

private val Dark = LeafColors(
    dark = true,
    paper = Color(0xFF0C100E),
    surface = Color(0xFF141916),
    onPaper = Color(0xFF1B211D),
    rule = Color(0xFF2A322C),
    ink = Color(0xFFE7EBE7),
    inkSoft = Color(0xFF99A39B),
    inkFaint = Color(0xFF6B756D),
    accent = Emerald,
    accentWash = Color(0xFF12241D),
    onAccent = Color(0xFF08110D),
    alert = Color(0xFFE0656E),
    alertWash = Color(0xFF2A1216),
)

/** The text styles of the mockup: a title face for headings, a text face for the rest. */
class LeafType(
    val title20: TextStyle,
    val title30: TextStyle,
    val title44: TextStyle,
    val body14: TextStyle,
    val body13: TextStyle,
    val body12: TextStyle,
    val label15: TextStyle,
    val label14: TextStyle,
    val label13: TextStyle,
    val caption11: TextStyle,
    /** The name under a cover: the title face, a little lighter than a heading, two lines at most. */
    val tileTitle: TextStyle,
)

private fun fonts(context: Context): Pair<FontFamily, FontFamily> {
    val assets = context.assets
    val title = FontFamily(
        Font("BarlowCondensed-SemiBold.ttf", assets, FontWeight.SemiBold),
        Font("BarlowCondensed-Bold.ttf", assets, FontWeight.Bold),
    )
    val text = FontFamily(
        Font("Inter_18pt-Regular.ttf", assets, FontWeight.Normal),
        Font("Inter_18pt-Medium.ttf", assets, FontWeight.Medium),
    )
    return title to text
}

private fun typeOf(context: Context): LeafType {
    val (title, text) = fonts(context)
    fun heading(size: Int) = TextStyle(
        fontFamily = title, fontWeight = FontWeight.Bold, fontSize = size.sp, lineHeight = (size * 1.15).sp,
    )
    fun body(size: Int) = TextStyle(
        fontFamily = text, fontWeight = FontWeight.Normal, fontSize = size.sp, lineHeight = (size * 1.4).sp,
    )
    fun label(size: Int) = TextStyle(
        fontFamily = text, fontWeight = FontWeight.Medium, fontSize = size.sp, lineHeight = (size * 1.3).sp,
    )
    return LeafType(
        title20 = heading(20), title30 = heading(30), title44 = heading(44),
        body14 = body(14), body13 = body(13), body12 = body(12),
        label15 = label(15), label14 = label(14), label13 = label(13),
        caption11 = body(11),
        tileTitle = TextStyle(
            fontFamily = title, fontWeight = FontWeight.SemiBold, fontSize = 16.sp, lineHeight = 20.sp,
        ),
    )
}

private val LocalColors = staticCompositionLocalOf { Light }
private val LocalType = staticCompositionLocalOf<LeafType> { error("no LeafTheme around") }

object Leaf {
    val colors: LeafColors
        @Composable @ReadOnlyComposable get() = LocalColors.current
    val type: LeafType
        @Composable @ReadOnlyComposable get() = LocalType.current
}

@Composable
fun LeafTheme(dark: Boolean = isSystemInDarkTheme(), personal: String? = null, content: @Composable () -> Unit) {
    val base = if (dark) Dark else Light
    // Kept between recompositions: made anew each time they were new objects with no `equals`, and the theme is read
    // through static locals, so every recomposition of this function invalidated the whole tree under it.
    val colors = remember(dark, personal) {
        val palette = Palettes.of(personal)
        if (palette == null) base else base.within(if (dark) palette.dark else palette.light)
    }
    val context = LocalContext.current
    val type = remember(context) { typeOf(context) }
    // Material's own components, when one is used, follow the same colours.
    val scheme = if (dark) {
        darkColorScheme(
            primary = colors.accent, onPrimary = colors.onAccent, background = colors.paper,
            onBackground = colors.ink, surface = colors.surface, onSurface = colors.ink,
            error = colors.alert,
        )
    } else {
        lightColorScheme(
            primary = colors.accent, onPrimary = colors.onAccent, background = colors.paper,
            onBackground = colors.ink, surface = colors.surface, onSurface = colors.ink,
            error = colors.alert,
        )
    }
    CompositionLocalProvider(LocalColors provides colors, LocalType provides type) {
        MaterialTheme(colorScheme = scheme, content = content)
    }
}
