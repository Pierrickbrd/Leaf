package github.pierrickbrd.leaf

import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.tween
import androidx.compose.animation.expandVertically
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.shrinkVertically
import androidx.compose.animation.scaleIn
import androidx.compose.animation.scaleOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.input.rememberTextFieldState
import androidx.compose.foundation.text.input.setTextAndPlaceCursorAtEnd
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

private enum class Page { Home, Scan, Form }

/**
 * Linking this phone to a library, as the mockup draws it (section 1 of the Téléphone page): two
 * ways in — scan the QR code, or paste the link — then the same page whichever was used: the
 * address is looked at first, the library is found, and only then is the name of the device asked
 * and the code spent. A link opened from outside goes straight to looking.
 */
@Composable
fun LinkScreen(deviceName: String, initialLink: String, notice: String?, onLinked: (Link, String, String) -> Unit) {
    val typedField = rememberTextFieldState(initialLink)
    val nameField = rememberTextFieldState(deviceName)
    // Saved with the activity: a link waiting in the field came back after a change of language or theme on the home
    // page, the field filled and hidden (7 December 2026).
    var page by rememberSaveable { mutableStateOf(if (initialLink.isEmpty()) Page.Home else Page.Form) }
    // The link already looked at, saved too: the remade activity gets the same link again and must not look at it twice.
    var lookedAt by rememberSaveable { mutableStateOf("") }
    var link by remember { mutableStateOf<Link?>(null) }
    var looking by remember { mutableStateOf(false) }
    var series by remember { mutableStateOf<Int?>(null) }
    var sending by remember { mutableStateOf(false) }
    var problem by remember { mutableStateOf(notice) }
    var attempt by remember { mutableStateOf(0) }
    val scope = rememberCoroutineScope()

    fun look(found: Link) {
        link = found
        problem = null
        series = null
        looking = true
        page = Page.Form
        val mine = ++attempt
        scope.launch {
            val started = System.nanoTime()
            val result = withContext(Dispatchers.IO) { Looking.look(found) }
            // A moment at least: an answer that comes back at once would flash the page by.
            val spent = (System.nanoTime() - started) / 1_000_000
            if (spent < 1100) delay(1100 - spent)
            if (mine != attempt) return@launch // the person went back meanwhile
            looking = false
            when (result) {
                is Looked.Found -> series = result.series
                Looked.WrongCertificate -> problem = Words.CERTIFICATE_MISMATCH
                Looked.NobodyAnswers -> problem = Words.NO_LIBRARY_ANSWERS
            }
        }
    }

    fun send() {
        val target = link ?: return
        sending = true
        problem = null
        scope.launch {
            val result = withContext(Dispatchers.IO) { Linking.request(target, nameField.text.toString().trim()) }
            sending = false
            if (result is Linked.Done) onLinked(target, result.deviceName, result.key)
            else problem = Words.said(result)
        }
    }

    LaunchedEffect(initialLink) {
        // A link that arrives while the screen is open (the activity is single-task, and `onNewIntent` brings it) is
        // looked at and also written in the field: the field kept the first one, and what was looked at was not what it said.
        if (initialLink == lookedAt) return@LaunchedEffect
        lookedAt = initialLink
        if (initialLink.isNotEmpty()) typedField.setTextAndPlaceCursorAtEnd(initialLink)
        Link.read(initialLink)?.let { look(it) }
    }

    fun home() {
        attempt++
        link = null; series = null; looking = false; problem = null
        page = Page.Home
    }

    BackHandler(page != Page.Home && !sending) { home() }

    Box(Modifier.fillMaxSize().background(Leaf.colors.paper)) {
        AnimatedContent(
            page,
            // Pages slide sideways, except to and from the camera: it fills the screen, and a slide
            // made it look dragged over the other page. It fades through instead.
            transitionSpec = {
                if (initialState == Page.Scan) {
                    // Leaving the camera is its arrival played backwards: it fades and shrinks a
                    // hair, and the next page comes in once it is going.
                    fadeIn(tween(240, delayMillis = 120)) togetherWith
                        (fadeOut(tween(220, easing = FastOutSlowInEasing)) +
                            scaleOut(tween(260, easing = FastOutSlowInEasing), targetScale = 0.96f))
                } else if (targetState == Page.Scan) {
                    (fadeIn(tween(220, delayMillis = 90)) + scaleIn(tween(260, delayMillis = 90, easing = FastOutSlowInEasing), initialScale = 0.96f)) togetherWith
                        fadeOut(tween(90))
                } else {
                    val forward = targetState.ordinal > initialState.ordinal
                    val slide = tween<androidx.compose.ui.unit.IntOffset>(340, easing = FastOutSlowInEasing)
                    (fadeIn(tween(300, delayMillis = 60)) + slideInHorizontally(slide) { if (forward) it / 7 else -it / 7 }) togetherWith
                        (fadeOut(tween(180)) + slideOutHorizontally(slide) { if (forward) -it / 9 else it / 9 })
                }
            },
            label = "page",
        ) { shown ->
            when (shown) {
                Page.Home -> Home(problem, onScan = { page = Page.Scan }, onPaste = { page = Page.Form })
                Page.Scan -> ScanView(
                    onLink = { text -> Link.read(text)?.let { typedField.setTextAndPlaceCursorAtEnd(text); look(it) } },
                    onPaste = { page = Page.Form },
                    onBack = { home() },
                )
                Page.Form -> Form(
                    typed = typedField, name = nameField, looking = looking, series = series,
                    pinned = link?.fingerprint?.isNotEmpty() == true, host = link?.host.orEmpty(),
                    sending = sending, problem = problem,
                    onLook = { Link.read(typedField.text.toString())?.let { look(it) } },
                    onSend = ::send,
                    onTyped = { problem = null; series = null },
                    onBack = { if (!sending) home() },
                    onScan = { attempt++; looking = false; series = null; problem = null; page = Page.Scan },
                )
            }
        }
    }
}

@Composable
private fun Home(problem: String?, onScan: () -> Unit, onPaste: () -> Unit) {
    Column(Modifier.fillMaxSize()) {
        LeafBar()
        Column(
            Modifier.verticalScroll(rememberScrollState()).navigationBarsPadding().padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            Spacer(8)
            Glyph(R.drawable.ic_cloud_off, Leaf.colors.accent, 34.dp)
            Text(Words.NONE_LINKED, style = Leaf.type.title30, color = Leaf.colors.ink)
            Text(Words.LINK_INTRO, style = Leaf.type.body14, color = Leaf.colors.inkSoft)
            // What the application has to say before anything is typed: this device was unlinked from the server.
            problem?.let { Sentence(it) }
            ChoiceCard(R.drawable.ic_qr_code_scanner, Words.SCAN_CARD, Words.SCAN_CARD_HELP, onScan)
            ChoiceCard(R.drawable.ic_content_paste, Words.PASTE_CARD, Words.PASTE_CARD_HELP, onPaste)
        }
    }
}

@Composable
private fun Spacer(height: Int) = Box(Modifier.size(height.dp))

@Composable
private fun Form(
    typed: androidx.compose.foundation.text.input.TextFieldState,
    name: androidx.compose.foundation.text.input.TextFieldState,
    looking: Boolean,
    series: Int?,
    pinned: Boolean,
    host: String,
    sending: Boolean,
    problem: String?,
    onLook: () -> Unit,
    onSend: () -> Unit,
    onTyped: () -> Unit,
    onBack: () -> Unit,
    onScan: () -> Unit,
) {
    val text = typed.text.toString()
    val valid = Link.read(text) != null
    val found = series != null
    // The first thing typed clears what the last attempt said, and the found library with it: the
    // address is another one now.
    // Not when the page opens: what was said before anything was typed (a device the server unlinked) stays said.
    var seen by remember { mutableStateOf(text) }
    LaunchedEffect(text) { if (text != seen) { seen = text; onTyped() } }

    Column(Modifier.fillMaxSize()) {
        LeafBar(onBack)
        Column(
            Modifier.verticalScroll(rememberScrollState()).navigationBarsPadding().padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            Spacer(8)
            AnimatedVisibility(!found, enter = fadeIn(), exit = fadeOut(tween(160)) + shrinkVertically(tween(260))) {
                Glyph(R.drawable.ic_cloud_off, Leaf.colors.accent, 34.dp)
            }
            Text(Words.NONE_LINKED, style = Leaf.type.title30, color = Leaf.colors.ink)
            AnimatedVisibility(!found, enter = fadeIn(), exit = fadeOut(tween(160)) + shrinkVertically(tween(260))) {
                Text(Words.LINK_INTRO, style = Leaf.type.body14, color = Leaf.colors.inkSoft)
            }
            Card {
                LeafField(
                    Words.LINK_FIELD, typed, Words.LINK_PLACEHOLDER, KeyboardType.Uri,
                    enabled = !looking && !found && !sending,
                )
                Reveal(looking) { Looking() }
                Reveal(found) { Found(host, pinned, series ?: 0) }
                Reveal(problem != null) { Sentence(problem.orEmpty()) }
                Reveal(!looking && !found && text.isNotBlank() && !valid && problem == null) { Sentence(Words.NOT_A_LINK, alarming = false) }
                Reveal(found) {
                    LeafField(Words.DEVICE_NAME_FIELD, name, "", KeyboardType.Text, enabled = !sending, help = Words.DEVICE_NAME_HELP)
                }
                if (found) {
                    LeafButton(if (sending) Words.LINKING else Words.LINK_TO_THIS, enabled = !sending && name.text.isNotBlank(), onClick = onSend)
                } else {
                    LeafButton(Words.LOOK, enabled = valid && !looking, onClick = onLook)
                }
            }
            Reveal(!looking && !sending) {
                LeafButton(Words.SCAN_CARD, enabled = true, filled = false, icon = R.drawable.ic_qr_code_scanner, onClick = onScan)
            }
        }
    }
}

/** A piece of the card that unfolds when it is wanted, so that nothing jumps. */
@Composable
private fun Reveal(visible: Boolean, content: @Composable () -> Unit) {
    AnimatedVisibility(
        visible,
        enter = fadeIn(tween(260, delayMillis = 80)) + expandVertically(tween(320, easing = FastOutSlowInEasing)),
        exit = fadeOut(tween(140)) + shrinkVertically(tween(240)),
    ) { Column { content() } }
}

@Composable
private fun Looking() {
    Column(
        Modifier.fillMaxWidth().background(Leaf.colors.onPaper, RoundedCornerShape(10.dp)).padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        Text(Words.LOOKING, style = Leaf.type.body13, color = Leaf.colors.ink)
        LinearProgressIndicator(
            Modifier.fillMaxWidth(), color = Leaf.colors.accent, trackColor = Color.Transparent,
        )
    }
}

@Composable
private fun Found(host: String, pinned: Boolean, series: Int) {
    Row(
        Modifier.fillMaxWidth().background(Leaf.colors.accentWash, RoundedCornerShape(10.dp)).padding(14.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Glyph(R.drawable.ic_check_circle, Leaf.colors.accent, 22.dp)
        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(Words.found(host), style = Leaf.type.label14, color = Leaf.colors.ink)
            Text(Words.foundDetail(pinned, series), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
        }
    }
}

@Composable
private fun Sentence(text: String, alarming: Boolean = true) {
    Row(
        Modifier.fillMaxWidth()
            .background(if (alarming) Leaf.colors.alertWash else Leaf.colors.onPaper, RoundedCornerShape(10.dp))
            .padding(14.dp),
        horizontalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        if (alarming) Glyph(R.drawable.ic_error, Leaf.colors.alert, 20.dp)
        Text(text, style = Leaf.type.body13, color = Leaf.colors.ink)
    }
}
