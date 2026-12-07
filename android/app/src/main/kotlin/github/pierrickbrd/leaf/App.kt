package github.pierrickbrd.leaf

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.slideOutVertically
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.lifecycle.repeatOnLifecycle
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.async
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** What the home shell keeps while another stage is shown: the tab, and what each tab was showing. */
internal class Shell {
    var tab by mutableStateOf(Tab.Home)
    var part by mutableStateOf(Part.General)
    var home by mutableStateOf<github.pierrickbrd.leaf.Home>(github.pierrickbrd.leaf.Home.Loading)
    val shelf = ShelfState()
    val search = SearchState()
    /** The series pages open over the tabs, the last one on top; back pops one. */
    val series = mutableStateListOf<String>()
    /** The reader, drawn over everything while a volume is open. */
    var reader by mutableStateOf<ReaderTarget?>(null)
}

internal sealed interface Stage {
    data object Link : Stage
    data object Starting : Stage
    data class Asking(val seating: Seating) : Stage
    data class Home(val seating: Seating) : Stage
    /** [fromSettings]: where it was asked from, and so where leaving it goes back to. */
    data class Adding(val seating: Seating, val fromSettings: Boolean = false) : Stage
    data class Unreachable(val said: String) : Stage
}

/**
 * Where the application is: to be linked, finding out who reads, asking it, or at home. A device
 * already linked starts at « finding out », since the server decides whether to ask who reads
 * (a device that keeps its profile is not asked) and a screen cannot guess it.
 */
/**
 * What the application is showing, kept by the activity's view-model: a change of language remakes the
 * activity, and the person who changed it from the settings is still on the same page of them, with the
 * same library open, afterwards. Nothing here is kept once the activity is left for good.
 */
internal class AppHold : androidx.lifecycle.ViewModel() {
    var api: Api? = null
    var stage by mutableStateOf<Stage?>(null)
    var shell by mutableStateOf(Shell())
    var personal by mutableStateOf<Library?>(null)
}

/**
 * What the activity needs to know when it is destroyed for good: the personal library is locked on the
 * server then, not left open for the thirty minutes the server would wait. Set by [App], read by
 * `MainActivity.onDestroy`.
 */
object Session {
    @Volatile var api: Api? = null
    @Volatile var inPersonal = false

    /** Locks the personal library on the server, on its own thread, and says so when it was asked for. */
    fun lockIfOpen(): Boolean {
        val api = api?.takeIf { inPersonal } ?: return false
        inPersonal = false
        Thread { Libraries.lock(api) }.start()
        return true
    }
}

@Composable
fun App(bond: Bond, opened: String, deviceName: String, theme: ThemeChoice, onPersonal: (String?) -> Unit, onTheme: (ThemeChoice) -> Unit) {
    val hold = androidx.lifecycle.ViewModelProvider(androidx.activity.compose.LocalActivity.current as androidx.activity.ComponentActivity)[AppHold::class.java]
    val api = remember { (hold.api ?: Api(bond).also { hold.api = it }).also { Session.api = it } }
    var stage by remember {
        object { var value: Stage
            get() = hold.stage ?: (if (bond.linked) Stage.Starting else Stage.Link).also { hold.stage = it }
            set(v) { hold.stage = v } }::value
    }
    // The theme takes the colour of the personal library being read: told again when the activity is remade.
    LaunchedEffect(Unit) { onPersonal(hold.personal?.color) }
    // Held here, above the stages: « Qui lit ? » takes the whole screen in the stage's place, and a
    // tab kept in the shell was lost with it — the profile always sent back to the home.
    var shell by hold::shell
    // The personal library being read, if one is: it replaces the common one everywhere, so what
    // the places had loaded is dropped with it, and what its covers showed is not kept once it is left.
    var personal by hold::personal
    fun switchTo(library: Library?) {
        api.library = library?.id
        Session.inPersonal = library != null
        personal = library
        Covers.forget()
        SeriesCache.forget()
        // Back on the same page of the same tab: the settings that locked it are still the ones in front of the person.
        val tab = shell.tab
        val part = shell.part
        shell = Shell().also { it.tab = tab; it.part = part }
        onPersonal(library?.color)
    }

    // A server that says it does not know this key — the device was removed from another — ends the bond here too:
    // the person is told on the page where a link is made, and not left in front of lists that stay empty.
    var unlinked by remember { mutableStateOf<String?>(null) }
    val main = remember { android.os.Handler(android.os.Looper.getMainLooper()) }
    DisposableEffect(api) {
        api.keyUnknown = {
            main.post {
                if (bond.linked) {
                    bond.forget()
                    unlinked = Words.DEVICE_UNLINKED
                    stage = Stage.Link
                }
            }
        }
        onDispose { api.keyUnknown = null }
    }

    LaunchedEffect(stage) {
        if (stage != Stage.Starting) return@LaunchedEffect
        val started = System.nanoTime()
        val (seating, reply) = withContext(Dispatchers.IO) { Profiles.list(api) }
        // Long enough to be seen as a step and not a flash, as after the link.
        val spent = (System.nanoTime() - started) / 1_000_000
        if (spent < 700) delay(700 - spent)
        stage = when {
            seating == null -> Stage.Unreachable(
                when (reply) {
                    is Reply.WrongCertificate -> Words.CERTIFICATE_MISMATCH
                    is Reply.OtherApi -> Words.otherApi(reply.theirs)
                    else -> Words.SERVER_UNREACHABLE
                },
            )
            seating.asksWhoReads -> Stage.Asking(seating)
            else -> Stage.Home(seating)
        }
    }

    Box(Modifier.fillMaxSize().background(Leaf.colors.paper)) {
        AnimatedContent(
            stage,
            transitionSpec = {
                val slide = tween<IntOffset>(340, easing = FastOutSlowInEasing)
                (fadeIn(tween(300, delayMillis = 60)) + slideInHorizontally(slide) { it / 7 }) togetherWith
                    (fadeOut(tween(180)) + slideOutHorizontally(slide) { -it / 9 })
            },
            contentKey = { it::class },
            label = "stage",
        ) { shown ->
            when (shown) {
                Stage.Link -> LinkScreen(deviceName, opened, unlinked) { link, name, key ->
                    unlinked = null
                    bond.keep(link, name, key)
                    stage = Stage.Starting
                }
                Stage.Starting -> Starting()
                is Stage.Asking -> WhoReads(
                    api, shown.seating,
                    onSeated = { stage = Stage.Home(it) },
                    onAdd = { stage = Stage.Adding(shown.seating) },
                    onClose = { stage = Stage.Home(shown.seating) },
                )
                is Stage.Adding -> NewProfile(
                    api, shown.seating,
                    onMade = { stage = if (shown.fromSettings) Stage.Home(it) else Stage.Asking(it) },
                    onBack = { stage = if (shown.fromSettings) Stage.Home(shown.seating) else Stage.Asking(shown.seating) },
                )
                is Stage.Home -> Home(
                    bond, api, shown.seating, shell, theme, onTheme, personal, { switchTo(it) }, { switchTo(null) },
                    onWho = { stage = Stage.Asking(shown.seating) },
                    onAdd = { stage = Stage.Adding(shown.seating, fromSettings = true) },
                    onSeating = { stage = Stage.Home(it) },
                    onUnlinked = { stage = Stage.Link },
                    onRecolour = { color -> personal = personal?.copy(color = color); onPersonal(color) },
                )
                is Stage.Unreachable -> Unreachable(shown.said, { stage = Stage.Starting }) {
                    bond.forget()
                    stage = Stage.Link
                }
            }
        }
    }
}

@Composable
private fun Starting() {
    val breathing = rememberInfiniteTransition(label = "starting")
    val pulse by breathing.animateFloat(
        0.45f, 1f, infiniteRepeatable(tween(900, easing = FastOutSlowInEasing), RepeatMode.Reverse), label = "pulse",
    )
    Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
        Image(
            painterResource(if (Leaf.colors.dark) R.drawable.leaf_mark_dark else R.drawable.leaf_mark_light),
            null, Modifier.size(72.dp).alpha(pulse),
        )
    }
}

@Composable
private fun Unreachable(said: String, retry: () -> Unit, another: () -> Unit) {
    Column(
        Modifier.fillMaxSize().systemBarsPadding().padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp, Alignment.CenterVertically),
    ) {
        Glyph(R.drawable.ic_cloud_off, Leaf.colors.accent, 34.dp)
        Text(said, style = Leaf.type.title20, color = Leaf.colors.ink)
        LeafButton(Words.RETRY, enabled = true, onClick = retry)
        LeafButton(Words.LINK_ANOTHER_LIBRARY, enabled = true, filled = false, onClick = another)
    }
}

/** The bottom bar and the place it stands on; the places not built yet say so. */
@Composable
private fun Home(bond: Bond, api: Api, seating: Seating, shell: Shell, theme: ThemeChoice, onTheme: (ThemeChoice) -> Unit, active: Library?, onEnter: (Library) -> Unit, onLeave: () -> Unit, onWho: () -> Unit, onAdd: () -> Unit, onSeating: (Seating) -> Unit, onUnlinked: () -> Unit, onRecolour: (String) -> Unit) {
    val context = androidx.compose.ui.platform.LocalContext.current
    val reading = remember { ReadingPrefs(context) }
    // Its own, and only if the server says this profile may have one.
    var mine by remember { mutableStateOf<Library?>(null) }
    var sheet by remember { mutableStateOf(false) }
    // The series whose menu is open from a cover held down; kept while the sheet slides away.
    var menuSeries by remember { mutableStateOf<String?>(null) }
    var shownMenuSeries by remember { mutableStateOf("") }
    var infoSeries by remember { mutableStateOf<String?>(null) }
    var shownInfoSeries by remember { mutableStateOf("") }
    infoSeries?.let { shownInfoSeries = it }
    menuSeries?.let { shownMenuSeries = it }
    var shownMine by remember { mutableStateOf<Library?>(null) }
    var pending by remember { mutableStateOf<String?>(null) }
    val fingerprint = remember { Fingerprint(context) }
    val watch = remember { HomeWatch() }
    WatchTheHome(api, shell, watch)
    // Asked again when the settings say that something changed on the server: its colour, its state.
    LaunchedEffect(seating.current?.id, active?.id, watch.mineRound) { mine = withContext(Dispatchers.IO) { Libraries.personal(api) } }
    WatchTheLibraries(api, active, watch, onLeave)
    AskWhatMoved(api, shell, seating, active, watch, HomeActions(onWho, onSeating, onLeave))
    KeepTheReleases(api)
    KeepTheReading(api, seating, reading)
    // The book is shut: what it hid is drawn.
    LaunchedEffect(shell.reader == null) {
        if (shell.reader == null && watch.behindTheBook) { watch.behindTheBook = false; Changes.readingMoved() }
    }
    // Another profile reads from here on: the library of the one that left is closed by the server.
    LaunchedEffect(seating.current?.id) { if (active != null && active.id != "personal:${seating.current?.id}") onLeave() }
    val openSeries = rememberOpenSeries(api, seating, shell)
    androidx.compose.runtime.CompositionLocalProvider(
        LocalOpenSeries provides openSeries,
        LocalMenuSeries provides { menuSeries = it },
        LocalOpenReader provides { shell.reader = it },
        LocalPersonal provides mine?.let { m ->
            PersonalButton(active != null) {
                shownMine = m
                pending = null
                // A profile that has the fingerprint set up is asked for it at once, with no sheet in
                // the way: the sheet only comes if the fingerprint does not do it.
                val mineId = m.id.removePrefix("personal:")
                if (active == null && m.state != LibraryState.Absent && m.state != LibraryState.Suspended &&
                    fingerprint.available() && fingerprint.owner == mineId
                ) {
                    fingerprint.open(context, Words.FINGERPRINT_TITLE, Words.CANCEL, failed = { sheet = true }) { saved ->
                        pending = saved
                        sheet = true
                    }
                } else sheet = true
            }
        },
    ) {
    androidx.compose.runtime.key(shell) {
    Box(Modifier.fillMaxSize()) {
        Places(
            bond, api, seating, shell, theme, onTheme, reading, onWho, onAdd, onSeating, onUnlinked,
            PersonalControls(mine, active != null, { shownMine = mine; pending = null; sheet = true }, onLeave, onRecolour) { watch.mineRound++ },
        )
        // Away while a sheet is up: it would otherwise be drawn over the sheet and answer through its veil.
        AnimatedVisibility(
            SheetCover.open == 0, Modifier.align(Alignment.BottomCenter),
            enter = fadeIn(tween(200)) + slideInVertically(tween(240)) { it },
            exit = fadeOut(tween(120)) + slideOutVertically(tween(160)) { it },
        ) { BottomTabs(shell.tab) { shell.tab = it } }
        TheSeriesOpen(api, seating, shell, openSeries)
        TheBookOpen(api, shell, reading)
        SeriesMenu(
            api, shownMenuSeries, menuSeries != null, onClose = { menuSeries = null },
            onInfo = { infoSeries = shownMenuSeries },
        )
        SeriesInfo(api, shownInfoSeries, infoSeries != null, onClose = { infoSeries = null })
        LeafSheet(sheet, onClose = { sheet = false }) {
            shownMine?.let { m ->
                androidx.compose.runtime.key(m.id, m.state) {
                    PersonalSheet(
                        api, m, active != null, seating.profiles,
                        onEnter = { sheet = false; onEnter(it) },
                        onLeave = { sheet = false; onLeave() },
                        onClose = { sheet = false },
                        autoPassword = pending,
                    )
                }
            }
        }
    }
    }
    }
}

/** What the home watches of the server: whether it says by itself when something moves, and what moved while a book was open. */
internal class HomeWatch {
    var live by mutableStateOf(false)
    var behindTheBook by mutableStateOf(false)
    var mineRound by mutableIntStateOf(0)
}

/** What the server's word can send the phone to: the question of who reads, another seating, the common library. */
internal class HomeActions(val onWho: () -> Unit, val onSeating: (Seating) -> Unit, val onLeave: () -> Unit)

/**
 * The home is kept fresh from here, and not from its own screen: it is left for another place and
 * came back showing, for a moment, what it showed when it was left, before the answer replaced it.
 * Told by the server when something moved (`Live`), so nothing is asked on a timer while it says so. Against
 * a server that does not — an older one, a connection that dropped — what another device reads is announced
 * to nobody, and the home is asked for again every few seconds, whichever place is shown, and never behind
 * the book being read.
 */
@Composable
private fun WatchTheHome(api: Api, shell: Shell, watch: HomeWatch) {
    val context = androidx.compose.ui.platform.LocalContext.current
    // Read at each turn of the loop, not taken once: entering or leaving a personal library puts a new shell in the
    // place of this one, and a loop that kept the first went on asking for, and writing into, a home nothing draws —
    // the home of the library entered was no longer refreshed by the fallback (7 December 2026).
    val current by androidx.compose.runtime.rememberUpdatedState(shell)
    LaunchedEffect(Unit) {
        (context as androidx.activity.ComponentActivity).lifecycle.repeatOnLifecycle(androidx.lifecycle.Lifecycle.State.RESUMED) {
            while (true) {
                val here = current
                if (!watch.live && here.home != Home.Loading && here.reader == null) {
                    val loaded = withContext(Dispatchers.IO) { HomeModel.load(api) }
                    here.home = HomeModel.keeping(here.home, loaded)
                }
                kotlinx.coroutines.delay(HomeModel.WATCH_MS)
            }
        }
    }
}

/**
 * Inside, the list is asked every half minute and again when the phone is picked up: a library
 * the server closed meanwhile sends the phone back to the common one without a touch. Once the server
 * says by itself when the list moves, this is only what it falls back to.
 */
@Composable
private fun WatchTheLibraries(api: Api, active: Library?, watch: HomeWatch, onLeave: () -> Unit) {
    val context = androidx.compose.ui.platform.LocalContext.current
    LaunchedEffect(active?.id) {
        if (active == null) return@LaunchedEffect
        (context as androidx.activity.ComponentActivity).lifecycle.repeatOnLifecycle(androidx.lifecycle.Lifecycle.State.RESUMED) {
            while (true) {
                if (!watch.live) {
                    val listed = withContext(Dispatchers.IO) { Libraries.personal(api) }
                    if (Libraries.closedBehindUs(true, listed)) onLeave()
                }
                kotlinx.coroutines.delay(Libraries.WATCH_MS)
            }
        }
    }
}

/**
 * The question held open, for as long as the application is in front. What the library on screen is, and who
 * reads, decide what is asked: the counters of another library or another profile are not these.
 */
@Composable
internal fun AskWhatMoved(api: Api, shell: Shell, seating: Seating, active: Library?, watch: HomeWatch, actions: HomeActions) {
    val context = androidx.compose.ui.platform.LocalContext.current
    val scope = androidx.compose.runtime.rememberCoroutineScope()
    val waiting = remember(active?.id, seating.current?.id) { Live({ since, wait ->
        withContext(Dispatchers.IO) { api.call("GET", Live.path(since, wait), null, Live.PATIENCE_MS) }
    }) }
    // The question is held for as long as the library and the profile are the same, and the listener below lives as
    // long: what it reads — the shell the places are drawn in, the seating, the actions that close on the stage
    // shown — is read at the moment the server answers, not as it was when the question was put. A shell replaced
    // by entering a library was not the one that was looked at for the book, and a stage left behind sent « who
    // reads » to the tiles of the seating it had before (7 December 2026).
    val nowShell by androidx.compose.runtime.rememberUpdatedState(shell)
    val nowSeating by androidx.compose.runtime.rememberUpdatedState(seating)
    val nowActive by androidx.compose.runtime.rememberUpdatedState(active)
    val nowActions by androidx.compose.runtime.rememberUpdatedState(actions)
    LaunchedEffect(waiting) {
        (context as androidx.activity.ComponentActivity).lifecycle.repeatOnLifecycle(androidx.lifecycle.Lifecycle.State.RESUMED) {
            waiting.run(object : Live.Listener {
                override fun live(on: Boolean) { watch.live = on }
                override fun moved(domains: Set<Domain>) {
                    // A page turned on another device is drawn when the book is shut: nobody looks at what is under it.
                    if (nowShell.reader != null && Domain.Progress in domains) {
                        watch.behindTheBook = true
                        Changes.said(domains - Domain.Progress)
                    } else Changes.said(domains)
                    if (Domain.Libraries in domains) watch.mineRound++
                    if (Domain.Profiles in domains) scope.launch { profilesMoved(api, nowSeating, nowActions) }
                }
                // The server closed the library this phone was reading: back to the common one, as the list says.
                override fun shut() {
                    if (nowActive == null) return
                    scope.launch {
                        val listed = withContext(Dispatchers.IO) { Libraries.personal(api) }
                        if (Libraries.closedBehindUs(true, listed)) nowActions.onLeave()
                    }
                }
                override fun mustChoose() { nowActions.onWho() }
            })
        }
    }
}

/** The profiles moved: who reads is asked again, and the phone follows the answer. */
private suspend fun profilesMoved(api: Api, seating: Seating, actions: HomeActions) {
    Changes.profileMoved()
    val (fresh, _) = withContext(Dispatchers.IO) { Profiles.list(api) }
    when {
        fresh == null -> Unit
        fresh.choosing || fresh.held -> actions.onWho()
        fresh != seating -> actions.onSeating(fresh)
    }
}

/**
 * Once a run, when the application is ready: which release the server is — a server older than this application
 * by a minor release is said so in the settings — and whether a later release of the application is out, if the
 * person allows asking GitHub.
 */
@Composable
private fun KeepTheReleases(api: Api) {
    val context = androidx.compose.ui.platform.LocalContext.current
    LaunchedEffect(Unit) {
        Releases.keep(context)
        Releases.heardServer(withContext(Dispatchers.IO) { api.found("/health")?.let { LibraryModel.versionOf(it) } })
        Releases.ask()
    }
}

/**
 * The reading choices the profile keeps — the backdrop, the way a page changes — follow it from device to
 * device: taken when this profile starts reading, and again when the server says the profiles moved.
 * What is chosen here is written over what the server holds then, so that a key the desktop wrote stays.
 */
@Composable
private fun KeepTheReading(api: Api, seating: Seating, reading: ReadingPrefs) {
    val scope = androidx.compose.runtime.rememberCoroutineScope()
    LaunchedEffect(seating.current?.id, Changes.profiles) {
        withContext(Dispatchers.IO) { SharedReading.fetch(api) }?.let { reading.adopt(it) }
    }
    DisposableEffect(reading, api) {
        reading.shared = { backdrop, change -> scope.launch(Dispatchers.IO) { SharedReading.keep(api, backdrop, change) } }
        onDispose { reading.shared = null }
    }
}

/**
 * A series never opened has nothing to draw when it slides in: the page was composed whole in the middle of
 * the slide, once its answer came, and a recording at 90 images a second showed four to seven of every twenty
 * of that slide frozen (6 December 2026). So the page is asked before it moves, for at most [OPEN_WAIT_MS]:
 * one already kept opens at once, as it always did, and a server slower than that opens on its skeleton.
 */
@Composable
private fun rememberOpenSeries(api: Api, seating: Seating, shell: Shell): (String) -> Unit {
    val scope = androidx.compose.runtime.rememberCoroutineScope()
    // The shell is a key too: entering or leaving a personal library puts a new one in its place, and a page pushed
    // onto the old one is drawn by nothing (6 December 2026).
    return remember(api, seating.current?.id, shell) {
        { id ->
            scope.launch {
                val profile = seating.current?.id
                // Read now: the library may change during the wait, and the answer belongs to this one.
                val library = api.library
                if (SeriesCache.get(library, profile, id) == null) {
                    // Not cancelled when the wait is over: a slow answer still lands in the cache, and the page
                    // that slid in on its skeleton finds it there instead of asking the same thing twice.
                    val asked = scope.async { SeriesModel.load(api, id)?.also { SeriesCache.put(library, profile, id, it) } }
                    kotlinx.coroutines.withTimeoutOrNull(OPEN_WAIT_MS) { asked.await() }
                }
                if (shell.series.lastOrNull() != id) shell.series.add(id)
            }
        }
    }
}

/**
 * The places sit side by side in the bar, so changing place scrolls: the new one comes in
 * from the side its tab is on, the old one leaves by the other, and the bar's pill slides
 * the same way over the same time. The two pages travel together, never one waiting.
 */
@Composable
private fun Places(
    bond: Bond, api: Api, seating: Seating, shell: Shell, theme: ThemeChoice, onTheme: (ThemeChoice) -> Unit, reading: ReadingPrefs,
    onWho: () -> Unit, onAdd: () -> Unit, onSeating: (Seating) -> Unit, onUnlinked: () -> Unit, personal: PersonalControls,
) {
    AnimatedContent(
        shell.tab,
        transitionSpec = {
            val way = if (targetState.ordinal > initialState.ordinal) 1 else -1
            val glide = tween<IntOffset>(TAB_MS, easing = FastOutSlowInEasing)
            (slideInHorizontally(glide) { it * way }) togetherWith (slideOutHorizontally(glide) { -it * way })
        },
        label = "tabs",
    ) { shown ->
        when (shown) {
            Tab.Home -> HomeScreen(api, seating, shell.home, onHome = { shell.home = it }, onShelf = { shell.tab = Tab.Shelf }, onWho = onWho)
            Tab.Shelf -> ShelfScreen(api, seating, shell.shelf, onWho)
            Tab.Search -> SearchScreen(api, seating, shell.search, onWho)
            Tab.Settings -> SettingsScreen(bond, api, seating, theme, onTheme, shell.part, { shell.part = it }, reading, onWho, onAdd, onSeating, onUnlinked, personal)
        }
    }
}

/** The series page slides in over the places. */
@Composable
private fun TheSeriesOpen(api: Api, seating: Seating, shell: Shell, openSeries: (String) -> Unit) {
    AnimatedVisibility(
        shell.series.isNotEmpty(), Modifier.fillMaxSize(),
        enter = slideInHorizontally(tween(TAB_MS, easing = FastOutSlowInEasing)) { it },
        exit = slideOutHorizontally(tween(TAB_MS, easing = FastOutSlowInEasing)) { it },
    ) {
        // The last id stays drawn while the page slides away, so that it does not empty first.
        var shown by remember { mutableStateOf("") }
        shell.series.lastOrNull()?.let { shown = it }
        androidx.compose.runtime.key(shown) {
            SeriesScreen(api, shown, seating.current?.id, onBack = { shell.series.removeLastOrNull() }, onOpen = openSeries)
        }
    }
}

/** The reader fades in over everything. */
@Composable
private fun TheBookOpen(api: Api, shell: Shell, reading: ReadingPrefs) {
    AnimatedVisibility(
        shell.reader != null, Modifier.fillMaxSize(),
        enter = fadeIn(tween(200)), exit = fadeOut(tween(160)),
    ) {
        var shownReader by remember { mutableStateOf<ReaderTarget?>(null) }
        shell.reader?.let { shownReader = it }
        // The pages kept are let go when the book is shut, not at each volume of it: the next volume's first pages are
        // loaded while this one is read, and clearing them as the next opens threw them away (7 December 2026).
        DisposableEffect(Unit) { onDispose { PageImages.forget() } }
        shownReader?.let { r ->
            androidx.compose.runtime.key(r) {
                ReaderScreen(
                    api, r, reading, onClose = { shell.reader = null },
                    onOpen = { shell.reader = it },
                    onBackToSeries = { shell.reader = null },
                )
            }
        }
    }
}
