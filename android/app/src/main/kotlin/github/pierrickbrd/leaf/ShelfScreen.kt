package github.pierrickbrd.leaf

import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.grid.LazyGridState
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.foundation.rememberScrollState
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
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.activity.compose.BackHandler
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.withContext

/**
 * What the shelf stands on, kept above the screen so that leaving it for another place and coming
 * back finds the same chips, the same order and the same covers: a shelf that forgot where it was
 * would load again, and show it.
 */
@Stable
class ShelfState {
    var read by mutableStateOf(ReadFilter.All)
    var narrowing by mutableStateOf(Narrowing())
    var sorting by mutableStateOf(Sorting.Name)
    var cards by mutableStateOf<List<SeriesCard>?>(null)
    var total by mutableIntStateOf(0)
    var unreachable by mutableStateOf(false)
}

/**
 * An action that names a series changes that series' card, where it stands: nothing is asked again,
 * the list keeps its place, and a card that no longer fits the filter leaves it.
 */
@Composable
private fun KeepEachCardWhereItStands(api: Api, state: ShelfState) {
    LaunchedEffect(Unit) {
        Changes.series.collect { id ->
            val before = state.cards ?: return@collect
            if (before.none { it.id == id }) return@collect
            val fresh = withContext(Dispatchers.IO) {
                api.found("/series/$id")?.let { ShelfModel.parseCard(it) }
            } ?: return@collect
            val now = state.cards ?: return@collect
            val kept = now.mapNotNull { if (it.id != id) it else fresh.takeIf { c -> ShelfModel.fits(c, state.read) } }
            if (kept.size < now.size) state.total = (state.total - (now.size - kept.size)).coerceAtLeast(0)
            state.cards = kept
        }
    }
}

/** The next page of covers, asked for when the grid is within six of the last one it holds. */
@Composable
private fun AskForTheNextPages(api: Api, state: ShelfState, grid: LazyGridState) {
    var more by remember { mutableStateOf(false) }
    val loaded = state.cards?.size ?: 0
    LaunchedEffect(grid, loaded, state.total) {
        snapshotFlow { grid.layoutInfo.visibleItemsInfo.lastOrNull()?.index ?: 0 }.distinctUntilChanged().collect { last ->
            val now = state.cards ?: return@collect
            if (last >= now.size - 6 && now.size < state.total && !more) {
                more = true
                // Released whatever happens: the effect is cancelled and begun again as the lists change, and one
                // cancelled in the middle of its request left `more` true for good — no page was asked for again.
                try {
                    val page = now.size / ShelfModel.PAGE
                    val next = withContext(Dispatchers.IO) {
                        api.found(ShelfModel.seriesPath(state.read, state.narrowing, state.sorting, page))?.let { ShelfModel.parseSeries(it) }
                    }
                    // A card taken off the shelf leaves fewer than a whole number of pages: the page asked for is
                    // then one already held in part, and its cards are not added twice — the grid is keyed by id,
                    // and two of the same id are a crash (7 December 2026).
                    if (next != null && state.cards === now) state.cards = now + next.cards.filter { c -> now.none { it.id == c.id } }
                } finally { more = false }
            }
        }
    }
}

/** « Étagère » of the mockup: the series as covers, three to a row, filtered and sorted. */
@OptIn(ExperimentalFoundationApi::class)
@Composable
fun ShelfScreen(api: Api, seating: Seating, state: ShelfState, onWho: () -> Unit) {
    var round by remember { mutableIntStateOf(0) }
    var sorting by remember { mutableStateOf(false) }
    var filtering by remember { mutableStateOf(false) }

    // The covers on screen stay until the new ones are there: a chip pressed must not blank the page.
    LaunchedEffect(state.read, state.narrowing, state.sorting, round, Changes.tick, Changes.reading) {
        val answer = withContext(Dispatchers.IO) {
            api.found(ShelfModel.seriesPath(state.read, state.narrowing, state.sorting, 0))?.let { ShelfModel.parseSeries(it) }
        }
        if (answer == null) {
            state.unreachable = true
        } else {
            state.unreachable = false
            state.cards = answer.cards
            state.total = answer.total
        }
    }

    KeepEachCardWhereItStands(api, state)

    val grid = rememberLazyGridState()
    val vanishing = remember(grid) { Vanishing { grid.firstVisibleItemIndex * 1_000_000 + grid.firstVisibleItemScrollOffset } }
    AskForTheNextPages(api, state, grid)

    BackHandler(sorting || filtering) { sorting = false; filtering = false }

    Box(Modifier.fillMaxSize()) {
        Column(Modifier.fillMaxSize()) {
            PageHeader(Words.SHELF, seating, onWho) { IconPill(R.drawable.ic_sort) { sorting = true } }
            Row(
                Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 4.dp),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                IconPill(R.drawable.ic_tune, lit = state.narrowing.active) { filtering = true }
                ReadFilter.entries.forEach { filter -> Chip(filter.label, state.read == filter) { state.read = filter } }
            }
            val cards = state.cards
            when {
                cards == null && !state.unreachable -> Waiting { ShelfSkeleton() }
                cards == null || (state.unreachable && cards.isEmpty()) -> Notice(
                    R.drawable.ic_cloud_off, Words.SHELF_UNREACHABLE, Words.LIBRARY_UNREACHABLE_HELP,
                    Words.RETRY, R.drawable.ic_refresh, filled = true,
                ) { round++ }
                cards.isEmpty() && (state.read != ReadFilter.All || state.narrowing.active) -> Notice(
                    R.drawable.ic_search, Words.NO_SERIES_MATCHES, Words.NO_SERIES_MATCHES_HELP,
                    Words.CLEAR_FILTERS, null, filled = false,
                ) { state.read = ReadFilter.All; state.narrowing = Narrowing() }
                cards.isEmpty() -> Notice(
                    R.drawable.ic_menu_book, Words.SHELF_EMPTY, Words.SHELF_EMPTY_HELP,
                    Words.REFRESH, R.drawable.ic_refresh, filled = false,
                ) { round++ }
                else -> Gated({ ShelfSkeleton() }) { CompositionLocalProvider(LocalVanishing provides vanishing) { LazyVerticalGrid(
                    GridCells.Fixed(3), Modifier.fillMaxSize().vanishingHost(vanishing), grid,
                    contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 12.dp, bottom = tabsClearance()),
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                    verticalArrangement = Arrangement.spacedBy(14.dp),
                ) {
                    items(cards, key = { it.id }) { card ->
                        Tile(
                            api, Covers.ofSeries(card.id), card.name, card.noun.counted(card.volumes),
                            progress = if (card.finished) 1f else if (card.started) card.howFar else null,
                            modifier = Modifier.fillMaxWidth().vanishes(), series = card.id,
                        )
                    }
                } } }
            }
        }

        LeafSheet(sorting, onClose = { sorting = false }) {
            Text(Words.SORT_SHELF, style = Leaf.type.title20, color = Leaf.colors.ink)
            Sorting.entries.forEach { choice ->
                Row(
                    Modifier.fillMaxWidth().clickable { state.sorting = choice; sorting = false }.padding(vertical = 14.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Text(choice.label, style = Leaf.type.body14, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
                    if (choice == state.sorting) Glyph(R.drawable.ic_check, Leaf.colors.accent, 20.dp)
                }
            }
        }
        LeafSheet(filtering, onClose = { filtering = false }) {
            if (filtering) FilterSheet(api, state, onClose = { filtering = false })
        }
    }
}

/**
 * « Filtrer »: each axis the library has values for, as chips with their counts, and a button that
 * says how many series the choice leaves — asked of the server as the choice is made, since only
 * it can count.
 */
@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun FilterSheet(api: Api, state: ShelfState, onClose: () -> Unit) {
    var draft by remember { mutableStateOf(state.narrowing) }
    var facets by remember { mutableStateOf<Map<Axis, List<Facet>>?>(null) }
    var left by remember { mutableIntStateOf(state.total) }
    var opened by remember { mutableStateOf(Axis.entries.filter { it.open }.toSet()) }

    LaunchedEffect(Unit) {
        facets = withContext(Dispatchers.IO) {
            api.found("/filters")?.let { ShelfModel.parseFacets(it) }
        }
    }
    LaunchedEffect(draft) {
        // Nothing chosen differently from the shelf's own: the count is already known, and asking again would only repeat it.
        if (draft == state.narrowing) { left = state.total; return@LaunchedEffect }
        withContext(Dispatchers.IO) {
            api.found(ShelfModel.seriesPath(state.read, draft, state.sorting, 0, size = 1))?.let { ShelfModel.parseSeries(it) }
        }?.let { left = it.total }
    }

    Text(Words.FILTER, style = Leaf.type.title20, color = Leaf.colors.ink)
    Text(Words.seriesCount(state.total), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
    Column(
        Modifier.heightIn(max = 420.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        if (facets != null && facets!!.values.all { it.isEmpty() }) {
            Text(Words.NOTHING_TO_FILTER, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
        }
        Axis.entries.forEach { axis ->
            val values = facets?.get(axis).orEmpty()
            if (values.isEmpty()) return@forEach
            val shown = axis in opened
            Row(
                Modifier.fillMaxWidth().clickable { opened = if (shown) opened - axis else opened + axis },
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Text(axis.heading, style = Leaf.type.label13, color = Leaf.colors.inkSoft, modifier = Modifier.weight(1f))
                Glyph(if (shown) R.drawable.ic_expand_less else R.drawable.ic_expand_more, Leaf.colors.inkSoft, 20.dp)
            }
            if (shown) FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                values.forEach { facet ->
                    Chip(Words.facetChip(ShelfModel.facetWord(axis, facet.value), facet.count), draft.has(axis, facet.value)) {
                        draft = draft.toggled(axis, facet.value)
                    }
                }
            }
        }
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
        Box(Modifier.weight(1f)) { LeafButton(Words.CLEAR, enabled = draft.active, filled = false) { draft = Narrowing() } }
        Box(Modifier.weight(2f)) {
            LeafButton(Words.showSeries(left), enabled = left > 0 || !draft.active) { state.narrowing = draft; onClose() }
        }
    }
}
