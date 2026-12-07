package github.pierrickbrd.leaf

import androidx.compose.foundation.background
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.tween
import androidx.compose.foundation.border
import androidx.compose.ui.unit.Dp
import androidx.compose.foundation.layout.navigationBars
import androidx.compose.foundation.layout.asPaddingValues
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.offset
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.layout.positionInRoot
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.unit.IntOffset
import kotlin.math.roundToInt
import androidx.compose.foundation.clickable
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.annotation.DrawableRes
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.fillMaxHeight
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext

/** The four places of the bottom bar, in the mockup's order. */
enum class Tab(val label: String, @DrawableRes val icon: Int) {
    Home(Words.TAB_HOME, R.drawable.ic_home),
    Shelf(Words.TAB_SHELF, R.drawable.ic_menu_book),
    Search(Words.TAB_SEARCH, R.drawable.ic_search),
    Settings(Words.TAB_SETTINGS, R.drawable.ic_settings),
}

/** How long a change of place takes, for the pages that scroll and the pill that slides alike. */
const val TAB_MS = 260

/** The longest a series page waits for its answer before sliding in on its skeleton instead. */
const val OPEN_WAIT_MS = 400L

/**
 * What a screen leaves free under its content: the system's navigation bar, which the page runs
 * under, and then the floating bar and its margins. Counting only the second left the search
 * field under the bar, since the page reaches the very foot of the screen.
 */
@Composable
fun tabsClearance(): Dp =
    WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding() + BAR_HEIGHT + 4.dp + 4.dp + 8.dp

/** The floating bar's own height. */
val BAR_HEIGHT = 50.dp

/**
 * The bottom bar, floating: a rounded bar lifted off the screen's foot with a margin all round,
 * the content passing under it. Icons and words are small. The current place wears one green
 * pill that slides to the next when the place changes — one pill that moves, not one that goes
 * out here and comes on there — placed from where each icon was really measured, so it stays
 * right at any text size. A press shows on the icon's pill alone, in the same shape.
 */
@Composable
fun BoxScope.BottomTabs(current: Tab, onTab: (Tab) -> Unit) {
    val shape = RoundedCornerShape(25.dp)
    val pill = RoundedCornerShape(16.dp)
    val density = LocalDensity.current
    var barAt by remember { mutableStateOf(Offset.Zero) }
    val spots = remember { mutableStateMapOf<Tab, Offset>() }
    val slide = remember { Animatable(0f) }
    var placed by remember { mutableStateOf(false) }
    val target = spots[current]?.let { it.x - barAt.x }
    LaunchedEffect(target) {
        if (target == null) return@LaunchedEffect
        // Where it first shows, it is simply there: it only travels between two places.
        if (!placed) { slide.snapTo(target); placed = true } else slide.animateTo(target, tween(TAB_MS, easing = FastOutSlowInEasing))
    }
    Box(
        Modifier.align(Alignment.BottomCenter).navigationBarsPadding()
            .padding(start = 28.dp, end = 28.dp, bottom = 4.dp, top = 4.dp)
            .shadow(10.dp, shape, clip = false)
            .background(Leaf.colors.surface, shape)
            .border(1.dp, Leaf.colors.rule.copy(alpha = 0.7f), shape)
            .fillMaxWidth().height(BAR_HEIGHT)
            .onGloballyPositioned { barAt = it.positionInRoot() },
    ) {
        val top = spots[current]?.let { it.y - barAt.y }
        if (placed && top != null) {
            Box(
                Modifier.offset { IntOffset(slide.value.roundToInt(), top.roundToInt()) }
                    .size(52.dp, 32.dp).background(Leaf.colors.accentWash, pill),
            )
        }
        Row(Modifier.fillMaxSize().padding(horizontal = 6.dp), verticalAlignment = Alignment.CenterVertically) {
            Tab.entries.forEach { tab ->
                val on = tab == current
                val source = remember { MutableInteractionSource() }
                val pressed by source.collectIsPressedAsState()
                Box(
                    Modifier.weight(1f).fillMaxHeight().semantics { contentDescription = tab.label }
                        .clickable(source, indication = null) { onTab(tab) },
                    contentAlignment = Alignment.Center,
                ) {
                    Box(
                        Modifier.size(52.dp, 32.dp)
                            .onGloballyPositioned { spots[tab] = it.positionInRoot() }
                            .background(if (pressed && !on) Leaf.colors.onPaper else Color.Transparent, pill),
                        contentAlignment = Alignment.Center,
                    ) {
                        Glyph(tab.icon, if (on) Leaf.colors.accent else Leaf.colors.inkSoft, 22.dp)
                    }
                }
            }
        }
    }
}

/** What keeps the home true without being asked for it: a patch for each series that changes, an end to the waiting, a new try on return. */
@Composable
private fun KeepTheHomeAnswered(api: Api, home: Home, onHome: (Home) -> Unit, askAgain: () -> Unit) {
    // An action that names a series changes that series' offers, where they stand: it is asked for
    // alone and swapped into the lists, which keep their place. Only a home left with nothing to stand
    // on asks again whole.
    val current by androidx.compose.runtime.rememberUpdatedState(home)
    // A home that is still waiting must not wait for ever: a server that took a minute to open a library
    // and answered nothing after it left the skeleton up until the application was left and come back to.
    // After half a minute the person is told, and offered to try again; coming back to the application
    // asks again for a home that is not there.
    LaunchedEffect(home) {
        if (home != Home.Loading) return@LaunchedEffect
        delay(30_000)
        if (current == Home.Loading) onHome(Home.Unreachable)
    }
    androidx.lifecycle.compose.LifecycleEventEffect(androidx.lifecycle.Lifecycle.Event.ON_RESUME) {
        if (current == Home.Loading || current == Home.Unreachable) askAgain()
    }
    LaunchedEffect(Unit) {
        Changes.series.collect { id ->
            val standing = SeriesModel.standing(api, id) ?: return@collect
            val patched = HomeModel.patched(current, id, HomeModel.offerOf(standing))
            onHome(patched ?: HomeModel.keeping(current, withContext(Dispatchers.IO) { HomeModel.load(api) }))
        }
    }
}

/** The home of the mockup: what to take up again, what is under way, what follows. */
@Composable
fun HomeScreen(api: Api, seating: Seating, home: Home, onHome: (Home) -> Unit, onShelf: () -> Unit, onWho: () -> Unit) {
    val openReader = LocalOpenReader.current
    var round by remember { mutableIntStateOf(0) }
    // The last answer stays on screen while the next is fetched: coming back to the home must not
    // blank it, and a refresh that changes nothing must change nothing.
    val standing by androidx.compose.runtime.rememberUpdatedState(home)
    LaunchedEffect(round, Changes.tick, Changes.reading) {
        val loaded = withContext(Dispatchers.IO) { HomeModel.load(api) }
        onHome(HomeModel.keeping(standing, loaded))
    }
    KeepTheHomeAnswered(api, home, onHome) { round++ }
    val scroll = rememberScrollState()
    val vanishing = remember(scroll) { Vanishing { scroll.value } }
    CompositionLocalProvider(LocalVanishing provides vanishing) {
    Column(Modifier.fillMaxSize()) {
        PageHeader("Leaf", seating, onWho, brand = true)
        when (val now = home) {
            Home.Loading -> Waiting { HomeSkeleton() }
            Home.Unreachable -> Notice(
                R.drawable.ic_cloud_off, Words.LIBRARY_UNREACHABLE, Words.LIBRARY_UNREACHABLE_HELP,
                Words.RETRY, R.drawable.ic_refresh, filled = true,
            ) { round++ }
            Home.EmptyShelf -> Notice(
                R.drawable.ic_menu_book, Words.SHELF_EMPTY, Words.SHELF_EMPTY_HELP,
                Words.REFRESH, R.drawable.ic_refresh, filled = false,
            ) { round++ }
            is Home.NothingStarted -> Gated({ HomeSkeleton() }) { Column(Modifier.vanishingHost(vanishing).verticalScroll(scroll).padding(bottom = tabsClearance())) {
                Notice(
                    R.drawable.ic_menu_book, Words.NOTHING_STARTED, Words.NOTHING_STARTED_HELP,
                    Words.BROWSE_SHELF, null, filled = true, grow = false, onClick = onShelf,
                )
                Section(Words.RECENTLY_ADDED) {
                    items(now.added, key = { it.seriesId }) { series ->
                        Tile(api, Covers.ofSeries(series.seriesId), series.name, series.noun.counted(series.volumes), null, series = series.seriesId)
                    }
                }
            } }
            is Home.Reading -> Gated({ HomeSkeleton() }) { Column(Modifier.vanishingHost(vanishing).verticalScroll(scroll).padding(bottom = tabsClearance())) {
                now.resume?.let { Resume(api, it) { openReader(ReaderTarget(it.seriesId, it.entryId)) } }
                if (now.inProgress.isNotEmpty()) Section(Words.IN_PROGRESS) {
                    items(now.inProgress, key = { it.entryId }) { Tile(api, Covers.ofEntry(it.entryId), it.seriesName, if (it.webtoon) it.label else Words.pageShort(it.label, it.page, it.pageCount), if (it.page > 0 && !it.webtoon) it.fraction else null, it.coverNumber, series = it.seriesId, word = it.coverWord, onRead = { openReader(ReaderTarget(it.seriesId, it.entryId)) }) }
                }
                if (now.upNext.isNotEmpty()) Section(Words.UP_NEXT) {
                    items(now.upNext, key = { it.entryId }) { Tile(api, Covers.ofEntry(it.entryId), it.seriesName, it.label, null, it.coverNumber, series = it.seriesId, word = it.coverWord, onRead = { openReader(ReaderTarget(it.seriesId, it.entryId)) }) }
                }
                if (now.added.isNotEmpty()) Section(Words.RECENTLY_ADDED) {
                    items(now.added, key = { it.seriesId }) { series ->
                        Tile(api, Covers.ofSeries(series.seriesId), series.name, series.noun.counted(series.volumes), null, series = series.seriesId)
                    }
                }
            } }
        }
    }
    }
}

@Composable
private fun Resume(api: Api, offer: Offer, onRead: () -> Unit) {
    Row(Modifier.fillMaxWidth().vanishes().padding(16.dp), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
        Cover(
            api, Covers.ofEntry(offer.entryId), offer.seriesName, Modifier.size(132.dp, 198.dp),
            number = offer.coverNumber, word = offer.coverWord,
        )
        Column(Modifier.weight(1f).height(198.dp), verticalArrangement = Arrangement.SpaceBetween) {
            Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                Text(Words.RESUME_READING, style = Leaf.type.label13, color = Leaf.colors.accent)
                Text(offer.seriesName, style = Leaf.type.title30, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
                Text(offer.label, style = Leaf.type.body13, color = Leaf.colors.inkSoft, maxLines = 2, overflow = TextOverflow.Ellipsis)
            }
            Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                // A volume nobody has opened has no page to name, and a webtoon is read without pages.
                when {
                    !offer.inProgress -> Text(Words.VOLUME_NOT_STARTED, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                    // Read without pages: how far through, in per cent, as the tiles say it.
                    offer.webtoon -> if (offer.pageCount > 0 && offer.page > 0)
                        Text(Words.shareRead(offer.page, offer.pageCount), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                    offer.pageCount > 0 -> {
                        Text(Words.pageOf(offer.page, offer.pageCount), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                        Bar(offer.fraction, Modifier.fillMaxWidth().height(4.dp))
                    }
                }
                LeafButton(Words.RESUME, enabled = true, icon = R.drawable.ic_play_arrow, onClick = onRead)
            }
        }
    }
}

@Composable
private fun Section(title: String, content: androidx.compose.foundation.lazy.LazyListScope.() -> Unit) {
    Text(title, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.vanishes().padding(start = 16.dp, top = 12.dp, bottom = 12.dp))
    LazyRow(Modifier.vanishes(), contentPadding = PaddingValues(horizontal = 16.dp), horizontalArrangement = Arrangement.spacedBy(12.dp), content = content)
}

/** A cover with its two lines: the name, then what it holds or how far it is read. */
@Composable
internal fun Tile(
    api: Api, path: String, name: String, line: String, progress: Float?, number: String? = null,
    modifier: Modifier = Modifier.width(120.dp), series: String? = null, word: String? = null, onRead: (() -> Unit)? = null,
) {
    val open = LocalOpenSeries.current
    val menu = LocalMenuSeries.current
    Column(if (series == null) modifier else modifier.combinedClickable(onClick = { onRead?.invoke() ?: open(series) }, onLongClick = { menu(series) }), verticalArrangement = Arrangement.spacedBy(2.dp)) {
        Cover(api, path, name, Modifier.fillMaxWidth().aspectRatio(2f / 3f), progress, number, word)
        Spacer(Modifier.height(4.dp))
        Text(name, style = Leaf.type.tileTitle, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
        Text(line, style = Leaf.type.body12, color = Leaf.colors.inkFaint, maxLines = 1, overflow = TextOverflow.Ellipsis)
    }
}

@Composable
private fun Bar(fraction: Float, modifier: Modifier) {
    Box(modifier.clip(RoundedCornerShape(2.dp)).background(Leaf.colors.rule)) {
        Box(Modifier.fillMaxWidth(fraction).fillMaxHeight().background(Leaf.colors.accent))
    }
}

@Composable
internal fun Notice(
    @DrawableRes icon: Int, title: String, help: String, action: String, @DrawableRes actionIcon: Int?,
    filled: Boolean, grow: Boolean = true, onClick: () -> Unit,
) {
    Column(
        (if (grow) Modifier.fillMaxSize() else Modifier.fillMaxWidth()).padding(horizontal = 32.dp, vertical = 24.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterVertically),
    ) {
        Glyph(icon, Leaf.colors.inkSoft, 36.dp)
        Text(title, style = Leaf.type.title20, color = Leaf.colors.ink, textAlign = TextAlign.Center)
        Text(help, style = Leaf.type.body13, color = Leaf.colors.inkSoft, textAlign = TextAlign.Center)
        Box(Modifier.width(220.dp)) { LeafButton(action, enabled = true, filled = filled, icon = actionIcon, onClick = onClick) }
    }
}
