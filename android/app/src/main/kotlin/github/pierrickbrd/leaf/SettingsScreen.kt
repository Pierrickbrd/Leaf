package github.pierrickbrd.leaf

import android.content.Context
import androidx.compose.foundation.clickable
import androidx.compose.ui.draw.clip
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.border
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * The ways a book turns. [word] is how this phone keeps the choice of the reader, [server] how the contract says it
 * (`readingDirection`): the three of them were listed apart in the menu of a series, the reader's settings and the
 * book, each by its own strings.
 */
enum class ReadingDirection(val word: String, val server: String) {
    LeftToRight("ltr", "LEFT_TO_RIGHT"), RightToLeft("rtl", "RIGHT_TO_LEFT"), Vertical("vertical", "VERTICAL");

    companion object {
        /** The way a series declares, or the usual one for a word this phone has not been taught. */
        fun of(server: String?) = entries.firstOrNull { it.server == server } ?: LeftToRight
    }
}

enum class PageFit(val word: String) { Height("height"), Width("width"), Original("original") }

/** What shows around a page, and how one page gives way to the next: the desktop's own choices. */
enum class Backdrop(val word: String) { Black("black"), Grey("grey"), White("white") }

enum class PageChange(val word: String) { Slide("slide"), Fade("fade"), Instant("instant") }

/** When a webtoon's bars go: scrolling down sends them away; they come back by a touch, by going up a quarter of a screen, or never by scrolling. */
enum class StripControls(val word: String) { Discreet("discreet"), OnTheWayUp("up"), OnClick("click") }

/** The eleven steps of the strip's sliders, as the desktop has them: 0 to 10, the sensitivity's middle one 5, the automatic reading's third. */
const val LAST_STEP = 10

/**
 * What the person set for reading, kept on this device alone. The reader reads these when it is
 * built; they are chosen here, in the settings, and are only values.
 */
class ReadingPrefs(context: Context) {
    private val file = context.getSharedPreferences("reading", Context.MODE_PRIVATE)

    var direction by mutableStateOf(ReadingDirection.entries.firstOrNull { it.word == file.getString("direction", null) } ?: ReadingDirection.LeftToRight)
        private set
    var fit by mutableStateOf(PageFit.entries.firstOrNull { it.word == file.getString("fit", null) } ?: PageFit.Height)
        private set
    /** A strip is read at the width of the screen unless the reader says otherwise: its own choice, apart from the pages'. */
    var stripFit by mutableStateOf(PageFit.entries.firstOrNull { it.word == file.getString("stripFit", null) } ?: PageFit.Width)
        private set
    var backdrop by mutableStateOf(Backdrop.entries.firstOrNull { it.word == file.getString("backdrop", null) } ?: Backdrop.Black)
        private set
    var change by mutableStateOf(PageChange.entries.firstOrNull { it.word == file.getString("change", null) } ?: PageChange.Slide)
        private set
    var keepAwake by mutableStateOf(file.getBoolean("awake", true))
        private set

    var stripSensitivity by mutableIntStateOf(file.getInt("sensitivity", 5).coerceIn(0, LAST_STEP))
        private set
    var stripAutoSpeed by mutableIntStateOf(file.getInt("autoSpeed", 3).coerceIn(0, LAST_STEP))
        private set
    var stripControls by mutableStateOf(StripControls.entries.firstOrNull { it.word == file.getString("stripControls", null) } ?: StripControls.Discreet)
        private set
    var stripAtRest by mutableStateOf(file.getBoolean("stripAtRest", false))
        private set

    fun sensitivity(step: Int) { stripSensitivity = step.coerceIn(0, LAST_STEP); file.edit().putInt("sensitivity", stripSensitivity).apply() }
    fun autoSpeed(step: Int) { stripAutoSpeed = step.coerceIn(0, LAST_STEP); file.edit().putInt("autoSpeed", stripAutoSpeed).apply() }
    fun choose(value: StripControls) { stripControls = value; file.edit().putString("stripControls", value.word).apply() }
    fun atRest(on: Boolean) { stripAtRest = on; file.edit().putBoolean("stripAtRest", on).apply() }
    fun choose(value: ReadingDirection) { direction = value; file.edit().putString("direction", value.word).apply() }
    fun chooseStrip(value: PageFit) { stripFit = value; file.edit().putString("stripFit", value.word).apply() }
    fun choose(value: PageFit) { fit = value; file.edit().putString("fit", value.word).apply() }
    fun choose(value: Backdrop) { backdrop = value; file.edit().putString("backdrop", value.word).apply(); shared?.invoke(backdrop, change) }
    fun choose(value: PageChange) { change = value; file.edit().putString("change", value.word).apply(); shared?.invoke(backdrop, change) }

    /** Told what the person chose that the profile keeps, so that it is sent; not told what [adopt] took from it. */
    var shared: ((Backdrop, PageChange) -> Unit)? = null

    /** What the profile holds, taken without being sent back. A part it does not hold leaves the phone's own. */
    fun adopt(held: org.json.JSONObject) {
        SharedReading.backdropOf(held)?.let { backdrop = it; file.edit().putString("backdrop", it.word).apply() }
        SharedReading.changeOf(held)?.let { change = it; file.edit().putString("change", it.word).apply() }
    }
    fun keepAwake(on: Boolean) { keepAwake = on; file.edit().putBoolean("awake", on).apply() }
}

private enum class Asking { None, Language, Theme, Direction, Fit, Backdrop, Change }

/** The sections of the desktop's settings that a phone has something to put in. */
internal enum class Part { General, Profiles, Devices, Library, About }

/**
 * The settings of the mockup (section 8 of the Téléphone page): the language, the appearance and the reader, then —
 * for the principal — the profiles and the devices, the library (its own, the server it is read from, the way
 * out), and this application with the check for a newer version. A part the profile has no use for is not drawn,
 * rather than drawn and left to do nothing.
 */
@Composable
internal fun SettingsScreen(
    bond: Bond, api: Api, seating: Seating, theme: ThemeChoice, onTheme: (ThemeChoice) -> Unit,
    part: Part, onPart: (Part) -> Unit, reading: ReadingPrefs, onWho: () -> Unit, onAdd: () -> Unit,
    onSeating: (Seating) -> Unit, onUnlinked: () -> Unit,
    personal: PersonalControls,
) {
    var asking by remember { mutableStateOf(Asking.None) }
    val context = androidx.compose.ui.platform.LocalContext.current
    var languageTag by remember { mutableStateOf(Language.tag(context)) }
    val personalUi = rememberPersonalUi()
    val devicesUi = rememberDevicesUi()
    val recoveryUi = rememberRecoveryUi()
    var leaving by remember { mutableStateOf(false) }
    // A scan asked for from here: followed until the server says it is no longer running.
    var scanning by remember { mutableStateOf(false) }
    var updating by remember { mutableStateOf(false) }
    LaunchedEffect(updating) {
        if (!updating) return@LaunchedEffect
        Releases.install(context)
        updating = false
    }
    // The profile being edited; kept after the sheet is closed so that it can leave with its content.
    var editing by remember { mutableStateOf<Profile?>(null) }
    var editingShown by remember { mutableStateOf<Profile?>(null) }
    // What the library says of itself, read when the tab is opened and kept for the next time: the
    // last answer stays on screen while a new one is asked for.
    var library by remember { mutableStateOf<Pair<Boolean, LibraryInfo?>?>(null) }
    val principal = seating.current?.kind == Kind.Principal
    // The tab remembered from a profile that was the principal: for anyone else it is not there, and
    // what it holds (editing, creating) must not be reachable through the memory of it.
    val part = if ((part == Part.Profiles || part == Part.Devices) && !principal) Part.General else part
    // Asked again when the library read changes (the personal one opened or left): its counts are its own.
    LaunchedEffect(part, personal.reading, Changes.scans) {
        if (part == Part.Library) library = withContext(Dispatchers.IO) { LibraryModel.load(api) }
    }
    LaunchedEffect(scanning) {
        if (!scanning) return@LaunchedEffect
        library = scanAndRead(api)
        scanning = false
        Changes.happened()
    }
    LaunchedEffect(leaving) {
        if (!leaving) return@LaunchedEffect
        // The server first, so that the key it holds is withdrawn; a server out of reach does not
        // keep a phone from forgetting its own copy.
        // The device's own, not a library's: asked with a personal library entered, the header made it a refusal
        // (501), and the phone forgot its key while the server went on holding it valid (7 December 2026).
        withContext(Dispatchers.IO) { api.call("DELETE", "/device", library = null) }
        bond.forget()
        onUnlinked()
    }
    androidx.compose.foundation.layout.Box(Modifier.fillMaxSize()) {
        Column(Modifier.fillMaxSize()) {
            PageHeader(Words.TAB_SETTINGS, seating, onWho)
            // Up to five tabs, with the principal's two: more than fit across a phone, so they scroll, as the
            // search's do. A row that only spread them over the width cut the last ones off.
            Row(
                Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 8.dp),
                horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically,
            ) {
                // Managing profiles is the principal's: another profile has nothing to put in that tab.
                Part.entries.filter { (it != Part.Profiles && it != Part.Devices) || principal }.forEach { PillTab(partWord(it), part == it, padding = 10.dp) { onPart(it) } }
            }
            Column(
                Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(top = 6.dp, bottom = tabsClearance()),
                verticalArrangement = Arrangement.spacedBy(20.dp),
            ) {
                when (part) {
                    Part.General -> GeneralPart(theme, reading, languageTag) { asking = it }
                    Part.Profiles -> ProfilesPart(seating, recoveryUi, onAdd) { editing = it; editingShown = it }
                    Part.Devices -> DevicesPart(api, bond, seating, devicesUi, onWho)
                    Part.Library -> LibraryPart(api, bond, seating, personal, personalUi, library, scanning, leaving, onScan = { scanning = true }, onLeave = { leaving = true })
                    Part.About -> AboutPart(bond) { updating = true }
                }
            }
        }
        PersonalSheets(api, seating, personal, personalUi)
        DevicesSheets(api, bond, devicesUi)
        RecoverySheet(api, recoveryUi)
        LeafSheet(editing != null, onClose = { editing = null }) {
            editingShown?.let { shown ->
                androidx.compose.runtime.key(shown.id) {
                    EditProfile(shown, seating, api, onSaved = { editing = null; onSeating(it) }, onClose = { editing = null })
                }
            }
        }
        ChoiceSheets(asking, { asking = it }, theme, onTheme, reading, languageTag) { languageTag = it }
    }
}

/** The general settings: language, appearance and the way the reader reads. */
@Composable
private fun GeneralPart(theme: ThemeChoice, reading: ReadingPrefs, languageTag: String, ask: (Asking) -> Unit) {
    Group(Words.SETTINGS_LANGUAGE) {
        SettingRow(Words.SETTINGS_LANGUAGE, R.drawable.ic_language, languageLine(languageTag), onClick = { ask(Asking.Language) })
    }
    Group(Words.SETTINGS_APPEARANCE) {
        SettingRow(
            Words.SETTINGS_THEME,
            // The icon says what is shown: « automatic » takes the phone's own mode.
            if (when (theme) { ThemeChoice.Dark -> true; ThemeChoice.Light -> false; ThemeChoice.System -> androidx.compose.foundation.isSystemInDarkTheme() }) R.drawable.ic_dark_mode else R.drawable.ic_light_mode,
            themeWord(theme), onClick = { ask(Asking.Theme) })
    }
    Group(Words.SETTINGS_READER) {
        SettingRow(Words.SETTINGS_DIRECTION, R.drawable.ic_swap_horiz, directionWord(reading.direction), onClick = { ask(Asking.Direction) })
        SettingRow(Words.SETTINGS_FIT, R.drawable.ic_fullscreen, fitWord(reading.fit), onClick = { ask(Asking.Fit) })
        SettingRow(Words.SETTINGS_BACKDROP, R.drawable.ic_contrast, backdropWord(reading.backdrop), onClick = { ask(Asking.Backdrop) })
        SettingRow(Words.SETTINGS_PAGE_CHANGE, R.drawable.ic_view_list, changeWord(reading.change), onClick = { ask(Asking.Change) })
        SettingRow(Words.SETTINGS_KEEP_AWAKE, R.drawable.ic_contrast, null, chevron = false, onClick = { reading.keepAwake(!reading.keepAwake) }) {
            LeafSwitch(reading.keepAwake) { reading.keepAwake(it) }
        }
    }
}

/** The profiles, which only the principal manages, and the way back in when the code is lost. */
@Composable
private fun ProfilesPart(seating: Seating, recoveryUi: RecoveryUi, onAdd: () -> Unit, edit: (Profile) -> Unit) {
    Group(Words.SETTINGS_PROFILES, action = { IconPill(R.drawable.ic_add, lit = true, onClick = onAdd) }) {
        seating.profiles.forEach { profile ->
            SettingRow(profile.name, R.drawable.ic_edit, null, profileLine(profile, profile.id == seating.current?.id), face = profile, onClick = { edit(profile) })
        }
    }
    Text(Words.SETTINGS_MANAGED, style = Leaf.type.body12, color = Leaf.colors.inkFaint, modifier = Modifier.padding(horizontal = 24.dp))
    RecoveryGroup(seating, recoveryUi)
}

/** The library as the server says it is, the link to it, and the way to leave it. */
@Composable
private fun LibraryPart(
    api: Api, bond: Bond, seating: Seating, personal: PersonalControls, personalUi: PersonalUi,
    library: Pair<Boolean, LibraryInfo?>?, scanning: Boolean, leaving: Boolean, onScan: () -> Unit, onLeave: () -> Unit,
) {
    PersonalGroup(api, seating, personal, personalUi)
    Group(Words.SETTINGS_CONNECTION) {
        SettingRow(Words.SETTINGS_SERVER, R.drawable.ic_dns, bond.address?.substringAfter("://")?.trimEnd('/'), chevron = false)
        library?.let { (reachable, info) ->
            SettingRow(
                Words.SETTINGS_SERVER_STATE, if (reachable) R.drawable.ic_cloud_done else R.drawable.ic_cloud_off,
                if (reachable) Words.SETTINGS_CONNECTED else Words.SETTINGS_UNREACHABLE, chevron = false,
            )
            info?.let { SettingRow(Words.SETTINGS_SERVER_VERSION, R.drawable.ic_info, it.serverVersion, chevron = false) }
        }
    }
    library?.second?.let { info ->
        info.counts?.let { c ->
            Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(Words.SETTINGS_CONTENT, style = Leaf.type.body13, color = Leaf.colors.inkSoft, modifier = Modifier.padding(start = 8.dp))
                val figures = buildList {
                    if (c.universes > 0) add(Words.SETTINGS_UNIVERSES to c.universes)
                    add(Words.SETTINGS_SERIES to c.editions)
                    add(Words.SETTINGS_ELEMENTS to c.entries)
                    if (c.chapters > 0) add(Words.SETTINGS_CHAPTERS to c.chapters)
                    add(Words.SETTINGS_PAGES to c.pages)
                    add(Words.SETTINGS_PROGRESS_KEPT to c.carried)
                }
                figures.chunked(3).forEach { row ->
                    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        row.forEach { (name, number) -> Figure(name, number, Modifier.weight(1f)) }
                        repeat(3 - row.size) { Box(Modifier.weight(1f)) }
                    }
                }
            }
        }
        Group {
            SettingRow(Words.SETTINGS_LAST_SCAN, R.drawable.ic_calendar_month, scanDate(info.finishedAt), chevron = false)
            SettingRow(
                if (scanning || info.scanState == "RUNNING") Words.SETTINGS_SCANNING else Words.SETTINGS_SCAN,
                R.drawable.ic_refresh, null, chevron = false, enabled = !scanning && info.scanState != "RUNNING",
                onClick = onScan,
            )
        }
        if (info.findings.isNotEmpty()) Group(Words.SETTINGS_FINDINGS) { info.findings.forEach { Finding(it) } }
    }
    Group(Words.SETTINGS_LINK) {
        SettingRow(Words.SETTINGS_UNLINK, R.drawable.ic_add_link, null, chevron = false, alert = true, enabled = !leaving, onClick = onLeave)
    }
}

/** This application: its version, the update that may be waiting, and the server that may be behind. */
@Composable
private fun AboutPart(bond: Bond, onUpdate: () -> Unit) {
    val scope = androidx.compose.runtime.rememberCoroutineScope()
    Group {
        SettingRow(Words.SETTINGS_VERSION, R.drawable.ic_info, BuildConfig.VERSION_NAME, chevron = false)
        SettingRow(Words.SETTINGS_THIS_PHONE, R.drawable.ic_dns, bond.name, chevron = false)
    }
    // A later release is said, and installed from here: downloaded, checked against the release's sums, handed to Android.
    Releases.newer?.let { version ->
        Group {
            SettingRow(Words.updateAvailable(version), R.drawable.ic_info, null, note = Releases.trouble, chevron = false)
            SettingRow(
                if (Releases.busy) Words.UPDATE_DOWNLOADING else Words.UPDATE_INSTALL, R.drawable.ic_refresh, null,
                chevron = false, enabled = !Releases.busy, onClick = onUpdate,
            )
        }
    }
    if (Releases.behind) Releases.server?.let { server ->
        Group {
            SettingRow(Words.SERVER_BEHIND, R.drawable.ic_dns, null, note = Words.serverBehindDetail(server, BuildConfig.VERSION_NAME), chevron = false, alert = true)
        }
        Text(Words.SERVER_UPDATE_HOW, style = Leaf.type.body12, color = Leaf.colors.inkSoft, modifier = Modifier.padding(horizontal = 24.dp))
    }
    Group {
        SettingRow(
            Words.CHECK_UPDATES, R.drawable.ic_refresh, null, note = Words.CHECK_UPDATES_DETAIL, chevron = false,
            onClick = { turnCheck(scope, !Releases.checking) },
        ) { LeafSwitch(Releases.checking) { turnCheck(scope, it) } }
    }
}

/**
 * The switch of the check: turned on, it asks at once. Asked only at the launch it was off at, the answer then waited for
 * the next launch — a person who turned it on to see whether a release was out saw nothing (7 December 2026).
 */
internal fun turnCheck(scope: kotlinx.coroutines.CoroutineScope, on: Boolean) {
    Releases.check(on)
    if (on) scope.launch { Releases.ask() }
}

/** The sheets the rows of the general settings open, one for each thing that is chosen. */
@Composable
private fun BoxScope.ChoiceSheets(
    asking: Asking, ask: (Asking) -> Unit, theme: ThemeChoice, onTheme: (ThemeChoice) -> Unit,
    reading: ReadingPrefs, languageTag: String, onLanguage: (String) -> Unit,
) {
    val context = androidx.compose.ui.platform.LocalContext.current
    LeafSheet(asking == Asking.Language, onClose = { ask(Asking.None) }) {
        Choices(Words.SETTINGS_LANGUAGE, listOf("" to Words.LANGUAGE_SYSTEM) + Language.all, languageTag) {
            ask(Asking.None)
            Language.choose(context, it)
            onLanguage(it)
            // The words are read when the activity is made: make it again, in the new language.
            (context as? android.app.Activity)?.recreate()
        }
    }
    LeafSheet(asking == Asking.Theme, onClose = { ask(Asking.None) }) {
        Choices(Words.SETTINGS_THEME, ThemeChoice.entries.map { it to themeWord(it) }, theme) { onTheme(it); ask(Asking.None) }
    }
    LeafSheet(asking == Asking.Direction, onClose = { ask(Asking.None) }) {
        Choices(Words.SETTINGS_DIRECTION, ReadingDirection.entries.map { it to directionWord(it) }, reading.direction) { reading.choose(it); ask(Asking.None) }
    }
    LeafSheet(asking == Asking.Backdrop, onClose = { ask(Asking.None) }) {
        Choices(Words.SETTINGS_BACKDROP, Backdrop.entries.map { it to backdropWord(it) }, reading.backdrop) { reading.choose(it); ask(Asking.None) }
    }
    LeafSheet(asking == Asking.Change, onClose = { ask(Asking.None) }) {
        Choices(Words.SETTINGS_PAGE_CHANGE, PageChange.entries.map { it to changeWord(it) }, reading.change) { reading.choose(it); ask(Asking.None) }
    }
    LeafSheet(asking == Asking.Fit, onClose = { ask(Asking.None) }) {
        Choices(Words.SETTINGS_FIT, PageFit.entries.map { it to fitWord(it) }, reading.fit) { reading.choose(it); ask(Asking.None) }
    }
}

/** A scan asked for from here, followed until the server says it is no longer running; then the library as it reads now. */
private suspend fun scanAndRead(api: Api): Pair<Boolean, LibraryInfo?> = withContext(Dispatchers.IO) {
    api.call("POST", "/scan")
    // A scan already running answers « conflict »: it is followed all the same.
    var tries = 0
    while (tries++ < 600) {
        kotlinx.coroutines.delay(1000)
        val state = (api.call("GET", "/scan") as? Reply.Answered)?.body?.let { runCatching { org.json.JSONObject(it).optString("state") }.getOrNull() }
        if (state != "RUNNING") break
    }
    LibraryModel.load(api)
}

private fun partWord(part: Part) = when (part) {
    Part.General -> Words.SETTINGS_GENERAL
    Part.Profiles -> Words.SETTINGS_PROFILES
    Part.Devices -> Words.SETTINGS_DEVICES
    Part.Library -> Words.SETTINGS_LIBRARY
    Part.About -> Words.SETTINGS_ABOUT
}

private fun profileLine(profile: Profile, current: Boolean): String {
    val sort = when (profile.kind) {
        Kind.Principal -> Strings.get(R.string.profile_principal)
        Kind.Reader -> Words.ROLE_READER
        Kind.Restricted -> profile.maxAge?.let { Words.ROLE_RESTRICTED + " · " + Strings.fmt(R.string.profile_up_to, Words.years(it)) } ?: Words.ROLE_RESTRICTED
    }
    return if (current) Words.youSuffix(sort) else sort
}

private fun scanDate(millis: Long?): String = if (millis == null) Words.SETTINGS_NEVER_SCANNED else Words.dateTime(millis)

/** A sort of thing the scan met, with how many; opened, it names the first of them. */
@Composable
private fun Finding(found: github.pierrickbrd.leaf.Finding) {
    var open by remember { mutableStateOf(false) }
    Column(Modifier.fillMaxWidth().clickable { open = !open }.padding(horizontal = 14.dp, vertical = 12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Text(Words.finding(found.kind), style = Leaf.type.body14, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
            Text("${found.total}", style = Leaf.type.body13, color = Leaf.colors.inkSoft)
            Glyph(if (open) R.drawable.ic_expand_less else R.drawable.ic_expand_more, Leaf.colors.inkSoft, 20.dp)
        }
        if (open) {
            found.items.take(8).forEach { Text(it, style = Leaf.type.body12, color = Leaf.colors.inkSoft, modifier = Modifier.padding(top = 4.dp)) }
            if (found.total > 8) Text(Words.andOthers(found.total - 8), style = Leaf.type.body12, color = Leaf.colors.inkFaint, modifier = Modifier.padding(top = 4.dp))
        }
    }
}

private fun languageLine(tag: String) = Language.all.firstOrNull { it.first == tag }?.second ?: Words.LANGUAGE_SYSTEM

private fun themeWord(choice: ThemeChoice) = when (choice) {
    ThemeChoice.System -> Words.THEME_AUTO
    ThemeChoice.Light -> Words.THEME_LIGHT
    ThemeChoice.Dark -> Words.THEME_DARK
}

private fun directionWord(direction: ReadingDirection) = when (direction) {
    ReadingDirection.LeftToRight -> Words.DIRECTION_LTR
    ReadingDirection.RightToLeft -> Words.DIRECTION_RTL
    ReadingDirection.Vertical -> Words.DIRECTION_VERTICAL
}

internal fun fitWord(fit: PageFit) = when (fit) {
    PageFit.Height -> Words.FIT_HEIGHT
    PageFit.Width -> Words.FIT_WIDTH
    PageFit.Original -> Words.FIT_ORIGINAL
}

private fun backdropWord(backdrop: Backdrop) = when (backdrop) {
    Backdrop.Black -> Words.BACKDROP_BLACK
    Backdrop.Grey -> Words.BACKDROP_GREY
    Backdrop.White -> Words.BACKDROP_WHITE
}

private fun changeWord(change: PageChange) = when (change) {
    PageChange.Slide -> Words.CHANGE_SLIDE
    PageChange.Fade -> Words.CHANGE_FADE
    PageChange.Instant -> Words.CHANGE_INSTANT
}

/** A card of lines under a title, with a hairline between lines; [action] sits at the title's right. */
@Composable
internal fun Group(title: String? = null, action: (@Composable () -> Unit)? = null, lines: @Composable () -> Unit) {
    Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        if (title != null) {
            Row(Modifier.fillMaxWidth().padding(start = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                Text(title, style = Leaf.type.body13, color = Leaf.colors.inkSoft, modifier = Modifier.weight(1f))
                action?.invoke()
            }
        }
        Column(
            Modifier.fillMaxWidth()
                .background(Leaf.colors.surface, RoundedCornerShape(16.dp))
                .border(1.dp, Leaf.colors.rule.copy(alpha = 0.7f), RoundedCornerShape(16.dp))
                .clip(RoundedCornerShape(16.dp)),
        ) { lines() }
    }
}

/** One figure of the library, in a tile of its own: the number first, what it counts under it. */
@Composable
private fun Figure(name: String, number: Int, modifier: Modifier) {
    Column(
        modifier.background(Leaf.colors.surface, RoundedCornerShape(16.dp))
            .border(1.dp, Leaf.colors.rule.copy(alpha = 0.7f), RoundedCornerShape(16.dp))
            .padding(horizontal = 14.dp, vertical = 12.dp),
        verticalArrangement = Arrangement.spacedBy(2.dp),
    ) {
        Text("$number", style = Leaf.type.title20, color = Leaf.colors.ink)
        Text(name, style = Leaf.type.body12, color = Leaf.colors.inkSoft, maxLines = 1)
    }
}

/** A line of a card: its icon (or a profile's face), what it is, what it is now, a chevron when it opens a choice. */
@Composable
internal fun SettingRow(
    label: String, @androidx.annotation.DrawableRes icon: Int?, value: String?, note: String? = null,
    chevron: Boolean = true, alert: Boolean = false, enabled: Boolean = true, face: Profile? = null,
    // A click is always passed by name: `trailing` is the last parameter, and a lambda written after
    // the call would land there and run while drawing.
    onClick: (() -> Unit)? = null, trailing: @Composable () -> Unit = {},
) {
    Row(
        Modifier.fillMaxWidth().heightIn(min = 56.dp)
            .then(if (onClick != null && enabled) Modifier.clickable(onClick = onClick) else Modifier)
            .padding(horizontal = 14.dp, vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        val tone = if (alert) Leaf.colors.alert else Leaf.colors.accent
        if (face != null) {
            Box(Modifier.size(36.dp).background(Profiles.tint(face.color, Leaf.colors.dark), RoundedCornerShape(10.dp)), contentAlignment = Alignment.Center) {
                Text(face.name.take(1).uppercase(), style = Leaf.type.label15, color = Leaf.colors.onAccent)
            }
        } else if (icon != null) {
            Box(Modifier.size(36.dp).background(if (alert) Leaf.colors.alert.copy(alpha = 0.14f) else Leaf.colors.accentWash, RoundedCornerShape(10.dp)), contentAlignment = Alignment.Center) {
                Glyph(icon, tone, 20.dp)
            }
        }
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(label, style = Leaf.type.body14, color = if (alert) Leaf.colors.alert else Leaf.colors.ink)
            if (note != null) Text(note, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
        }
        if (value != null) Text(value, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
        trailing()
        if (chevron) Glyph(R.drawable.ic_chevron_right, Leaf.colors.inkSoft, 20.dp)
    }
}

/** What a sheet of choices says: its title, the present choice under it, and each one as a line. */
@Composable
private fun <T> Choices(title: String, options: List<Pair<T, String>>, current: T, onPick: (T) -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
        Text(title, style = Leaf.type.title20, color = Leaf.colors.ink)
        Text(options.first { it.first == current }.second, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
    }
    options.forEach { (value, word) ->
        Row(
            Modifier.fillMaxWidth().heightIn(min = 48.dp).clickable { onPick(value) },
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(word, style = Leaf.type.body14, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
            if (value == current) Glyph(R.drawable.ic_check, Leaf.colors.accent, 22.dp)
        }
    }
    Box(Modifier.padding(bottom = 4.dp))
}
