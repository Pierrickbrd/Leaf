package github.pierrickbrd.leaf

import androidx.compose.runtime.setValue
import androidx.compose.runtime.getValue
import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.asPaddingValues
import androidx.compose.foundation.layout.statusBars
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.input.rememberTextFieldState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.ui.platform.LocalSoftwareKeyboardController
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * « Qui lit ? », as the mockup draws it (section 7 of the Téléphone page): the profiles as tiles,
 * a switch to keep the choice on this device, and a sheet that asks the code where the library
 * asks it. What is asked, and when, is the server's table — `Seating.needsCode` is its mirror —
 * and every refusal it gives is shown, never guessed past.
 */
@Composable
fun WhoReads(api: Api, seating: Seating, onSeated: (Seating) -> Unit, onAdd: () -> Unit, onClose: () -> Unit) {
    val scope = rememberCoroutineScope()
    val form = remember { WhoForm(api, seating, scope) }
    androidx.compose.runtime.SideEffect { form.seating = seating }

    BackHandler(form.asking != null) { form.asking = null }
    BackHandler(form.asking == null && form.leavable) { onClose() }

    Box(Modifier.fillMaxSize().background(Leaf.colors.paper)) {
        val dim by animateFloatAsState(if (form.asking != null) 0.38f else 1f, tween(260), label = "dim")
        Column(Modifier.fillMaxSize().alpha(dim)) {
            WhoReadsBar(form, onClose)
            Column(
                Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 8.dp),
                verticalArrangement = Arrangement.spacedBy(28.dp),
            ) {
                ProfileTiles(form, onAdd) { form.choose(it, onSeated, onClose) }
                form.said?.let { Text(it, style = Leaf.type.body13, color = Leaf.colors.alert) }
            }
            Column(
                Modifier.fillMaxWidth().navigationBarsPadding().padding(16.dp),
                verticalArrangement = Arrangement.spacedBy(14.dp),
            ) {
                if (!form.seating.locked) {
                    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                        Text(Words.KEEP_ON_DEVICE, style = Leaf.type.body14, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
                        LeafSwitch(form.keep) { form.keep = it }
                    }
                }
                if (form.leavable) LeafButton(Words.BACK_TO_SHELF, enabled = !form.busy, filled = false, onClick = onClose)
            }
        }

        LeafSheet(form.asking != null, onClose = { form.asking = null; form.forgot = false }) {
            if (form.forgot) CodeRecover(api, onDone = { form.forgot = false; form.wrong = false }, onBack = { form.forgot = false }) else CodeAsk(
                wrong = form.wrong, busy = form.busy, said = form.said,
                onChange = { form.wrong = false; form.said = null },
                onCancel = { form.asking = null },
                onValidate = { code -> form.asking?.let { form.seat(it, code, onSeated) } },
                onForgot = { form.forgot = true },
            )
        }
    }
}

/** What the page holds while a profile is being chosen: the switch, the profile a code is asked for, and what was said. */
private class WhoForm(val api: Api, seating: Seating, val scope: kotlinx.coroutines.CoroutineScope) {
    var seating by mutableStateOf(seating)
    // What the device already does: coming back to this page finds the switch as it was left.
    var keep by mutableStateOf(seating.kept)
    var asking by mutableStateOf<Profile?>(null)
    var wrong by mutableStateOf(false)
    var forgot by mutableStateOf(false)
    var said by mutableStateOf<String?>(null)
    var busy by mutableStateOf(false)
    val closable get() = !seating.locked && !seating.choosing
    val leavable get() = !seating.choosing

    private fun keeps(target: Profile) = keep && target.kind != Kind.Restricted

    fun seat(target: Profile, code: String?, onSeated: (Seating) -> Unit) {
        busy = true
        said = null
        scope.launch {
            val result = withContext(Dispatchers.IO) { Profiles.switch(api, target.id, code, keeps(target)) }
            busy = false
            when (result) {
                is Switched.Seated -> { asking = null; onSeated(result.seating) }
                Switched.WrongCode -> { wrong = true; if (code == null) asking = target }
                is Switched.TooManyCodes -> said = Words.tooManyCodes(result.seconds)
                is Switched.Failed -> said = Words.SERVER_UNREACHABLE
            }
        }
    }

    fun choose(target: Profile, onSeated: (Seating) -> Unit, onClose: () -> Unit) {
        if (busy) return
        val stays = target.kind != Kind.Principal || !seating.needsCode(target)
        if (target.id == seating.current?.id && leavable && stays) {
            // The current profile again, but the switch was turned (on or off): that is a choice to
            // send, not a page to leave.
            if (keeps(target) || (keep != seating.kept && target.kind != Kind.Restricted)) seat(target, null, onSeated) else onClose()
            return
        }
        if (seating.needsCode(target)) {
            wrong = false
            asking = target
            return
        }
        seat(target, null, onSeated)
    }
}

@Composable
private fun WhoReadsBar(form: WhoForm, onClose: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().statusBarPadding().padding(start = 16.dp, end = 8.dp).height(64.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(Words.WHO_READS, style = Leaf.type.title30, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
        if (form.closable) {
            Box(Modifier.size(48.dp).clickable(onClick = onClose), contentAlignment = Alignment.Center) {
                Glyph(R.drawable.ic_close, Leaf.colors.inkSoft, 24.dp)
            }
        }
    }
}

/** The profiles two by two, and « Ajouter » as a tile like the others, last in the grid: null stands for it. */
@Composable
private fun ProfileTiles(form: WhoForm, onAdd: () -> Unit, onChoose: (Profile) -> Unit) {
    val tiles: List<Profile?> = form.seating.profiles + if (form.closable) listOf(null) else emptyList()
    tiles.chunked(2).forEach { pair ->
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            pair.forEach { profile ->
                if (profile == null) AddTile(Modifier.weight(1f), onAdd)
                else Tile(profile, form.seating.current?.id == profile.id, Modifier.weight(1f)) { onChoose(profile) }
            }
            if (pair.size == 1) Box(Modifier.weight(1f))
        }
    }
}

@Composable
private fun Modifier.statusBarPadding(): Modifier =
    this.padding(top = WindowInsets.statusBars
        .asPaddingValues().calculateTopPadding())

/** The way to a new profile: a dashed-looking plus where the faces are. */
@Composable
private fun AddTile(modifier: Modifier, onClick: () -> Unit) {
    val (press, _) = pressable(onClick)
    Column(modifier.then(press), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Box(
            Modifier.size(92.dp).background(Leaf.colors.surface, RoundedCornerShape(12.dp))
                .border(1.dp, Leaf.colors.rule, RoundedCornerShape(12.dp)),
            contentAlignment = Alignment.Center,
        ) { Glyph(R.drawable.ic_add, Leaf.colors.inkSoft, 32.dp) }
        Text(Words.ADD_PROFILE, style = Leaf.type.label15, color = Leaf.colors.ink)
    }
}

@Composable
private fun Tile(profile: Profile, current: Boolean, modifier: Modifier, onClick: () -> Unit) {
    val (press, _) = pressable(onClick)
    Column(modifier.then(press), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        // A tile is a face, not a button: a fixed 92 dp square, centred in its column, so that the
        // air around it stays part of the page whatever the width of the phone.
        Box(Modifier.size(92.dp)) {
            Box(
                Modifier.fillMaxSize().background(Profiles.tint(profile.color, Leaf.colors.dark), RoundedCornerShape(12.dp)),
                contentAlignment = Alignment.Center,
            ) {
                Text(profile.name.take(1).uppercase(), style = Leaf.type.title30, color = Leaf.colors.onAccent)
            }
            val badge = when (profile.kind) {
                Kind.Principal -> R.drawable.ic_crown
                Kind.Restricted -> R.drawable.ic_lock
                Kind.Reader -> null
            }
            if (badge != null) {
                Box(
                    // A hairline, mostly transparent white keeps the badge apart from the page and the tile's edge.
                    Modifier.align(Alignment.BottomEnd).offset(8.dp, 8.dp).size(32.dp).background(Leaf.colors.surface, CircleShape)
                        .border(0.5.dp, Color.White.copy(alpha = 0.4f), CircleShape),
                    contentAlignment = Alignment.Center,
                ) { Glyph(badge, Leaf.colors.ink, 16.dp) }
            }
        }
        Text(profile.name, style = Leaf.type.label15, color = Leaf.colors.ink, textAlign = TextAlign.Center, maxLines = 1)
        val note = Words.profileNote(profile, current)
        if (note.isNotEmpty()) Text(note, style = Leaf.type.body12, color = Leaf.colors.inkSoft, textAlign = TextAlign.Center)
    }
}

/** What « Qui lit ? » puts in a sheet to ask the code: the words, the field, the buttons. */
@Composable
private fun ColumnScope.CodeAsk(
    wrong: Boolean, busy: Boolean, said: String?,
    onChange: () -> Unit, onCancel: () -> Unit, onValidate: (String) -> Unit, onForgot: () -> Unit,
) {
    val field = rememberTextFieldState()
    val keyboard = LocalSoftwareKeyboardController.current
    val typed = field.text.toString()
    LaunchedEffect(typed) { onChange() }
    Text(Words.SWITCH_NEEDS_CODE, style = Leaf.type.title20, color = Leaf.colors.ink)
    Text(Words.enterCode(CODE_MIN, CODE_MAX), style = Leaf.type.body13, color = Leaf.colors.inkSoft)
    CodeField(field, wrong, onDone = { if (!busy) onValidate(typed) })
    AnimatedVisibility(wrong || said != null) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
            Glyph(R.drawable.ic_error, Leaf.colors.alert, 18.dp)
            Text(said ?: Words.WRONG_CODE, style = Leaf.type.body13, color = Leaf.colors.alert)
        }
    }
    LeafButton(Words.VALIDATE, enabled = typed.length >= CODE_MIN && !busy) { onValidate(typed) }
    LeafButton(Words.CANCEL, enabled = !busy, filled = false, onClick = { keyboard?.hide(); onCancel() })
    Text(
        Words.RECOVERY_FORGOT, style = Leaf.type.body13.copy(textDecoration = androidx.compose.ui.text.style.TextDecoration.Underline),
        color = Leaf.colors.inkSoft, modifier = Modifier.clickable(enabled = !busy, onClick = onForgot).padding(vertical = 8.dp),
    )
}
