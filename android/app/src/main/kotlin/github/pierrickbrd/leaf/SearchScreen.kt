package github.pierrickbrd.leaf

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.ime
import androidx.compose.foundation.layout.asPaddingValues
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.input.TextFieldLineLimits
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.foundation.text.input.clearText
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext

enum class SearchTab { Preview, Series, Files }

/** What the search stands on, kept above the screen like the shelf's: leaving and coming back finds the words typed. */
@Stable
class SearchState {
    val field = TextFieldState()
    var tab by mutableStateOf(SearchTab.Preview)
    var result by mutableStateOf<SearchResult?>(null)
    /** What the result answers, so that the empty-handed words quote the question and not the next keystroke. */
    var answered by mutableStateOf("")
    var failed by mutableStateOf(false)
}

/** « Recherche » of the mockup: the field at the foot, where the thumb is, the results above it. */
@Composable
fun SearchScreen(api: Api, seating: Seating, state: SearchState, onWho: () -> Unit) {
    val typed = state.field.text.toString().trim()
    var round by remember { mutableIntStateOf(0) }

    // A pause after the last key before asking: each letter would otherwise be a request, and an
    // answer to « bla » arriving after the one to « blacksad » would show the wrong list.
    LaunchedEffect(typed, round, Changes.tick) {
        if (typed.isEmpty()) {
            state.result = null
            state.failed = false
            return@LaunchedEffect
        }
        delay(250)
        val path = ShelfModel.searchPath(typed, listOf("EDITION", "ENTRY", "CHAPTER"), ReadFilter.All, Narrowing())
        val answer = withContext(Dispatchers.IO) {
            (api.call("GET", path) as? Reply.Answered)?.takeIf { it.status == 200 }?.let { ShelfModel.parseSearch(it.body) }
        }
        state.failed = answer == null
        if (answer != null) {
            state.result = answer
            state.answered = typed
        }
    }

    // The keyboard moves the field and, under it, the results — never the words that stand for an
    // empty page: the zone they are centred in does not follow the keyboard, or they would climb
    // the screen with it, which is a page jumping for nothing.
    val keyboard = WindowInsets.ime.asPaddingValues().calculateBottomPadding()
    // Never lower than above the bar, and carried up by the keyboard once it rises past that: one
    // continuous position. Choosing between « above the bar » and « above the keyboard » by whether
    // there is a keyboard at all made the field drop to the foot of the screen at the first pixel
    // of the keyboard's rise, and jump back up at the last of its fall.
    val foot = maxOf(tabsClearance(), keyboard + 8.dp)
    Box(Modifier.fillMaxSize()) {
        val result = state.result
        Column(Modifier.fillMaxSize()) {
            PageHeader(Words.TAB_SEARCH, seating, onWho)
            Box(Modifier.weight(1f).fillMaxWidth()) {
                when {
                    typed.isEmpty() -> Box(Modifier.fillMaxSize().padding(bottom = tabsClearance() + FIELD_ROOM)) {
                        Centered(R.drawable.ic_search, Words.SEARCH_ASK, Words.SEARCH_ASK_HELP)
                    }
                    state.failed && result == null -> Box(Modifier.fillMaxSize().padding(bottom = foot + FIELD_ROOM)) {
                        Notice(
                            R.drawable.ic_cloud_off, Words.SEARCH_FAILED, Words.LIBRARY_UNREACHABLE_HELP,
                            Words.RETRY, R.drawable.ic_refresh, filled = true,
                        ) { round++ }
                    }
                    result == null -> Unit
                    else -> Results(api, state, result, foot + FIELD_ROOM)
                }
            }
        }
        Box(Modifier.align(Alignment.BottomCenter)) { Field(state.field, foot) }
    }
}

/** What the field takes of the page's foot: its own height and the air above it. */
private val FIELD_ROOM = 56.dp

@Composable
private fun Centered(icon: Int, title: String, help: String) {
    // Above the middle: the keyboard and the field take the lower half, and a block at the exact
    // centre reads as sunk. Two parts of air above it, three below.
    Column(
        Modifier.fillMaxSize().padding(horizontal = 32.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Spacer(Modifier.weight(2f))
        Glyph(icon, Leaf.colors.inkSoft, 36.dp)
        Text(title, style = Leaf.type.title20, color = Leaf.colors.ink)
        Text(help, style = Leaf.type.body13, color = Leaf.colors.inkSoft, textAlign = androidx.compose.ui.text.style.TextAlign.Center)
        Spacer(Modifier.weight(3f))
    }
}

@Composable
private fun Results(api: Api, state: SearchState, result: SearchResult, foot: androidx.compose.ui.unit.Dp) {
    val exact = result.hits.filter { !it.approximate }
    val series = (if (exact.isEmpty()) result.hits else exact).filter { it.isSeries }
    val files = exact.filter { !it.isSeries }
    val guess = exact.isEmpty() && series.isNotEmpty()
    Column(Modifier.fillMaxSize()) {
        Row(
            Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 8.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically,
        ) {
            val seriesCount = if (guess) 0 else series.size
            OutlineTab(Words.SEARCH_PREVIEW, null, state.tab == SearchTab.Preview) { state.tab = SearchTab.Preview }
            OutlineTab(Words.SEARCH_SERIES, seriesCount, state.tab == SearchTab.Series) { state.tab = SearchTab.Series }
            OutlineTab(Words.SEARCH_FILES, result.files, state.tab == SearchTab.Files) { state.tab = SearchTab.Files }
        }
        // Over the whole height: the list passes under the field and the bar, and only its last line
        // is held clear of them so that it can be reached.
        val scroll = rememberScrollState()
        val vanishing = remember(scroll) { Vanishing { scroll.value } }
        CompositionLocalProvider(LocalVanishing provides vanishing) {
        Column(Modifier.fillMaxSize().vanishingHost(vanishing).verticalScroll(scroll).padding(top = 14.dp, bottom = foot)) {
            // The same air under the tabs whichever is chosen: the elements carry no top margin of their own.
            if (result.hits.isEmpty()) {
                Centered(R.drawable.ic_search, Words.NOTHING_MATCHES, Words.nothingMatches(state.answered))
                return@Column
            }
            if (guess) {
                Text(Words.NO_EXACT_RESULT, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.padding(start = 16.dp))
                Text(Words.approximateNote(state.answered), style = Leaf.type.body12, color = Leaf.colors.inkSoft, modifier = Modifier.padding(start = 16.dp, end = 16.dp, top = 2.dp, bottom = 8.dp))
            }
            val showSeries = state.tab != SearchTab.Files && series.isNotEmpty()
            val showFiles = state.tab != SearchTab.Series && files.isNotEmpty()
            if (showSeries) {
                if (state.tab == SearchTab.Preview && !guess) Heading(Words.SEARCH_SERIES, series.size)
                series.chunked(3).forEach { row ->
                    Row(Modifier.fillMaxWidth().vanishes().padding(horizontal = 16.dp).padding(bottom = 14.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        row.forEach { hit ->
                            Column(Modifier.weight(1f)) {
                                Tile(api, Covers.ofSeries(hit.id), hit.label, "", null, modifier = Modifier.fillMaxWidth(), series = hit.id)
                            }
                        }
                        repeat(3 - row.size) { Box(Modifier.weight(1f)) }
                    }
                }
            }
            if (showFiles) {
                if (state.tab == SearchTab.Preview) Heading(Words.SEARCH_FILES, files.size)
                files.forEach { FileRow(api, it) }
            }
            if (state.tab == SearchTab.Series && series.isEmpty() || state.tab == SearchTab.Files && files.isEmpty()) {
                Centered(R.drawable.ic_search, Words.NOTHING_MATCHES, Words.nothingMatches(state.answered))
            }
        }
        }
    }
}

@Composable
private fun Heading(title: String, count: Int) {
    Text(
        "${title.uppercase()} · $count", style = Leaf.type.caption11, color = Leaf.colors.inkSoft,
        modifier = Modifier.vanishes().padding(start = 16.dp, end = 16.dp, bottom = 8.dp),
    )
}

/** A file: its cover small, what it is called, which series and number it belongs to, how long it is. */
@Composable
private fun FileRow(api: Api, hit: Hit) {
    Row(
        Modifier.fillMaxWidth().vanishes().padding(start = 16.dp, end = 16.dp, bottom = 12.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        val path = hit.coverEntry?.let { Covers.ofEntry(it) } ?: Covers.ofSeries(hit.seriesId.orEmpty())
        Cover(api, path, hit.seriesName ?: hit.label, Modifier.size(48.dp, 72.dp))
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(
                if (hit.kind == "CHAPTER") Words.KIND_CHAPTER else Words.KIND_VOLUME,
                style = Leaf.type.caption11, color = Leaf.colors.accent,
                modifier = Modifier.background(Leaf.colors.accentWash, RoundedCornerShape(4.dp)).padding(horizontal = 6.dp, vertical = 1.dp),
            )
            Text(hit.label, style = Leaf.type.label15, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
            Text(ShelfModel.fileLine(hit), style = Leaf.type.body12, color = Leaf.colors.inkSoft, maxLines = 1, overflow = TextOverflow.Ellipsis)
            hit.pages?.let { Text(Words.pagesCount(it), style = Leaf.type.body12, color = Leaf.colors.inkFaint) }
        }
    }
}

@Composable
private fun OutlineTab(label: String, count: Int?, on: Boolean, onClick: () -> Unit) = PillTab(Words.searchTab(label, count), on, onClick = onClick)

/** The field at the foot of the page, as the mockup puts it: a lit outline, a lens, a cross to wipe it. */
@Composable
private fun Field(field: TextFieldState, bottom: androidx.compose.ui.unit.Dp) {
    val shape = RoundedCornerShape(24.dp)
    Row(
        Modifier.fillMaxWidth().padding(start = 16.dp, end = 16.dp, bottom = bottom, top = 8.dp)
            .height(48.dp).background(Leaf.colors.surface, shape).border(1.dp, Leaf.colors.accent.copy(alpha = if (field.text.isEmpty()) 0.35f else 1f), shape)
            .padding(horizontal = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        Glyph(R.drawable.ic_search, Leaf.colors.inkSoft, 20.dp)
        Box(Modifier.weight(1f)) {
            if (field.text.isEmpty()) Text(Words.SEARCH_PLACEHOLDER, style = Leaf.type.body14, color = Leaf.colors.inkFaint, maxLines = 1)
            BasicTextField(
                state = field, lineLimits = TextFieldLineLimits.SingleLine,
                textStyle = Leaf.type.body14.copy(color = Leaf.colors.ink), cursorBrush = SolidColor(Leaf.colors.accent),
                modifier = Modifier.fillMaxWidth(),
            )
        }
        if (field.text.isNotEmpty()) {
            Box(Modifier.size(32.dp).clickable { field.clearText() }, contentAlignment = Alignment.Center) {
                Glyph(R.drawable.ic_close, Leaf.colors.inkSoft, 18.dp)
            }
        }
    }
}
