package github.pierrickbrd.leaf

import android.app.Activity
import androidx.activity.compose.BackHandler
import androidx.compose.animation.core.animateDecay
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.calculatePan
import androidx.compose.foundation.gestures.calculateZoom
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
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
import androidx.compose.foundation.gestures.scrollBy
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.pager.HorizontalPager
import androidx.compose.foundation.pager.VerticalPager
import androidx.compose.foundation.pager.rememberPagerState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.nestedscroll.nestedScroll
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.input.pointer.positionChanged
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject
import kotlin.math.roundToInt

/** What the reader is opened on: the series it belongs to and the volume to read. */
data class ReaderTarget(val series: String, val entry: String)

/** Opens the reader on a volume, from wherever one is offered; set by the shell, which draws the reader over everything. */
val LocalOpenReader = compositionLocalOf<(ReaderTarget) -> Unit> { {} }

/**
 * Tells the server where the reader is. A page turned is written after a second of rest, so that a run
 * of quick turns is one write, and what is left unsent when the reader closes is written then — from
 * a scope of its own, since the screen that asked is already gone.
 */
internal object ProgressWriter {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    // One at a time and in the order asked: what follows a write must not overtake it, or the page that
    // asks the server again on leaving the reader would read the progress from before the last page.
    private val line = kotlinx.coroutines.sync.Mutex()
    fun send(api: Api, entry: String, body: JSONObject, lost: () -> Unit = {}) {
        // The library of the page turned, not of the moment the write gets its turn: leaving a personal library for
        // the common one while a write waits would send the page to a library that does not hold the entry.
        val library = api.library
        scope.launch {
            val reply = line.withLock { api.call("PATCH", "/entries/$entry/progress", body, library = library) }
            if (reply !is Reply.Answered || reply.status !in 200..299) lost()
        }
    }
    /** Runs [block] once every write asked so far has reached the server. */
    fun afterWrites(block: () -> Unit) { scope.launch { line.withLock { block() } } }
}

private fun backdropColour(b: Backdrop) = when (b) {
    Backdrop.Black -> Color.Black
    Backdrop.Grey -> Color(0xFF3A3A3A)
    Backdrop.White -> Color.White
}

/**
 * « 6 · Lecteur » of the mockup. At rest only the page is there; a touch in the middle brings the bars,
 * a touch on the edges turns the page, in the direction the screen shows (a manga's left edge goes
 * forward). The server is told of every page, a second after it was reached and once more on leaving.
 */
@Composable
fun ReaderScreen(api: Api, target: ReaderTarget, reading: ReadingPrefs, onClose: () -> Unit, onOpen: (ReaderTarget) -> Unit, onBackToSeries: () -> Unit) {
    val context = LocalContext.current
    val density = LocalDensity.current
    // In steps of two hundred pixels, as the desktop (`WidthStep`): a width that varies by a few pixels would be a new image each time.
    val width = with(density) { LocalConfiguration.current.screenWidthDp.dp.roundToPx() }.let { (it + 199) / 200 * 200 }
    var book by remember(target.entry) { mutableStateOf<ReaderBook?>(null) }
    var failed by remember(target.entry) { mutableStateOf(false) }
    var round by remember { mutableIntStateOf(0) }
    LaunchedEffect(target.entry, round) {
        failed = false
        val loaded = ReaderModel.load(api, target.series, target.entry, width)
        if (loaded == null) failed = true else book = loaded
    }

    val view = LocalView.current
    val controlsOn = remember { mutableStateOf(false) }
    // The system bars follow the reader's own: shown with them, away at rest.
    // Applied when the screen opens and at each change of the controls, which is all the key lets it do: the bars the system
    // brings back by a swipe are left alone by a page turned.
    LaunchedEffect(controlsOn.value) {
        val window = (context as? Activity)?.window
        val controller = window?.let { WindowCompat.getInsetsController(it, view) }
        controller?.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        if (controlsOn.value) controller?.show(WindowInsetsCompat.Type.systemBars()) else controller?.hide(WindowInsetsCompat.Type.systemBars())
    }
    DisposableEffect(Unit) {
        val window = (context as? Activity)?.window
        onDispose { window?.let { WindowCompat.getInsetsController(it, view).show(WindowInsetsCompat.Type.systemBars()) } }
    }
    DisposableEffect(reading.keepAwake) {
        view.keepScreenOn = reading.keepAwake
        onDispose { view.keepScreenOn = false }
    }

    Box(Modifier.fillMaxSize().background(backdropColour(reading.backdrop)).clickable(interactionSource = null, indication = null) {}) {
        val b = book
        when {
            b != null -> Reading(api, b, target, reading, width, controlsOn, onClose, onOpen, onBackToSeries)
            failed -> Column(
                Modifier.fillMaxSize().padding(24.dp), horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterVertically),
            ) {
                Glyph(R.drawable.ic_cloud_off, Color.White, 40.dp)
                Text(Words.READER_BOOK_FAILED, style = Leaf.type.title20, color = Color.White, textAlign = TextAlign.Center)
                Text(Words.READER_BOOK_FAILED_HELP, style = Leaf.type.body13, color = Color.White.copy(alpha = 0.7f), textAlign = TextAlign.Center)
                Box(Modifier.width(220.dp)) { LeafButton(Words.RETRY, enabled = true, icon = R.drawable.ic_refresh) { round++ } }
                Box(Modifier.width(220.dp)) { LeafButton(Words.READER_BACK_SERIES, enabled = true, filled = false, onClick = onClose) }
            }
            else -> Column(Modifier.fillMaxSize().statusBarsPadding().padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                // The shape of a page while it is asked for, and nothing that moves.
                Box(Modifier.fillMaxWidth().weight(1f).clip(RoundedCornerShape(8.dp)).background(Color.White.copy(alpha = 0.08f)))
            }
        }
        if (b == null) {
            Box(Modifier.statusBarsPadding().size(48.dp).clickable(onClick = onClose), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_arrow_back, Color.White) }
            BackHandler(onBack = onClose)
        }
    }
}

/** How long the next chapter is offered at the foot of a strip: fifteen, as the desktop's: six ran out under the thumb. */
private const val OFFER_MS = 15_000

private enum class Sheet { None, Volume, Settings }

@Composable
private fun BoxScope.Reading(
    api: Api, book: ReaderBook, target: ReaderTarget, reading: ReadingPrefs, width: Int, controlsOn: androidx.compose.runtime.MutableState<Boolean>,
    onClose: () -> Unit, onOpen: (ReaderTarget) -> Unit, onBackToSeries: () -> Unit,
) {
    val scope = rememberCoroutineScope()
    var direction by remember(book) { mutableStateOf(book.direction) }
    val rtl = direction == ReadingDirection.RightToLeft
    val vertical = direction == ReadingDirection.Vertical
    val count = book.pages.size
    // One more than the pages: the one after the last holds the card that says the volume is done.
    val total = count + 1
    var controls by controlsOn
    var sheet by remember { mutableStateOf(Sheet.None) }
    var zoomed by remember { mutableStateOf(false) }
    val pager = rememberPagerState(initialPage = book.start.coerceIn(0, (count - 1).coerceAtLeast(0))) { total }
    val strip = rememberLazyListState(initialFirstVisibleItemIndex = book.start.coerceIn(0, (count - 1).coerceAtLeast(0)))
    val current = if (book.webtoon) strip.firstVisibleItemIndex else pager.currentPage
    val page = current.coerceIn(0, (count - 1).coerceAtLeast(0))
    val starts = remember(book) { ReaderModel.starts(book.chapters) }

    KeepTheProgress(api, book, target, page, width)

    fun goto(index: Int) {
        val to = index.coerceIn(0, (count - 1).coerceAtLeast(0))
        scope.launch { if (book.webtoon) strip.scrollToItem(to) else pager.scrollToPage(to) }
    }
    fun step(forward: Boolean) {
        scope.launch {
            if (book.webtoon) return@launch
            val to = (pager.currentPage + if (forward) 1 else -1).coerceIn(0, total - 1)
            if (reading.change == PageChange.Slide) pager.animateScrollToPage(to) else pager.scrollToPage(to)
        }
    }

    BackHandler(sheet != Sheet.None) { sheet = Sheet.None }
    BackHandler(sheet == Sheet.None && controls) { controls = false }
    BackHandler(sheet == Sheet.None && !controls, onClose)

    val onTouch = { fraction: Offset ->
        // A touch at the middle shows or hides the bars; at the sides it turns the page, towards where the screen says.
        val along = if (vertical) fraction.y else fraction.x
        when {
            controls -> controls = false
            along in 0.33f..0.67f || book.webtoon -> controls = true
            else -> {
                val towardsEnd = if (vertical) along > 0.5f else (along > 0.5f) != rtl
                step(towardsEnd)
            }
        }
    }

    // Reading alone: the strip scrolls by itself until the bottom, and the next chapter then follows after a count.
    var auto by remember { mutableStateOf(false) }
    val screenHeight = with(LocalDensity.current) { LocalConfiguration.current.screenHeightDp.dp.toPx() }
    val atBottom = book.webtoon && !strip.canScrollForward && count > 0
    // The reader has moved the strip, by hand or by the A: its foot reached by itself on opening offers nothing.
    var moved by remember { mutableStateOf(false) }
    var offer by remember { mutableStateOf(false) }
    var offerClosed by remember(book) { mutableStateOf(false) }
    ScrollAlone(auto, book.webtoon, strip, screenHeight, reading.stripAutoSpeed, onStart = { moved = true }, onFoot = { auto = false })
    OfferTheNext(atBottom, moved, offerClosed, offer, book.next != null) { offer = it }
    HideTheBars(book.webtoon, reading, strip, screenHeight, rememberUpdatedState(auto), controlsOn)

    if (book.webtoon) {
        Webtoon(
            api, book, target, reading, width, strip, offer = offer, onTouch = onTouch,
            onHandScroll = { auto = false; moved = true },
            lastImageShowsEnd = atBottom && moved && !offerClosed,
            onOpen = { v -> offer = false; onOpen(ReaderTarget(target.series, v.id)) }, onBackToSeries = onBackToSeries,
            onStay = { offerClosed = true; offer = false },
        )
    } else {
        Pages(
            api, book, target, reading, width, pager, vertical, rtl, zoomed, onTouch, onZoomed = { zoomed = it },
            onOpen = onOpen, onBackToSeries = onBackToSeries, onStay = { goto(count - 1) },
        )
    }

    Bars(
        book, controls, auto, starts, page, rtl, onClose, onSheet = { sheet = it }, onAuto = { auto = !auto },
        onOpen = { onOpen(ReaderTarget(target.series, it.id)) }, goto = ::goto,
    )

    LeafSheet(sheet == Sheet.Volume, onClose = { sheet = Sheet.None }) {
        VolumeInfo(
            api, book.entry, book.info.name, Mark(page + 1, count, false), book.webtoon, onClose = { sheet = Sheet.None },
            onChapter = { start -> sheet = Sheet.None; goto(start) },
        )
    }
    LeafSheet(sheet == Sheet.Settings, onClose = { sheet = Sheet.None }) {
        SettingsSheet(api, book, reading, direction, onDirection = { direction = it }) { sheet = Sheet.None }
    }
}

/**
 * What the server holds of this volume, updated as it is told, and whether the first word must say « backwards »:
 * the page shown is written a second after it settles, and once more when the reader leaves. The pages near it are
 * asked for before they are needed.
 */
@Composable
internal fun KeepTheProgress(api: Api, book: ReaderBook, target: ReaderTarget, page: Int, width: Int) {
    val count = book.pages.size
    var held by remember(book) { mutableIntStateOf(book.held) }
    var rewindFirst by remember(book) { mutableStateOf(book.finishedBefore) }
    var sent by remember(book) { mutableIntStateOf(-1) }
    fun write(at: Int) {
        if (count == 0 || at == sent) return
        val body = ReaderModel.record(at, count, held, rewindFirst)
        sent = at
        held = at
        rewindFirst = false
        // As the desktop: a write that did not land is still owed, and still owed its `rewind` — lost, the
        // server keeps the old position and ignores every lower page of the re-read after it.
        val rewound = body.optBoolean("rewind")
        ProgressWriter.send(api, target.entry, body) {
            sent = -1
            if (rewound) rewindFirst = true
        }
    }
    val latest = rememberUpdatedState(page)
    LaunchedEffect(page) {
        delay(1000)
        write(page)
    }
    DisposableEffect(book) {
        onDispose {
            write(latest.value)
            ProgressWriter.afterWrites { Changes.touched(target.series) }
        }
    }
    LaunchedEffect(page) {
        withContext(Dispatchers.IO) {
            for (n in (page - 1)..(page + 2)) book.pages.getOrNull(n)?.let { PageImages.load(api, target.entry, it.number, width) }
        }
    }
}

/** The strip scrolls by itself while [auto] is on, by [speedSetting] — and stops at the foot, which is then said by [onFoot]. */
@Composable
private fun ScrollAlone(
    auto: Boolean, webtoon: Boolean, strip: androidx.compose.foundation.lazy.LazyListState, screenHeight: Float, speedSetting: Int,
    onStart: () -> Unit, onFoot: () -> Unit,
) {
    LaunchedEffect(auto, webtoon) {
        if (!auto || !webtoon) return@LaunchedEffect
        onStart()
        // A twenty-fifth of a screen a second at the slowest step, four tenths at the fastest, as the desktop's A.
        val speed = screenHeight * 0.04f * Math.pow(10.0, speedSetting / 10.0).toFloat()
        var before = androidx.compose.runtime.withFrameNanos { it }
        while (true) {
            val now = androidx.compose.runtime.withFrameNanos { it }
            val dt = (now - before) / 1_000_000_000f
            before = now
            if (!strip.canScrollForward) break
            strip.scrollBy(speed * dt)
        }
        // The foot: it stops there, and what follows is offered.
        onFoot()
    }
}

/**
 * The foot of a chapter reached by the reader offers the next one for fifteen seconds; leaving it puts the offer away.
 * Put away by its cross it stays away for this chapter; run out, it comes back at the foot (the desktop's `ReaderNextPopup`).
 */
@Composable
private fun OfferTheNext(atBottom: Boolean, moved: Boolean, closed: Boolean, offer: Boolean, hasNext: Boolean, setOffer: (Boolean) -> Unit) {
    LaunchedEffect(atBottom, moved, closed) { setOffer(atBottom && moved && !closed) }
    LaunchedEffect(offer) {
        if (!offer || !hasNext) return@LaunchedEffect
        delay(OFFER_MS.toLong())
        setOffer(false)
    }
}

/** When the bars go: scrolling down sends them away, and they come back as the reader chose. */
@Composable
private fun HideTheBars(
    webtoon: Boolean, reading: ReadingPrefs, strip: androidx.compose.foundation.lazy.LazyListState, screenHeight: Float,
    autoNow: androidx.compose.runtime.State<Boolean>, controlsOn: androidx.compose.runtime.MutableState<Boolean>,
) {
    var controls by controlsOn
    LaunchedEffect(webtoon, reading.stripControls, reading.stripAtRest) {
        if (!webtoon) return@LaunchedEffect
        var last = strip.firstVisibleItemIndex.toFloat() * screenHeight / 2 + strip.firstVisibleItemScrollOffset
        var up = 0f
        var down = 0f
        snapshotFlow { strip.firstVisibleItemIndex.toFloat() * screenHeight / 2 + strip.firstVisibleItemScrollOffset }.collect { at ->
            val moved = at - last
            last = at
            if (moved > 0f) {
                up = 0f
                // Not at the first pixel: a hand that only settles the strip must not send the bars away.
                down += moved
                // Not while it reads by itself: a tap brings them to stop it, and they must stay for that.
                if (reading.stripControls != StripControls.OnClick && controls && !autoNow.value && down >= screenHeight / 6) controls = false
            } else if (moved < 0f) {
                down = 0f
                up -= moved
                if (reading.stripControls == StripControls.OnTheWayUp && up >= screenHeight / 4 && !controls) controls = true
            }
        }
    }
    LaunchedEffect(webtoon, reading.stripControls, reading.stripAtRest) {
        if (!webtoon || !reading.stripAtRest || reading.stripControls == StripControls.OnClick) return@LaunchedEffect
        snapshotFlow { strip.firstVisibleItemIndex to strip.firstVisibleItemScrollOffset }.collectLatest {
            delay(5000)
            controls = true
        }
    }
}

/** A webtoon: its strip, and over the last image the next chapter's offer, or the book's end when nothing follows. */
@Composable
private fun Webtoon(
    api: Api, book: ReaderBook, target: ReaderTarget, reading: ReadingPrefs, width: Int, strip: androidx.compose.foundation.lazy.LazyListState,
    offer: Boolean, onTouch: (Offset) -> Unit, onHandScroll: () -> Unit, lastImageShowsEnd: Boolean,
    onOpen: (Volume) -> Unit, onBackToSeries: () -> Unit, onStay: () -> Unit,
) {
    Strip(
        api, book, target.entry, width, strip,
        // A finger is not a wheel notch: the desktop's six times would leave the strip running away from it.
        Math.pow(1.6, (reading.stripSensitivity - 5) / 5.0).toFloat(), reading.stripFit, onTouch, onHandScroll,
    )
    val next = book.next
    androidx.compose.animation.AnimatedVisibility(
        if (next != null) offer else lastImageShowsEnd, Modifier.fillMaxSize(),
        enter = androidx.compose.animation.fadeIn(androidx.compose.animation.core.tween(260)),
        exit = androidx.compose.animation.fadeOut(androidx.compose.animation.core.tween(260)),
    ) {
        EndCard(api, book, onOpen = onOpen, onBack = onBackToSeries, onStay = onStay, holdMs = if (next != null) OFFER_MS else null)
    }
}

/** The pages, one at a time, turned the way the book turns, with the card of the end after the last. */
@Composable
private fun Pages(
    api: Api, book: ReaderBook, target: ReaderTarget, reading: ReadingPrefs, width: Int, pager: androidx.compose.foundation.pager.PagerState,
    vertical: Boolean, rtl: Boolean, zoomed: Boolean, onTouch: (Offset) -> Unit, onZoomed: (Boolean) -> Unit,
    onOpen: (ReaderTarget) -> Unit, onBackToSeries: () -> Unit, onStay: () -> Unit,
) {
    val count = book.pages.size
    val modifier = Modifier.fillMaxSize()
    val itemOf: @Composable (Int) -> Unit = { index ->
        if (index >= count) Box(Modifier.fillMaxSize()) {
            if (count > 0) PageView(api, target.entry, book.pages[count - 1], width, reading.fit, {}, onZoomed = {})
            EndCard(api, book, onOpen = { next -> onOpen(ReaderTarget(target.series, next.id)) }, onBack = onBackToSeries, onStay = onStay)
        }
        else PageView(api, target.entry, book.pages[index], width, reading.fit, onTouch, onZoomed = onZoomed)
    }
    if (vertical) VerticalPager(pager, modifier, userScrollEnabled = !zoomed, key = { it }) { itemOf(it) }
    else androidx.compose.runtime.CompositionLocalProvider(
        androidx.compose.ui.platform.LocalLayoutDirection provides if (rtl) androidx.compose.ui.unit.LayoutDirection.Rtl else androidx.compose.ui.unit.LayoutDirection.Ltr,
    ) {
        HorizontalPager(pager, modifier, userScrollEnabled = !zoomed, key = { it }) { index ->
            // The page itself is drawn the way round it was made, whichever way the book turns.
            androidx.compose.runtime.CompositionLocalProvider(androidx.compose.ui.platform.LocalLayoutDirection provides androidx.compose.ui.unit.LayoutDirection.Ltr) { itemOf(index) }
        }
    }
}

/** The bars: the book's name above, the card below, and nothing over the page when it is not asked. */
@Composable
private fun BoxScope.Bars(
    book: ReaderBook, controls: Boolean, auto: Boolean, starts: List<Int>, page: Int, rtl: Boolean,
    onClose: () -> Unit, onSheet: (Sheet) -> Unit, onAuto: () -> Unit, onOpen: (Volume) -> Unit, goto: (Int) -> Unit,
) {
    androidx.compose.animation.AnimatedVisibility(
        controls, Modifier.align(Alignment.TopCenter),
        enter = androidx.compose.animation.fadeIn(androidx.compose.animation.core.tween(220)) + androidx.compose.animation.slideInVertically(androidx.compose.animation.core.tween(260)) { -it / 3 },
        exit = androidx.compose.animation.fadeOut(androidx.compose.animation.core.tween(450)) + androidx.compose.animation.slideOutVertically(androidx.compose.animation.core.tween(450)) { -it / 3 },
    ) { TopBar(book, onClose, onVolume = { onSheet(Sheet.Volume) }, onSettings = { onSheet(Sheet.Settings) }) }
    androidx.compose.animation.AnimatedVisibility(
        controls && book.pages.isNotEmpty(), Modifier.align(Alignment.BottomCenter),
        enter = androidx.compose.animation.fadeIn(androidx.compose.animation.core.tween(220)) + androidx.compose.animation.slideInVertically(androidx.compose.animation.core.tween(260)) { it / 3 },
        exit = androidx.compose.animation.fadeOut(androidx.compose.animation.core.tween(450)) + androidx.compose.animation.slideOutVertically(androidx.compose.animation.core.tween(450)) { it / 3 },
    ) {
        if (book.webtoon) StripDock(book, auto, onAuto = onAuto, onOpen = onOpen)
        else Dock(book, starts, page, rtl, goto)
    }
}

@Composable
private fun TopBar(book: ReaderBook, onClose: () -> Unit, onVolume: () -> Unit, onSettings: () -> Unit) {
    val label = Words.entryLabel(book.entry.chapter, book.entry.shown, book.entry.title)
    Row(
        Modifier.fillMaxWidth().background(Color.Black.copy(alpha = 0.72f)).statusBarsPadding().height(56.dp).padding(horizontal = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(48.dp).clickable(onClick = onClose), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_arrow_back, Color.White) }
        Column(Modifier.weight(1f).padding(horizontal = 8.dp)) {
            Text(book.info.name, style = Leaf.type.label15, color = Color.White, maxLines = 1, overflow = TextOverflow.Ellipsis)
            Text(
                listOfNotNull(label.takeIf { it.isNotEmpty() }, book.entry.title?.takeIf { it != label }).joinToString(" · "),
                style = Leaf.type.body12, color = Color.White.copy(alpha = 0.6f), maxLines = 1, overflow = TextOverflow.Ellipsis,
            )
        }
        Box(Modifier.size(48.dp).clickable(onClick = onVolume), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_menu_book, Color.White) }
        Box(Modifier.size(48.dp).clickable(onClick = onSettings), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_tune, Color.White) }
    }
}

/**
 * The floating card at the foot: the scrubber, cut by the chapters, the page over the count, and the four
 * jumps placed the way the book turns — « beginning » is on the side the book begins on.
 */
@Composable
private fun Dock(book: ReaderBook, starts: List<Int>, page: Int, rtl: Boolean, goto: (Int) -> Unit) {
    val last = book.last
    var drag by remember { mutableStateOf<Int?>(null) }
    val shown = drag ?: page
    Column(
        Modifier.fillMaxWidth().navigationBarsPadding().padding(12.dp)
            .background(Leaf.colors.surface, RoundedCornerShape(24.dp)).border(1.dp, Leaf.colors.rule, RoundedCornerShape(24.dp))
            .padding(horizontal = 16.dp, vertical = 12.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        if (drag != null) {
            val chapter = ReaderModel.chapterAt(book.chapters, shown)?.label
            Text(
                if (chapter != null) Words.readerScrub(chapter, shown + 1) else Words.pageOf(shown + 1, book.pages.size),
                style = Leaf.type.label13, color = Leaf.colors.ink, modifier = Modifier.align(Alignment.CenterHorizontally),
            )
        }
        Scrubber(shown, last, starts, rtl, onDrag = { drag = it }) { at -> drag = null; goto(at) }
        Text(Words.pageOf(shown + 1, book.pages.size), style = Leaf.type.body12, color = Leaf.colors.inkSoft, modifier = Modifier.align(Alignment.CenterHorizontally))
        // Logical order is beginning, previous chapter, next chapter, end; a book that turns right to left reads it mirrored.
        val actions = listOf(
            Triple(Words.READER_START, if (rtl) R.drawable.ic_keyboard_double_arrow_right else R.drawable.ic_keyboard_double_arrow_left, 0),
            Triple(Words.READER_PREV_CHAPTER, if (rtl) R.drawable.ic_chevron_right else R.drawable.ic_chevron_left, ReaderModel.chapterStep(starts, page, false, last)),
            Triple(Words.READER_NEXT_CHAPTER, if (rtl) R.drawable.ic_chevron_left else R.drawable.ic_chevron_right, ReaderModel.chapterStep(starts, page, true, last)),
            Triple(Words.READER_END, if (rtl) R.drawable.ic_keyboard_double_arrow_left else R.drawable.ic_keyboard_double_arrow_right, last),
        ).let { if (rtl) it.reversed() else it }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            actions.forEach { (label, icon, to) ->
                Column(Modifier.clip(RoundedCornerShape(12.dp)).clickable { goto(to) }.padding(horizontal = 8.dp, vertical = 4.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                    Glyph(icon, Leaf.colors.ink, 22.dp)
                    Text(label, style = Leaf.type.body12, color = Leaf.colors.inkSoft, maxLines = 1)
                }
            }
        }
    }
}

/** The card of a webtoon: the chapter before and after, which one this is among how many, and the reading by itself. */
@Composable
private fun StripDock(book: ReaderBook, auto: Boolean, onAuto: () -> Unit, onOpen: (Volume) -> Unit) {
    val at = book.volumes.indexOfFirst { it.id == book.entry.id }
    val before = book.volumes.getOrNull(at - 1)
    val after = book.volumes.getOrNull(at + 1)
    Row(
        Modifier.fillMaxWidth().navigationBarsPadding().padding(12.dp)
            .background(Leaf.colors.surface, RoundedCornerShape(28.dp)).border(1.dp, Leaf.colors.rule, RoundedCornerShape(28.dp)).padding(horizontal = 8.dp, vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(44.dp).clickable(enabled = before != null) { before?.let(onOpen) }, contentAlignment = Alignment.Center) {
            Glyph(R.drawable.ic_keyboard_double_arrow_left, if (before != null) Leaf.colors.ink else Leaf.colors.inkFaint, 22.dp)
        }
        Column(Modifier.weight(1f).padding(horizontal = 8.dp)) {
            Text(Words.entryLabel(book.entry.chapter, book.entry.shown, null).ifEmpty { book.info.name }, style = Leaf.type.label15, color = Leaf.colors.ink, maxLines = 1)
            Text(Words.readerStripOf(book.volumes.size), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
        }
        Box(Modifier.size(44.dp).clickable(enabled = after != null) { after?.let(onOpen) }, contentAlignment = Alignment.Center) {
            Glyph(R.drawable.ic_keyboard_double_arrow_right, if (after != null) Leaf.colors.ink else Leaf.colors.inkFaint, 22.dp)
        }
        Spacer(Modifier.width(8.dp))
        Box(Modifier.width(1.dp).height(28.dp).background(Leaf.colors.rule))
        Spacer(Modifier.width(8.dp))
        Box(
            Modifier.size(44.dp).clip(CircleShape).background(if (auto) Leaf.colors.accentWash else Color.Transparent)
                .semantics { contentDescription = Words.READER_AUTO_SCROLL }.clickable(onClick = onAuto),
            contentAlignment = Alignment.Center,
        ) { Text("A", style = Leaf.type.label15, color = if (auto) Leaf.colors.accent else Leaf.colors.inkSoft) }
    }
}

@Composable
private fun Scrubber(at: Int, last: Int, starts: List<Int>, rtl: Boolean, onDrag: (Int) -> Unit, onDone: (Int) -> Unit) {
    var widthPx by remember { mutableFloatStateOf(1f) }
    val max = last.coerceAtLeast(1)
    fun indexOf(x: Float): Int {
        val f = (x / widthPx).coerceIn(0f, 1f).let { if (rtl) 1f - it else it }
        return (f * max).roundToInt().coerceIn(0, last.coerceAtLeast(0))
    }
    Box(
        Modifier.fillMaxWidth().height(32.dp).onSizeChanged { widthPx = it.width.toFloat().coerceAtLeast(1f) }
            .pointerInput(rtl, last) { detectTapGestures { onDone(indexOf(it.x)) } }
            .pointerInput(rtl, last) {
                var latest = at
                detectHorizontalDragGestures(
                    onDragStart = { latest = indexOf(it.x); onDrag(latest) },
                    onDragEnd = { onDone(latest) },
                    onDragCancel = { onDone(latest) },
                ) { change, _ -> change.consume(); latest = indexOf(change.position.x); onDrag(latest) }
            },
        contentAlignment = Alignment.CenterStart,
    ) {
        val share = (at.toFloat() / max).coerceIn(0f, 1f)
        val edge = if (rtl) Alignment.CenterEnd else Alignment.CenterStart
        val inner = if (rtl) Alignment.CenterStart else Alignment.CenterEnd
        Box(Modifier.fillMaxWidth().height(4.dp).clip(RoundedCornerShape(2.dp)).background(Leaf.colors.rule))
        Box(Modifier.fillMaxWidth(share).height(4.dp).align(edge).clip(RoundedCornerShape(2.dp)).background(Leaf.colors.accent))
        // The chapters cut the line: a mark where each begins.
        starts.filter { it in 1..last }.forEach { s ->
            Box(Modifier.fillMaxWidth(s.toFloat() / max).fillMaxHeight().align(edge), contentAlignment = inner) {
                Box(Modifier.width(2.dp).height(10.dp).background(Leaf.colors.inkFaint))
            }
        }
        Box(Modifier.fillMaxWidth(share).fillMaxHeight().align(edge), contentAlignment = inner) {
            Box(Modifier.size(18.dp).background(Leaf.colors.accent, CircleShape))
        }
    }
}

/** One page: asked for at the screen's width, fitted as the reader chose, pinched and double-tapped to zoom. */
@Composable
internal fun PageView(api: Api, entry: String, info: PageInfo, width: Int, fit: PageFit, onTouch: (Offset) -> Unit, onZoomed: (Boolean) -> Unit) {
    var tries by remember(entry, info.number) { mutableIntStateOf(0) }
    val image by produceState<Result?>(PageImages.peek(entry, info.number, width)?.let { Result.Done(it) }, entry, info.number, tries) {
        if (value is Result.Done) return@produceState
        value = null
        value = withContext(Dispatchers.IO) { PageImages.load(api, entry, info.number, width) }?.let { Result.Done(it) } ?: Result.Failed
    }
    var scale by remember { mutableFloatStateOf(1f) }
    var offset by remember { mutableStateOf(Offset.Zero) }
    var box by remember { mutableStateOf(androidx.compose.ui.unit.IntSize.Zero) }
    // Read at each touch: the gesture below is begun once, and a way of reading changed in the settings meanwhile —
    // the edges that turn the page back and forth — was still the one it had been begun with (7 December 2026).
    val touched by rememberUpdatedState(onTouch)
    val zoomedTo by rememberUpdatedState(onZoomed)
    fun clamp(o: Offset, s: Float) = Offset(
        o.x.coerceIn(-(box.width * (s - 1) / 2), box.width * (s - 1) / 2),
        o.y.coerceIn(-(box.height * (s - 1) / 2), box.height * (s - 1) / 2),
    )
    Box(
        Modifier.fillMaxSize().onSizeChanged { box = it }
            .pointerInput(Unit) {
                detectTapGestures(
                    onTap = { touched(Offset(it.x / size.width, it.y / size.height)) },
                    onDoubleTap = {
                        if (scale > 1.01f) { scale = 1f; offset = Offset.Zero } else { scale = 2.5f; offset = clamp(Offset((size.width / 2 - it.x) * 1.5f, (size.height / 2 - it.y) * 1.5f), 2.5f) }
                        zoomedTo(scale > 1.01f)
                    },
                )
            }
            // Two fingers pinch, one finger pans only once zoomed: otherwise it belongs to the pager.
            .pointerInput(Unit) {
                awaitEachGesture {
                    awaitFirstDown(requireUnconsumed = false)
                    do {
                        val event = awaitPointerEvent()
                        if (event.changes.count { it.pressed } >= 2 || scale > 1.01f) {
                            val zoom = event.calculateZoom()
                            val pan = event.calculatePan()
                            if (zoom != 1f || pan != Offset.Zero) {
                                scale = (scale * zoom).coerceIn(1f, 5f)
                                offset = clamp(offset + pan, scale)
                                zoomedTo(scale > 1.01f)
                                event.changes.forEach { if (it.positionChanged()) it.consume() }
                            }
                        }
                    } while (event.changes.any { it.pressed })
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        when (val r = image) {
            is Result.Done -> {
                val bitmap = r.bitmap.asImageBitmap()
                val shape = Modifier.graphicsLayer { scaleX = scale; scaleY = scale; translationX = offset.x; translationY = offset.y }
                when (fit) {
                    PageFit.Height -> Image(bitmap, null, shape.fillMaxSize(), contentScale = ContentScale.Fit)
                    PageFit.Width -> Box(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) { Image(bitmap, null, shape.fillMaxWidth(), contentScale = ContentScale.FillWidth) }
                    PageFit.Original -> Box(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).horizontalScroll(rememberScrollState())) {
                        with(LocalDensity.current) { Image(bitmap, null, shape.size(r.bitmap.width.toDp(), r.bitmap.height.toDp()), contentScale = ContentScale.None) }
                    }
                }
            }
            Result.Failed -> Column(Modifier.padding(24.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Glyph(R.drawable.ic_cloud_off, Color.White, 36.dp)
                Text(Words.READER_PAGE_FAILED, style = Leaf.type.title20, color = Color.White, textAlign = TextAlign.Center)
                Text(Words.readerPageFailedHelp(info.number.coerceAtLeast(1)), style = Leaf.type.body13, color = Color.White.copy(alpha = 0.7f), textAlign = TextAlign.Center)
                Box(Modifier.width(200.dp)) { LeafButton(Words.RETRY, enabled = true, icon = R.drawable.ic_refresh) { tries++ } }
            }
            null -> Box(Modifier.fillMaxSize().padding(16.dp).clip(RoundedCornerShape(8.dp)).background(Color.White.copy(alpha = 0.08f)))
        }
    }
}

private sealed interface Result {
    data class Done(val bitmap: android.graphics.Bitmap) : Result
    data object Failed : Result
}

/**
 * A webtoon: its images one under the other at the width of the screen, with the card of the end after the last.
 * A drag moves it by [gain] times the finger's distance (the sensitivity the reader chose); two fingers zoom,
 * a double touch zooms in and out, and once zoomed one finger also moves it sideways.
 */
@Composable
private fun Strip(
    api: Api, book: ReaderBook, entry: String, width: Int, state: androidx.compose.foundation.lazy.LazyListState, gain: Float, fit: PageFit,
    onTouch: (Offset) -> Unit, onHandScroll: () -> Unit,
) {
    val zoom = remember { StripZoom() }
    val touched by rememberUpdatedState(onTouch)
    PrefetchAhead(api, book, entry, width, state, zoom)
    val connection = rememberGainConnection(gain, state, onHandScroll)
    Box(
        Modifier.fillMaxSize().onSizeChanged { zoom.box = it }
            // Looked at first, before the list: two fingers belong to the zoom, and so does the sideways pull of a zoomed strip.
            .pointerInput(Unit) {
                awaitEachGesture {
                    awaitFirstDown(requireUnconsumed = false, pass = androidx.compose.ui.input.pointer.PointerEventPass.Initial)
                    do {
                        val event = awaitPointerEvent(androidx.compose.ui.input.pointer.PointerEventPass.Initial)
                        zoom.follow(event)
                    } while (event.changes.any { it.pressed })
                }
            }
            .pointerInput(Unit) {
                detectTapGestures(
                    onTap = { touched(Offset(it.x / size.width, it.y / size.height)) },
                    onDoubleTap = { zoom.toggle() },
                )
            }
            .nestedScroll(connection),
    ) {
        LazyColumn(
            Modifier.fillMaxSize().graphicsLayer { scaleX = zoom.scale; scaleY = zoom.scale; translationX = zoom.shift },
            state,
        ) {
            items(book.pages.size, key = { it }) { at -> StripImage(api, entry, book.pages[at], width, fit) }
        }
    }
}

/** How far a strip is zoomed and pulled sideways, and the size of the box it is zoomed in. */
private class StripZoom {
    var scale by mutableFloatStateOf(1f)
    var shift by mutableFloatStateOf(0f)
    var box by mutableStateOf(androidx.compose.ui.unit.IntSize.Zero)

    private fun room() = box.width * (scale - 1) / 2

    /** One event of the gesture: two fingers zoom and pull, one finger pulls only once zoomed. */
    fun follow(event: androidx.compose.ui.input.pointer.PointerEvent) {
        if (event.changes.count { it.pressed } >= 2) {
            scale = (scale * event.calculateZoom()).coerceIn(1f, 4f)
            shift = (shift + event.calculatePan().x).coerceIn(-room(), room())
            event.changes.forEach { if (it.positionChanged()) it.consume() }
        } else if (scale > 1.01f) {
            shift = (shift + event.calculatePan().x).coerceIn(-room(), room())
        }
    }

    fun toggle() {
        if (scale > 1.01f) { scale = 1f; shift = 0f } else scale = 2.5f
    }
}

/**
 * Three screens ahead and one behind, as the desktop's `cacheBuffer`, and the next chapter's first pages and cover once
 * the foot is near: the images come before the eye does, and the next chapter opens on pages that are there.
 */
@Composable
private fun PrefetchAhead(api: Api, book: ReaderBook, entry: String, width: Int, state: androidx.compose.foundation.lazy.LazyListState, zoom: StripZoom) {
    val screen = zoom.box.height.toFloat()
    LaunchedEffect(state, zoom.box.height, entry) {
        snapshotFlow { state.firstVisibleItemIndex }.collect { first ->
            withContext(Dispatchers.IO) {
                var covered = 0f
                var at = (first - 1).coerceAtLeast(0)
                while (at < book.pages.size && covered < screen * 4) {
                    val p = book.pages[at]
                    PageImages.load(api, entry, p.number, width)
                    covered += if (p.width != null && p.height != null && p.width > 0) zoom.box.width.toFloat() * p.height / p.width else screen
                    at++
                }
                val next = book.next
                if (next != null && first >= book.pages.size - 3) {
                    for (n in 0 until 3) PageImages.load(api, next.id, n, width)
                    Covers.load(api, Covers.ofEntry(next.id))
                }
            }
        }
    }
}

/** The drag is moved by the gain the reader chose, and what it lets go of goes on at the same pace. */
@Composable
private fun rememberGainConnection(gain: Float, state: androidx.compose.foundation.lazy.LazyListState, onHandScroll: () -> Unit): androidx.compose.ui.input.nestedscroll.NestedScrollConnection {
    val density = LocalDensity.current
    return remember(gain) {
        object : androidx.compose.ui.input.nestedscroll.NestedScrollConnection {
            override fun onPreScroll(available: Offset, source: androidx.compose.ui.input.nestedscroll.NestedScrollSource): Offset {
                if (source == androidx.compose.ui.input.nestedscroll.NestedScrollSource.UserInput) {
                    onHandScroll()
                    if (gain != 1f) state.dispatchRawDelta(-available.y * (gain - 1f))
                }
                return Offset.Zero
            }
            override suspend fun onPreFling(available: androidx.compose.ui.unit.Velocity): androidx.compose.ui.unit.Velocity {
                if (gain == 1f) return androidx.compose.ui.unit.Velocity.Zero
                var last = 0f
                androidx.compose.animation.core.AnimationState(0f, -available.y * gain).animateDecay(androidx.compose.animation.splineBasedDecay(density)) {
                    state.dispatchRawDelta(value - last)
                    last = value
                }
                return available
            }
        }
    }
}

/** One image of a strip: as tall as its own ratio says, or at the files' own size. */
@Composable
private fun StripImage(api: Api, entry: String, p: PageInfo, width: Int, fit: PageFit) {
    val ratio = if (p.width != null && p.height != null && p.height > 0) p.width.toFloat() / p.height else 0.7f
    val image by produceState<Result?>(PageImages.peek(entry, p.number, width)?.let { Result.Done(it) }, entry, p.number) {
        if (value is Result.Done) return@produceState
        value = withContext(Dispatchers.IO) { PageImages.load(api, entry, p.number, width) }?.let { Result.Done(it) } ?: Result.Failed
    }
    // Height and width are the same for a strip, which is as tall as it is long; the files' own size is another.
    val own = fit == PageFit.Original && image is Result.Done
    Box(if (own) Modifier.fillMaxWidth() else Modifier.fillMaxWidth().aspectRatio(ratio), contentAlignment = Alignment.TopCenter) {
        when (val r = image) {
            is Result.Done -> if (own) with(LocalDensity.current) {
                Image(r.bitmap.asImageBitmap(), null, Modifier.size(r.bitmap.width.toDp(), r.bitmap.height.toDp()), contentScale = ContentScale.None)
            } else Image(r.bitmap.asImageBitmap(), null, Modifier.fillMaxSize(), contentScale = ContentScale.FillWidth)
            Result.Failed -> Text(Words.READER_PAGE_FAILED, style = Leaf.type.body13, color = Color.White.copy(alpha = 0.7f))
            null -> Box(Modifier.fillMaxSize().background(Color.White.copy(alpha = 0.06f)))
        }
    }
}

/**
 * What is shown once the last page is passed, as the mockup's dialog: that the volume is done, the next one
 * under a header tinted by its name, the button to read it, and the ways out. The last volume says so and
 * has only the way back.
 */
@Composable
private fun EndCard(api: Api, book: ReaderBook, onOpen: (Volume) -> Unit, onBack: () -> Unit, onStay: () -> Unit, holdMs: Int? = null) {
    val next = book.next
    val dark = Leaf.colors.dark
    val shape = RoundedCornerShape(24.dp)
    val tint = remember(book.info.name, dark) { Profiles.tint(tintName(book.info.name), dark) }
    Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.6f)).padding(24.dp), contentAlignment = Alignment.Center) {
        Column(Modifier.fillMaxWidth().clip(shape).background(Leaf.colors.surface).border(1.dp, Leaf.colors.rule, shape)) {
            Box(Modifier.fillMaxWidth().height(180.dp).background(Brush.verticalGradient(listOf(tint, Leaf.colors.surface)))) {
                // The next volume's own picture behind, taken at the card's width so that only the top of it shows, and tinted over.
                val picture by produceState<android.graphics.Bitmap?>(next?.let { Covers.peek(Covers.ofEntry(it.id)) }, next?.id) {
                    if (next != null && value == null) value = withContext(Dispatchers.IO) { Covers.load(api, Covers.ofEntry(next.id)) }
                }
                picture?.let {
                    Image(it.asImageBitmap(), null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop, alignment = Alignment.TopCenter)
                    Box(Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(tint.copy(alpha = 0.35f), tint.copy(alpha = 0.45f), Leaf.colors.surface))))
                    // Dark where the words stand — the pill at the top, the name at the foot — so that they read on a pale picture as on a dark one.
                    Box(
                        Modifier.fillMaxSize().background(
                            Brush.verticalGradient(0f to Color.Black.copy(alpha = 0.62f), 0.35f to Color.Black.copy(alpha = 0.12f), 0.5f to Color.Black.copy(alpha = 0.3f), 1f to Color.Black.copy(alpha = 0.88f)),
                        ),
                    )
                }
                Text(
                    (next?.title ?: book.info.name).trim().take(1).uppercase(), style = Leaf.type.title44, color = Color.White.copy(alpha = 0.18f),
                    modifier = Modifier.align(Alignment.CenterEnd).padding(end = 32.dp),
                )
                Row(
                    Modifier.align(Alignment.TopStart).padding(16.dp).background(Color.Black.copy(alpha = 0.7f), RoundedCornerShape(14.dp)).padding(horizontal = 12.dp, vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp),
                ) {
                    Glyph(R.drawable.ic_check_circle, Leaf.colors.accent, 16.dp)
                    Text(Words.readerDone(book.entry.chapter, book.entry.shown), style = Leaf.type.label13, color = Leaf.colors.accent)
                }
                Box(
                    Modifier.align(Alignment.TopEnd).padding(12.dp).size(32.dp).background(Color.Black.copy(alpha = 0.4f), CircleShape).clickable(onClick = onStay),
                    contentAlignment = Alignment.Center,
                ) { Glyph(R.drawable.ic_close, Color.White, 18.dp) }
                Column(Modifier.align(Alignment.BottomStart).padding(horizontal = 20.dp, vertical = 12.dp)) {
                    Text(
                        if (next != null) Words.readerNextLabel(next.chapter) else if (book.entry.chapter) Words.READER_LAST_CHAPTER else Words.READER_LAST_VOLUME,
                        style = Leaf.type.body12, color = Color.White.copy(alpha = 0.92f),
                    )
                    Text(next?.title ?: Words.entryLabel(next?.chapter == true, next?.shown, null).ifEmpty { book.info.name }, style = Leaf.type.title30, color = Leaf.colors.ink, maxLines = 2, overflow = TextOverflow.Ellipsis)
                }
            }
            // The card goes by itself when it was not asked for: the line says how long is left, and nothing else moves.
            if (holdMs != null) {
                val line = remember { androidx.compose.animation.core.Animatable(1f) }
                LaunchedEffect(Unit) { line.animateTo(0f, androidx.compose.animation.core.tween(holdMs, easing = androidx.compose.animation.core.LinearEasing)) }
                Box(Modifier.fillMaxWidth().height(3.dp).background(Leaf.colors.rule)) {
                    Box(Modifier.fillMaxWidth(line.value).fillMaxHeight().background(Leaf.colors.accent))
                }
            }
            Column(Modifier.padding(start = 20.dp, end = 20.dp, top = 16.dp, bottom = 6.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                if (next != null) {
                    LeafButton(Words.readerReadNext(next.chapter, next.shown), enabled = true, icon = R.drawable.ic_play_arrow) { onOpen(next) }
                    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceEvenly) {
                        Text(Words.READER_BACK_SERIES, style = Leaf.type.label14, color = Leaf.colors.inkSoft, textAlign = TextAlign.Center, maxLines = 1, modifier = Modifier.weight(1f).clip(RoundedCornerShape(12.dp)).clickable(onClick = onBack).padding(10.dp))
                        Text(Words.READER_STAY, style = Leaf.type.label14, color = Leaf.colors.inkSoft, textAlign = TextAlign.Center, maxLines = 1, modifier = Modifier.weight(1f).clip(RoundedCornerShape(12.dp)).clickable(onClick = onStay).padding(10.dp))
                    }
                } else {
                    LeafButton(Words.READER_BACK_SERIES, enabled = true, onClick = onBack)
                }
            }
        }
    }
}

/** « Réglages du lecteur »: what is told to the server for this series, then what stays on this device. */
@Composable
private fun SettingsSheet(api: Api, book: ReaderBook, reading: ReadingPrefs, direction: ReadingDirection, onDirection: (ReadingDirection) -> Unit, onClose: () -> Unit) {
    val scope = rememberCoroutineScope()
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(Words.READER_SETTINGS, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
        Box(Modifier.size(44.dp).clickable(onClick = onClose), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_close, Leaf.colors.inkSoft, 22.dp) }
    }
    Text(Words.READER_SETTINGS_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkFaint)
    // A webtoon has no sense of reading: it scrolls, and there is nothing for the series to choose.
    if (!book.webtoon) {
        Text(Words.READER_FOR_SERIES, style = Leaf.type.label13, color = Leaf.colors.inkFaint)
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            ReadingDirection.entries.forEach { value ->
                Chip(Words.directionWord(value.server), direction == value) {
                    onDirection(value)
                    scope.launch {
                        val reply = withContext(Dispatchers.IO) { api.call("PUT", "/series/${book.info.id}/reading-direction", JSONObject().put("readingDirection", value.server)) }
                        if (reply.landed) Changes.touched(book.info.id)
                    }
                }
            }
        }
        Text(Words.readerDirectionNote(Words.directionWord(book.info.direction)), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
        Spacer(Modifier.height(4.dp))
    }
    Text(Words.READER_ON_DEVICE, style = Leaf.type.label13, color = Leaf.colors.inkFaint)
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        PageFit.entries.forEach { f -> Chip(fitWord(f), (if (book.webtoon) reading.stripFit else reading.fit) == f) { if (book.webtoon) reading.chooseStrip(f) else reading.choose(f) } }
    }
    Text(Words.READER_FIT_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
    if (book.webtoon) {
        // A strip is drawn at its files' own width: it has no fit to choose, but how it moves and when the bars go.
        Text(Words.READER_SCROLLING, style = Leaf.type.label13, color = Leaf.colors.inkFaint)
        Text(Words.READER_SENSITIVITY, style = Leaf.type.body13, color = Leaf.colors.ink)
        StepSlider(reading.stripSensitivity, Words.READER_SENSITIVITY, Words.READER_SENS_GENTLE to Words.READER_SENS_LIVELY) { reading.sensitivity(it) }
        Text(Words.READER_AUTO_SCROLL, style = Leaf.type.body13, color = Leaf.colors.ink)
        StepSlider(reading.stripAutoSpeed, Words.READER_AUTO_SCROLL, Words.READER_SPEED_SLOW to Words.READER_SPEED_FAST) { reading.autoSpeed(it) }
        Spacer(Modifier.height(4.dp))
        Text(Words.READER_CONTROLS, style = Leaf.type.label13, color = Leaf.colors.inkFaint)
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Chip(Words.READER_CTL_DISCREET, reading.stripControls == StripControls.Discreet) { reading.choose(StripControls.Discreet) }
            Chip(Words.READER_CTL_UP, reading.stripControls == StripControls.OnTheWayUp) { reading.choose(StripControls.OnTheWayUp) }
            Chip(Words.READER_CTL_CLICK, reading.stripControls == StripControls.OnClick) { reading.choose(StripControls.OnClick) }
        }
        Text(
            when (reading.stripControls) {
                StripControls.Discreet -> Words.READER_CTL_DISCREET_HINT
                StripControls.OnTheWayUp -> Words.READER_CTL_UP_HINT
                StripControls.OnClick -> Words.READER_CTL_CLICK_HINT
            },
            style = Leaf.type.body12, color = Leaf.colors.inkSoft,
        )
        if (reading.stripControls != StripControls.OnClick) Row(
            Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            Text(Words.READER_AT_REST, style = Leaf.type.body13, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
            LeafSwitch(reading.stripAtRest) { reading.atRest(it) }
        }
    }
}
