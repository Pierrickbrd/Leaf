package github.pierrickbrd.leaf

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.filter
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

/** Opens the page of a series from wherever a cover is drawn; set by the home, which holds the stack of pages. */
val LocalOpenSeries = compositionLocalOf<(String) -> Unit> { {} }

private enum class SeriesTab { Volumes, Description, Also }

/**
 * What the series page holds while it is open: the answer, and what the person has chosen in it. Kept in one place
 * so that what the page does with them — asking again, writing a mark — is not a part of how it is drawn: the
 * page was one composable of a cognitive complexity of 48, over the 45 the analyser allows (7 December 2026).
 */
private class SeriesState(first: Detail?) {
    var detail by mutableStateOf(first)
    var failed by mutableStateOf(false)
    var round by mutableIntStateOf(0)
    var tab by mutableStateOf(SeriesTab.Volumes)
    var folded by mutableStateOf(first?.let { foldedAtOpening(it) })
    var menu by mutableStateOf(false)
    var aboutVolume by mutableStateOf<Volume?>(null)
    var volumeMenu by mutableStateOf<Volume?>(null)
    var shownVolume by mutableStateOf<Volume?>(null)
    var shownAbout by mutableStateOf<Volume?>(null)

    /** Whether a menu or a card is up, and the way back shuts it before it leaves the page. */
    val covered: Boolean get() = menu || volumeMenu != null || aboutVolume != null

    fun uncover() { menu = false; volumeMenu = null; aboutVolume = null }

    /** Asked again after a mark: what is on screen stays until the new answer is there. */
    suspend fun refresh(api: Api, profile: String?, id: String) {
        val loaded = SeriesModel.load(api, id)
        if (loaded == null) {
            if (detail == null) failed = true
            return
        }
        failed = false
        if (folded == null) folded = foldedAtOpening(loaded)
        detail = loaded
        SeriesCache.put(api.library, profile, id, loaded)
    }

    /** What a write does is drawn at once, the server's own answer comes after and replaces it. */
    fun send(scope: CoroutineScope, api: Api, id: String, method: String, path: String, body: JSONObject?, shown: Detail? = null) {
        if (shown != null) detail = shown
        volumeMenu = null
        scope.launch {
            val reply = withContext(Dispatchers.IO) { api.call(method, path, body) }
            // A refused write puts back what the server holds, so that what was drawn at once is not left standing.
            if (reply.landed) Changes.touched(id) else if (shown != null) round++
        }
    }
}

/**
 * « Série » of the mockup: who and what it is, then its volumes as a list or a grid (with its sagas and
 * arcs between them), its description, and what else there is of it. The button at the foot leads to
 * where the reader stands — the reader itself is not built yet, so it leads nowhere for now.
 */
@Composable
fun SeriesScreen(api: Api, id: String, profile: String?, onBack: () -> Unit, onOpen: (String) -> Unit) {
    val openReader = LocalOpenReader.current
    val scope = rememberCoroutineScope()
    val page = remember { SeriesState(SeriesCache.get(api.library, profile, id)) }
    // Kept for this device and this profile alone: the next series opens as this one was left.
    val prefs = androidx.compose.ui.platform.LocalContext.current.getSharedPreferences("series-view", android.content.Context.MODE_PRIVATE)
    var grid by remember { mutableStateOf(prefs.getBoolean("grid:" + (profile ?: ""), false)) }
    page.aboutVolume?.let { page.shownAbout = it }

    LaunchedEffect(id, page.round, Changes.tick, Changes.reading) { page.refresh(api, profile, id) }

    // Told by whoever changed something of this series elsewhere — the reader on leaving it above all:
    // the page is asked again at once, not when it is next opened.
    LaunchedEffect(id) { Changes.series.filter { it == id }.collect { page.round++ } }

    BackHandler(page.covered) { page.uncover() }
    BackHandler(!page.covered, onBack)

    Box(Modifier.fillMaxSize().background(Leaf.colors.paper).clickable(interactionSource = null, indication = null) {}) {
        Column(Modifier.fillMaxSize()) {
            SeriesBar(hasMenu = page.detail != null, onBack = onBack, onMenu = { page.menu = true })
            SeriesBody(api, id, page, grid, onOpen, onGrid = { grid = it; prefs.edit().putBoolean("grid:" + (profile ?: ""), it).apply() })
        }
        page.detail?.let { d -> Foot(d) { SeriesModel.target(d.volumes, d.marks)?.let { openReader(ReaderTarget(id, it.volume.id)) } } }
        SeriesSheets(api, id, page, scope)
    }
}

/** What the page is made of once it is asked for: the page itself, or why there is none yet. */
@Composable
private fun ColumnScope.SeriesBody(api: Api, id: String, page: SeriesState, grid: Boolean, onOpen: (String) -> Unit, onGrid: (Boolean) -> Unit) {
    val d = page.detail
    when {
        d != null -> SeriesContent(api, id, d, page, grid, onOpen, onGrid)
        page.failed -> Unreachable { page.failed = false; page.round++ }
        else -> Waiting { Skeleton() }
    }
}

/** The head, the tabs the series has, and the one chosen: volumes, description, or what else there is. */
@OptIn(ExperimentalFoundationApi::class)
@Composable
private fun ColumnScope.SeriesContent(api: Api, id: String, d: Detail, page: SeriesState, grid: Boolean, onOpen: (String) -> Unit, onGrid: (Boolean) -> Unit) {
    val openReader = LocalOpenReader.current
    val list = rememberLazyListState()
    val tabs = tabsOf(d)
    // The tab chosen may have gone (the last volume erased, the last edition unlinked).
    val shown = if (page.tab in tabs) page.tab else tabs.firstOrNull() ?: page.tab
    LazyColumn(Modifier.weight(1f), list) {
        item { Head(api, d) }
        if (tabs.isNotEmpty()) stickyHeader { Tabs(tabs, shown, d.info.noun) { page.tab = it } }
        when (shown) {
            SeriesTab.Volumes -> volumes(api, d, VolumeList(
                grid, page.folded.orEmpty(),
                onRead = { openReader(ReaderTarget(id, it.id)) },
                onGrid = onGrid,
                onFold = { f -> page.folded = f },
                onMenu = { page.volumeMenu = it; page.shownVolume = it },
            ))
            SeriesTab.Description -> item { Describe(d) }
            SeriesTab.Also -> item { Also(api, d, onOpen) }
        }
        item { Spacer(Modifier.height(110.dp)) }
    }
}

/** The menu of the series, the card of a volume, and what a volume held down offers. */
@Composable
private fun BoxScope.SeriesSheets(api: Api, id: String, page: SeriesState, scope: CoroutineScope) {
    SeriesMenu(
        api, id, page.menu, onClose = { page.menu = false }, onInfo = { page.tab = SeriesTab.Description },
        shown = { finished -> page.detail = page.detail?.marked(finished, null) },
        onDirection = { scope.launch { kotlinx.coroutines.delay(400); page.round++ } },
    )
    LeafSheet(page.aboutVolume != null, onClose = { page.aboutVolume = null }) {
        val v = page.shownAbout
        val s = page.detail
        if (v != null && s != null) VolumeInfo(api, v, s.info.name, s.marks[v.id], s.info.webtoon, onClose = { page.aboutVolume = null })
    }
    LeafSheet(page.volumeMenu != null, onClose = { page.volumeMenu = null }) {
        val v = page.shownVolume
        val s = page.detail
        if (v != null && s != null) {
            VolumeMenu(v, s, send = { method, path, body, shown -> page.send(scope, api, id, method, path, body, shown) }, onAbout = { page.volumeMenu = null; page.aboutVolume = v })
        }
    }
}

/** The bar over the page: the way back, and the menu of the series once there is a series to have one. */
@Composable
private fun SeriesBar(hasMenu: Boolean, onBack: () -> Unit, onMenu: () -> Unit) {
    Row(Modifier.fillMaxWidth().statusBarsPadding().height(56.dp).padding(horizontal = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        Box(Modifier.size(48.dp).clickable(onClick = onBack), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_arrow_back, Leaf.colors.ink) }
        Spacer(Modifier.weight(1f))
        if (hasMenu) Box(Modifier.size(48.dp).clickable(onClick = onMenu), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_more_vert, Leaf.colors.ink) }
    }
}

/** What a volume offers when it is held down: to be read or unread as the mark says, and its card. */
@Composable
private fun ColumnScope.VolumeMenu(v: Volume, s: Detail, send: (String, String, JSONObject?, Detail?) -> Unit, onAbout: () -> Unit) {
    val mark = s.marks[v.id]
    val read = mark?.finished == true
    val started = !read && mark != null && mark.page > 0
    Text(volumeTitle(v), style = Leaf.type.title20, color = Leaf.colors.ink)
    Text(listOfNotNull(volumeSub(v, s.info.webtoon), s.info.name).joinToString(" · "), style = Leaf.type.body13, color = Leaf.colors.inkSoft)
    // Read: only « unread »; begun: both; never opened: only « read ».
    if (!read) MenuLine(R.drawable.ic_done_all, Words.VOLUME_MARK_READ) {
        send("PATCH", "/entries/${v.id}/progress", JSONObject().put("finished", true), s.marked(true, v))
    }
    // Forgotten, not moved: `finished: false` keeps the page, and a book read to the end came back at 98 %.
    if (read || started) MenuLine(R.drawable.ic_close, Words.VOLUME_MARK_UNREAD) {
        send("DELETE", "/entries/${v.id}/progress", null, s.marked(false, v))
    }
    MenuLine(R.drawable.ic_menu_book, Words.MENU_INFO, onClick = onAbout)
}

/**
 * The line under a volume's title: its label and its pages — a webtoon's pieces are not pages, and a
 * number that says nothing to the person reading is left out — or nothing when nothing is left to say.
 */
private fun volumeSub(v: Volume, webtoon: Boolean): String? = when {
    v.title != null -> if (webtoon) volumeLabel(v) else Words.volumeLine(volumeLabel(v), v.pages)
    webtoon -> null
    else -> Words.pagesOnly(v.pages)
}

private fun volumeShortSub(v: Volume, webtoon: Boolean): String? = when {
    v.title != null -> if (webtoon) volumeLabel(v) else Words.volumeShort(volumeLabel(v), v.pages)
    webtoon -> null
    else -> Words.pagesShort(v.pages)
}

private fun volumeLabel(v: Volume) = Words.entryLabel(v.chapter, v.shown, null)
private fun volumeTitle(v: Volume) = v.title ?: volumeLabel(v).ifEmpty { v.id }

/** The hairline that keeps one thing apart from the next. */
@Composable
private fun Rule(inset: androidx.compose.ui.unit.Dp = 0.dp, end: androidx.compose.ui.unit.Dp = 0.dp) {
    Box(Modifier.fillMaxWidth().padding(start = inset, end = end).height(1.dp).background(Leaf.colors.rule.copy(alpha = 0.6f)))
}

@Composable
internal fun Tag(text: String) {
    Text(
        text, style = Leaf.type.body12, color = Leaf.colors.inkSoft,
        modifier = Modifier.border(1.dp, Leaf.colors.rule, RoundedCornerShape(50)).padding(horizontal = 10.dp, vertical = 3.dp),
    )
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Head(api: Api, d: Detail) {
    val i = d.info
    Column(Modifier.fillMaxWidth().padding(start = 16.dp, end = 16.dp, top = 12.dp, bottom = 28.dp), verticalArrangement = Arrangement.spacedBy(24.dp)) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(18.dp)) {
            Cover(api, Covers.ofSeries(i.id), i.name, Modifier.size(120.dp, 180.dp))
            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Text(i.name, style = Leaf.type.title30, color = Leaf.colors.ink, maxLines = 4, overflow = TextOverflow.Ellipsis)
                val by = (i.authors + i.artists).distinct().joinToString(" · ")
                if (by.isNotEmpty()) Text(by, style = Leaf.type.body13, color = Leaf.colors.inkSoft, maxLines = 3, overflow = TextOverflow.Ellipsis)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    i.medium?.let { Tag(ShelfModel.mediumWord(it)) }
                    i.status?.let { Tag(ShelfModel.statusWord(it)) }
                    i.publisher?.let { Tag(it) }
                }
            }
        }
        Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Text(i.noun.readOf(i.read, i.entries), style = Leaf.type.body13, color = Leaf.colors.inkSoft)
            Box(Modifier.fillMaxWidth().height(4.dp).clip(RoundedCornerShape(2.dp)).background(Leaf.colors.rule)) {
                val share = if (i.entries <= 0) 0f else (i.read.toFloat() / i.entries).coerceIn(0f, 1f)
                Box(Modifier.fillMaxWidth(share).fillMaxHeight().background(Leaf.colors.accent))
            }
        }
    }
}

@Composable
private fun Tabs(tabs: List<SeriesTab>, current: SeriesTab, noun: Noun, onTab: (SeriesTab) -> Unit) {
    Column(Modifier.fillMaxWidth().background(Leaf.colors.paper)) {
        Row(Modifier.fillMaxWidth()) {
            tabs.map { it to when (it) { SeriesTab.Volumes -> noun.tab; SeriesTab.Description -> Words.SERIES_TAB_DESCRIPTION; SeriesTab.Also -> Words.SERIES_TAB_ALSO } }.forEach { (tab, label) ->
                val on = tab == current
                Column(Modifier.weight(1f).clickable { onTab(tab) }, horizontalAlignment = Alignment.CenterHorizontally) {
                    Text(label, style = Leaf.type.label15, color = if (on) Leaf.colors.accent else Leaf.colors.inkSoft, modifier = Modifier.padding(vertical = 14.dp))
                    Box(Modifier.fillMaxWidth().height(2.dp).background(if (on) Leaf.colors.accent else Color.Transparent))
                }
            }
        }
        Box(Modifier.fillMaxWidth().height(1.dp).background(Leaf.colors.rule.copy(alpha = 0.6f)))
    }
}

/** What the list of volumes is drawn as, and what touching it does: the one place the series page hands its choices to it. */
private class VolumeList(
    val grid: Boolean, val folded: Set<String>,
    val onRead: (Volume) -> Unit, val onGrid: (Boolean) -> Unit, val onFold: (Set<String>) -> Unit, val onMenu: (Volume) -> Unit,
)

private fun androidx.compose.foundation.lazy.LazyListScope.volumes(api: Api, d: Detail, list: VolumeList) {
    val lines = SeriesModel.lines(d.volumes, d.arcs, list.folded)
    item { VolumesHeader(d, list) }
    groupedLines(lines, list.grid).forEach { g ->
        when (g) {
            is Line.Saga -> item { SagaHeader(g, list) }
            is Line.Stretch -> item { StretchHeader(g.arc) }
            is Line.Row -> item { Column { VolumeRow(g.volume, d.marks[g.volume.id], d.info.webtoon, onClick = { list.onRead(g.volume) }) { list.onMenu(g.volume) }; Rule(16.dp, 16.dp) } }
            is List<*> -> g.chunked(3).forEach { row -> item { VolumeGridRow(api, d, row.filterIsInstance<Volume>(), list) } }
        }
    }
}

/** A grid is rows of three between the headers; the headers cut it where a saga or an arc begins. */
private fun groupedLines(lines: List<Line>, grid: Boolean): List<Any> {
    var run = ArrayList<Volume>()
    val groups = ArrayList<Any>()
    for (line in lines) {
        if (line is Line.Row) { if (grid) run.add(line.volume) else groups.add(line) }
        else { if (run.isNotEmpty()) { groups.add(run); run = ArrayList() }; groups.add(line) }
    }
    if (run.isNotEmpty()) groups.add(run)
    return groups
}

/** How many there are, and the two ways to look at them. */
@Composable
private fun VolumesHeader(d: Detail, list: VolumeList) {
    val sagas = d.arcs.count { a -> a.unit == "VOLUME" && a.parentId == null && d.arcs.any { it.parentId == a.id } }
    Column {
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 12.dp, top = 12.dp, bottom = 4.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(
                if (sagas > 0) Words.seriesSagas(d.volumes.size, sagas, d.info.noun) else Words.seriesCount(d.volumes.size, d.info.read, d.info.noun),
                style = Leaf.type.body13, color = Leaf.colors.inkSoft, modifier = Modifier.weight(1f),
            )
            ModeButton(R.drawable.ic_view_list, !list.grid) { list.onGrid(false) }
            ModeButton(R.drawable.ic_grid_view, list.grid) { list.onGrid(true) }
        }
        Rule(16.dp, 16.dp)
    }
}

@Composable
private fun SagaHeader(g: Line.Saga, list: VolumeList) {
    Row(
        Modifier.fillMaxWidth().background(Leaf.colors.surface).clickable {
            list.onFold(if (g.arc.id in list.folded) list.folded - g.arc.id else list.folded + g.arc.id)
        }.padding(horizontal = 16.dp, vertical = 14.dp),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Glyph(if (g.collapsed) R.drawable.ic_chevron_right else R.drawable.ic_expand_more, Leaf.colors.ink, 20.dp)
        Text(g.arc.name, style = Leaf.type.label14, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
        Text(Words.stretchRange(g.arc.from, g.arc.to), style = Leaf.type.body12, color = Leaf.colors.inkFaint)
    }
}

@Composable
private fun StretchHeader(arc: Arc) {
    Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp, top = 12.dp, bottom = 6.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
        Box(Modifier.width(2.dp).height(16.dp).background(Leaf.colors.accent))
        Text(arc.name, style = Leaf.type.body13, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
        Text(Words.stretchRange(arc.from, arc.to), style = Leaf.type.body12, color = Leaf.colors.inkFaint)
    }
}

/** Three volumes across, the last row filled up with air so that its tiles are the width of the others. */
@Composable
private fun VolumeGridRow(api: Api, d: Detail, row: List<Volume>, list: VolumeList) {
    val mixed = HomeModel.mixesKinds(d.volumes)
    Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 10.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
        row.forEach { v -> Box(Modifier.weight(1f)) { VolumeTile(api, v, d.marks[v.id], d.info.webtoon, mixed, onClick = { list.onRead(v) }) { list.onMenu(v) } } }
        repeat(3 - row.size) { Box(Modifier.weight(1f)) }
    }
}

@Composable
private fun ModeButton(icon: Int, on: Boolean, onClick: () -> Unit) {
    Box(
        Modifier.size(44.dp).clip(CircleShape).background(if (on) Leaf.colors.accentWash else Color.Transparent).clickable(onClick = onClick),
        contentAlignment = Alignment.Center,
    ) { Glyph(icon, if (on) Leaf.colors.accent else Leaf.colors.inkSoft, 22.dp) }
}

@Composable
private fun VolumeRow(v: Volume, mark: Mark?, webtoon: Boolean, onClick: () -> Unit, onMenu: () -> Unit) {
    // No cover here: the grid is the way to look at them, and the list is the way to find one.
    Row(Modifier.fillMaxWidth().combinedClickable(onClick = onClick, onLongClick = onMenu).padding(start = 16.dp, end = 4.dp, top = 12.dp, bottom = 12.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(14.dp)) {
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(volumeTitle(v), style = Leaf.type.label15, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
            volumeSub(v, webtoon)?.let { Text(it, style = Leaf.type.body12, color = Leaf.colors.inkSoft) }
            when {
                mark?.finished == true -> Text(Words.VOLUME_READ, style = Leaf.type.body12, color = Leaf.colors.inkFaint)
                // A webtoon says « 42 % » where the others say their page, as the desktop's row does: a chapter is one strip.
                mark != null && mark.page > 0 -> Text(
                    if (webtoon) (if (v.pages > 0) Words.shareRead(mark.page, v.pages) else Words.VOLUME_STARTED) else Words.pageOf(mark.page, v.pages),
                    style = Leaf.type.body12, color = Leaf.colors.inkFaint,
                )
            }
        }
        StateRing(mark, v.pages)
        Box(Modifier.size(44.dp).clickable(onClick = onMenu), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_more_vert, Leaf.colors.inkSoft, 22.dp) }
    }
}

/**
 * Where the reader stands on a line, as the desktop's `VolumeState` draws it: a ring along the share read,
 * filled with a tick once it is read, and nothing when it was never opened. A line has no bottom edge to lay
 * a bar on, as a cover has.
 */
@Composable
private fun StateRing(mark: Mark?, pages: Int) {
    val read = mark?.finished == true
    val started = mark != null && mark.page > 0
    if (!read && !started) return
    val part = if (read) 1f else if (pages > 0) (mark.page.toFloat() / pages).coerceIn(0.04f, 1f) else 0.04f
    val rule = Leaf.colors.rule
    val accent = Leaf.colors.accent
    Box(Modifier.size(24.dp), contentAlignment = Alignment.Center) {
        androidx.compose.foundation.Canvas(Modifier.fillMaxSize()) {
            val stroke = androidx.compose.ui.graphics.drawscope.Stroke(2.dp.toPx())
            val inset = 1.5.dp.toPx()
            val box = androidx.compose.ui.geometry.Size(size.width - 2 * inset, size.height - 2 * inset)
            val at = androidx.compose.ui.geometry.Offset(inset, inset)
            drawArc(rule, 0f, 360f, false, at, box, style = stroke)
            drawArc(accent, -90f, 360f * part, false, at, box, style = stroke)
            // Under way: the desktop's small triangle at the centre, as a tick says it is done.
            if (!read) {
                val cx = size.width / 2
                val cy = size.height / 2
                val tri = androidx.compose.ui.graphics.Path().apply {
                    moveTo(cx - 1.8.dp.toPx(), cy - 3.dp.toPx())
                    lineTo(cx + 3.2.dp.toPx(), cy)
                    lineTo(cx - 1.8.dp.toPx(), cy + 3.dp.toPx())
                    close()
                }
                drawPath(tri, accent)
            }
        }
        if (read) Box(Modifier.size(16.dp).background(accent, CircleShape), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_check, Leaf.colors.onAccent, 12.dp) }
    }
}

@Composable
private fun VolumeTile(api: Api, v: Volume, mark: Mark?, webtoon: Boolean, mixed: Boolean, onClick: () -> Unit, onMenu: () -> Unit) {
    Column(Modifier.fillMaxWidth().combinedClickable(onClick = onClick, onLongClick = onMenu), verticalArrangement = Arrangement.spacedBy(2.dp)) {
        Box {
            val read = mark?.finished == true
            val share = if (mark == null || read || v.pages <= 0 || mark.page <= 0) null else (mark.page.toFloat() / v.pages)
            Cover(
                api, Covers.ofEntry(v.id), volumeTitle(v), Modifier.fillMaxWidth().aspectRatio(2f / 3f), share,
                number = if (v.borrowedCover) v.shown?.let { Words.numberWord(it) } else null,
                word = if (v.borrowedCover && mixed) Words.coverWord(v.chapter) else null,
            )
            if (read) {
                Box(Modifier.align(Alignment.TopEnd).padding(8.dp).size(24.dp).background(Leaf.colors.accent, CircleShape), contentAlignment = Alignment.Center) {
                    Glyph(R.drawable.ic_check, Leaf.colors.onAccent, 16.dp)
                }
            }
        }
        Spacer(Modifier.height(4.dp))
        Text(volumeTitle(v), style = Leaf.type.body13, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
        volumeShortSub(v, webtoon)?.let { Text(it, style = Leaf.type.body12, color = Leaf.colors.inkFaint, maxLines = 1) }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Describe(d: Detail) {
    val i = d.info
    Column(Modifier.fillMaxWidth().padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Text(i.summary ?: Words.SERIES_NO_SUMMARY, style = Leaf.type.body14, color = if (i.summary != null) Leaf.colors.ink else Leaf.colors.inkSoft)
        if (i.genres.isNotEmpty()) FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) { i.genres.forEach { Tag(it) } }
        val facts = factsOf(d)
        facts.forEach { (name, value) ->
            Column {
                Row(Modifier.fillMaxWidth().padding(vertical = 12.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                    Text(name, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
                    Text(value, style = Leaf.type.body13, color = Leaf.colors.ink)
                }
                Box(Modifier.fillMaxWidth().height(1.dp).background(Leaf.colors.rule.copy(alpha = 0.6f)))
            }
        }
    }
}

@Composable
private fun Also(api: Api, d: Detail, onOpen: (String) -> Unit) {
    val here = d.info.id
    // The way walked: the one the file marks, until the person picks another on this page.
    var picked by remember(here) { mutableStateOf<String?>(null) }
    var unfolded by remember(here) { mutableStateOf(false) }
    val way = ReadingOrders.chosen(d.orders, picked)
    Column(Modifier.fillMaxWidth().padding(16.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        if (d.editions.isEmpty() && d.sameUniverse.isEmpty() && way == null) Text(Words.ALSO_NOTHING, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
        if (d.editions.isNotEmpty()) {
            Text(Words.ALSO_EDITIONS, style = Leaf.type.title20, color = Leaf.colors.ink)
            d.editions.forEach { Related(api, it, onOpen) }
        }
        if (way != null) {
            // The universe declares a way through: a tile per step and not per series, a work being able to come round again.
            Text(Words.ALSO_UNIVERSE, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.padding(top = 8.dp))
            Text(
                way.name, style = Leaf.type.label15, color = Leaf.colors.ink,
                modifier = Modifier.fillMaxWidth().clickable(enabled = d.orders.size > 1) { unfolded = !unfolded }.padding(vertical = 6.dp),
            )
            if (unfolded) d.orders.forEach { other ->
                Text(
                    other.name, style = Leaf.type.body13, color = Leaf.colors.ink,
                    modifier = Modifier.fillMaxWidth()
                        .background(if (other.id == way.id) Leaf.colors.accentWash else Leaf.colors.surface, RoundedCornerShape(10.dp))
                        .clickable { picked = other.id; unfolded = false }.padding(horizontal = 14.dp, vertical = 10.dp),
                )
            }
            val reading = SeriesModel.target(d.volumes, d.marks)?.volume?.number
            val mark = ReadingOrders.hereStep(way, here, reading)
            way.steps.forEachIndexed { at, step ->
                StepTile(api, step, ReadingOrders.seriesOf(step, d.universe), at == mark, here, onOpen)
            }
            val outside = ReadingOrders.outside(way, d.universe, here)
            if (outside.isNotEmpty()) {
                Text(Words.WAY_OUTSIDE, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.padding(top = 8.dp))
                outside.forEach { Related(api, it, onOpen) }
            }
        } else if (d.sameUniverse.isNotEmpty()) {
            Text(Words.ALSO_UNIVERSE, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.padding(top = 8.dp))
            d.sameUniverse.forEach { Related(api, it, onOpen) }
        }
    }
}

/** A step of a way: the work, what stretch of it, and « ici » when it is the one being read. */
@Composable
private fun StepTile(api: Api, step: WayStep, series: Related?, here: Boolean, hereId: String, onOpen: (String) -> Unit) {
    val line = ReadingOrders.range(step).ifEmpty { series?.line.orEmpty() }
    val opens = series?.takeIf { it.id != hereId }
    Row(
        Modifier.fillMaxWidth().clickable(enabled = opens != null) { opens?.let { onOpen(it.id) } }.padding(vertical = 4.dp),
        horizontalArrangement = Arrangement.spacedBy(14.dp), verticalAlignment = Alignment.CenterVertically,
    ) {
        Cover(api, series?.let { Covers.ofSeries(it.id) }.orEmpty(), step.work, Modifier.size(52.dp, 78.dp))
        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(step.work, style = Leaf.type.label15, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
            val said = if (here) Words.hereToo(line) else line
            if (said.isNotEmpty()) Text(said, style = Leaf.type.body12, color = if (here) Leaf.colors.accent else Leaf.colors.inkSoft, maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
    }
}

@Composable
private fun Related(api: Api, r: Related, onOpen: (String) -> Unit) {
    Row(Modifier.fillMaxWidth().clickable { onOpen(r.id) }.padding(vertical = 4.dp), horizontalArrangement = Arrangement.spacedBy(14.dp), verticalAlignment = Alignment.CenterVertically) {
        Cover(api, Covers.ofSeries(r.id), r.name, Modifier.size(52.dp, 78.dp))
        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(
                if (r.edition) Words.KIND_EDITION else Words.KIND_SERIES, style = Leaf.type.caption11, color = Leaf.colors.accent,
                modifier = Modifier.background(Leaf.colors.accentWash, RoundedCornerShape(50)).padding(horizontal = 8.dp, vertical = 1.dp),
            )
            Text(r.name, style = Leaf.type.label15, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
            Text(r.line, style = Leaf.type.body12, color = Leaf.colors.inkSoft, maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
    }
}

@Composable
private fun BoxScope.Foot(d: Detail, onClick: () -> Unit) {
    val target = SeriesModel.target(d.volumes, d.marks) ?: return
    val label = volumeLabel(target.volume).ifEmpty { volumeTitle(target.volume) }
    Box(
        Modifier.align(Alignment.BottomCenter).fillMaxWidth()
            .background(Brush.verticalGradient(listOf(Color.Transparent, Leaf.colors.paper, Leaf.colors.paper)))
            .navigationBarsPadding().padding(start = 16.dp, end = 16.dp, top = 24.dp, bottom = 12.dp),
    ) {
        LeafButton(
            when (target.go) {
                Go.Resume -> Words.resumeAt(label, target.page)
                Go.Start -> Words.startAt(label)
                Go.Again -> Words.readAgain(label)
            },
            enabled = true, icon = R.drawable.ic_play_arrow, onClick = onClick,
        )
    }
}

@Composable
private fun Unreachable(onRetry: () -> Unit) {
    Column(Modifier.fillMaxSize().padding(24.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterVertically)) {
        Glyph(R.drawable.ic_cloud_off, Leaf.colors.inkSoft, 40.dp)
        Text(Words.SERIES_UNREACHABLE, style = Leaf.type.title20, color = Leaf.colors.ink)
        Text(Words.SERIES_UNREACHABLE_HELP, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
        Box(Modifier.width(220.dp)) { LeafButton(Words.RETRY, enabled = true, icon = R.drawable.ic_refresh, onClick = onRetry) }
    }
}

/** The page's shape while it is asked for: blocks where things will be, and nothing that moves. */
@Composable
private fun Skeleton() {
    val block = Leaf.colors.onPaper
    Column(Modifier.fillMaxSize().padding(16.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
        Row(horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            Box(Modifier.size(120.dp, 180.dp).clip(RoundedCornerShape(10.dp)).background(block))
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Box(Modifier.width(160.dp).height(22.dp).clip(RoundedCornerShape(6.dp)).background(block))
                Box(Modifier.width(110.dp).height(14.dp).clip(RoundedCornerShape(6.dp)).background(block))
            }
        }
        repeat(4) {
            Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                Box(Modifier.size(64.dp, 96.dp).clip(RoundedCornerShape(8.dp)).background(block))
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Box(Modifier.width(180.dp).height(16.dp).clip(RoundedCornerShape(6.dp)).background(block))
                    Box(Modifier.width(120.dp).height(12.dp).clip(RoundedCornerShape(6.dp)).background(block))
                }
            }
        }
    }
}

/**
 * The card of a volume as the reader's mockup draws it: « Tome 2 · Titre » with its cross, the cover beside
 * the facts (name in grey, value to its right), the reading with its bar, then the summary. The ISBN is
 * a plain line: the barcode is not drawn.
 */
@Composable
internal fun VolumeInfo(api: Api, v: Volume, series: String, mark: Mark?, webtoon: Boolean, onClose: () -> Unit, onChapter: ((Int) -> Unit)? = null) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(Words.entryLabel(v.chapter, v.shown, v.title).ifEmpty { v.id }, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
        Box(Modifier.size(44.dp).clickable(onClick = onClose), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_close, Leaf.colors.inkSoft, 22.dp) }
    }
    val finished = mark?.finished == true
    val started = mark != null && (mark.page > 0 || finished)
    // A number that is not an ISBN draws no bars and keeps its plain line among the facts.
    val code = remember(v.isbn) { v.isbn?.let { Ean.read(it) } }
    var chapters by remember(v.id) { mutableStateOf<List<ChapterMark>>(emptyList()) }
    LaunchedEffect(v.id) {
        chapters = withContext(Dispatchers.IO) {
            api.found("/entries/${v.id}/chapters")?.let { SeriesModel.parseChapters(it) }
        }.orEmpty()
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
        Cover(api, Covers.ofEntry(v.id), volumeTitle(v), Modifier.size(112.dp, 168.dp))
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            infoFacts(v, series, webtoon, code).forEach { (name, value) ->
                Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                    Text(name, style = Leaf.type.body12, color = Leaf.colors.inkFaint, modifier = Modifier.width(78.dp))
                    Text(value, style = Leaf.type.body13, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
                }
            }
            mark?.takeIf { started }?.let { ReadingFact(v, it, finished, webtoon) }
        }
    }
    v.summary?.let { Text(it, style = Leaf.type.body13, color = Leaf.colors.inkSoft) }
    if (chapters.isNotEmpty()) ChapterList(chapters, mark, finished, webtoon, onChapter)
    code?.let { IsbnKey(it) }
}

/** The facts of a volume that it has an answer for, in the order the card says them. */
private fun infoFacts(v: Volume, series: String, webtoon: Boolean, code: Ean.Code?): List<Pair<String, String>> = listOfNotNull(
    Words.INFO_SERIES to series,
    v.authors.takeIf { it.isNotEmpty() }?.let { Words.INFO_AUTHORS to it.joinToString(", ") },
    v.artists.takeIf { it.isNotEmpty() }?.let { Words.INFO_ARTISTS to it.joinToString(", ") },
    v.pages.takeIf { it > 0 && !webtoon }?.let { Words.INFO_PAGES to it.toString() },
    v.chapters.takeIf { it > 0 }?.let { Words.INFO_CHAPTERS to it.toString() },
    v.published?.let { Words.INFO_PUBLISHED to Words.publishedOn(it) },
    v.isbn?.takeIf { code == null }?.let { Words.INFO_ISBN to it },
)

/** How far the volume is read, and a bar for it when pages can be counted. */
@Composable
private fun ReadingFact(v: Volume, mark: Mark, finished: Boolean, webtoon: Boolean) {
    Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Text(Words.INFO_READ, style = Leaf.type.body12, color = Leaf.colors.inkFaint, modifier = Modifier.width(78.dp))
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(
                if (finished) Words.VOLUME_READ else if (webtoon) Words.VOLUME_STARTED else Words.pageOf(mark.page, v.pages),
                style = Leaf.type.body13, color = Leaf.colors.ink,
            )
            if (!webtoon && !finished && v.pages > 0) Box(Modifier.fillMaxWidth().height(4.dp).clip(RoundedCornerShape(2.dp)).background(Leaf.colors.rule)) {
                Box(Modifier.fillMaxWidth((mark.page.toFloat() / v.pages).coerceIn(0f, 1f)).fillMaxHeight().background(Leaf.colors.accent))
            }
        }
    }
}

/** The chapters of a volume, the one the reader is in lit, each opening the page it begins on when the caller can take it there. */
@Composable
private fun ChapterList(chapters: List<ChapterMark>, mark: Mark?, finished: Boolean, webtoon: Boolean, onChapter: ((Int) -> Unit)?) {
    Text(Words.INFO_CHAPTER_LIST, style = Leaf.type.label13, color = Leaf.colors.inkFaint, letterSpacing = 1.sp)
    // The chapter the reader is in: the last that begins on or before the page.
    val now = mark?.takeIf { !finished && it.page > 0 }?.let { m -> chapters.indexOfLast { c -> c.startPage != null && c.startPage + 1 <= m.page } }
    Column {
        chapters.forEachIndexed { at, c ->
            val here = at == now
            Row(
                Modifier.fillMaxWidth().background(if (here) Leaf.colors.accentWash else Color.Transparent, RoundedCornerShape(10.dp))
                    .then(if (onChapter != null && c.startPage != null) Modifier.clickable { onChapter(c.startPage) } else Modifier)
                    .padding(horizontal = 12.dp, vertical = 12.dp),
                verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                if (here) Glyph(R.drawable.ic_play_arrow, Leaf.colors.accent, 16.dp)
                Text(
                    c.label, style = if (here) Leaf.type.label14 else Leaf.type.body14,
                    color = if (here) Leaf.colors.accent else Leaf.colors.ink, modifier = Modifier.weight(1f),
                )
                if (!webtoon) c.startPage?.let { Text(Words.chapterPage(it + 1), style = Leaf.type.body12, color = Leaf.colors.inkFaint) }
            }
        }
    }
}

/** The lines under « Description »: only those the series has an answer for. */
internal fun factsOf(d: Detail): List<Pair<String, String>> {
    val i = d.info
    return listOfNotNull(
        i.publisher?.let { Words.FACT_PUBLISHER to it },
        i.language?.let { Words.FACT_LANGUAGE to ShelfModel.languageWord(it) },
        SeriesModel.years(d.volumes)?.let { Words.FACT_YEARS to it },
        (i.chosenDirection ?: i.direction)?.takeIf { !i.webtoon }?.let { Words.FACT_DIRECTION to Words.directionWord(it) },
    )
}

/** The tabs a series has: one with nothing to show does not exist. */
private fun tabsOf(d: Detail): List<SeriesTab> = listOfNotNull(
    SeriesTab.Volumes.takeIf { d.volumes.isNotEmpty() },
    SeriesTab.Description.takeIf { d.info.summary != null || d.info.genres.isNotEmpty() || factsOf(d).isNotEmpty() },
    SeriesTab.Also.takeIf { d.editions.isNotEmpty() || d.sameUniverse.isNotEmpty() || d.orders.isNotEmpty() },
)
