package github.pierrickbrd.leaf

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.ClipEntry
import androidx.compose.ui.platform.LocalClipboard
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** What the line of the recovery code shares with its sheet: the code typed, the one drawn, and the refusal. */
@Stable
internal class RecoveryUi {
    var open by mutableStateOf(false)
    var busy by mutableStateOf(false)
    var said by mutableStateOf<String?>(null)
    /** The recovery code drawn, shown this once. */
    var drawn by mutableStateOf<String?>(null)
    val current = TextFieldState()

    fun close() {
        open = false
        said = null
        drawn = null
        current.edit { replace(0, length, "") }
    }
}

@Composable
internal fun rememberRecoveryUi() = remember { RecoveryUi() }

/** What a refusal of the code's calls says, in the person's words. */
internal fun sayRecovered(result: Recovered, api: Api, wrong: String): String? = when (result) {
    is Recovered.Drawn -> null
    Recovered.Wrong -> wrong
    Recovered.Invalid -> Words.RECOVERY_CODES_DIFFER
    Recovered.NoCode -> Words.RECOVERY_NO_CODE
    is Recovered.TooMany -> Words.tooManyCodes(result.seconds)
    is Recovered.Failed -> Words.personalFailed((result.reply as? Reply.Answered)?.status, api.lastFailure)
}

/**
 * « Votre code de secours » of the settings: for the principal who has a code, the one place a new
 * recovery code can be drawn, since the server shows each only once.
 */
@Composable
internal fun RecoveryGroup(seating: Seating, ui: RecoveryUi) {
    if (seating.current?.kind != Kind.Principal || seating.code == "none") return
    Group(Words.RECOVERY_TITLE) {
        SettingRow(Words.RECOVERY_REDRAW, R.drawable.ic_key, null, note = Words.RECOVERY_REDRAW_NOTE, onClick = { ui.open = true })
    }
    Text(Words.RECOVERY_EXPLAINED, style = Leaf.type.body12, color = Leaf.colors.inkFaint, modifier = Modifier.padding(horizontal = 24.dp))
}

@Composable
internal fun BoxScope.RecoverySheet(api: Api, ui: RecoveryUi) {
    val scope = rememberCoroutineScope()
    LeafSheet(ui.open, onClose = { if (!ui.busy) ui.close() }) {
        val drawn = ui.drawn
        Text(Words.RECOVERY_TITLE, style = Leaf.type.title20, color = Leaf.colors.ink)
        if (drawn != null) {
            RecoveryShown(drawn)
            LeafButton(Words.RECOVERY_NOTED, enabled = true) { ui.close() }
        } else {
            InfoNote(Words.RECOVERY_CURRENT_ASKED)
            LeafField(Words.RECOVERY_CURRENT_CODE, ui.current, "", KeyboardType.NumberPassword, secret = true)
            ui.said?.let { FieldError(it) }
            LeafButton(Words.RECOVERY_REDRAW, enabled = !ui.busy && ui.current.text.length >= CODE_MIN) {
                ui.busy = true
                ui.said = null
                scope.launch {
                    val result = withContext(Dispatchers.IO) { Profiles.drawRecovery(api, ui.current.text.toString()) }
                    ui.busy = false
                    if (result is Recovered.Drawn) {
                        ui.current.edit { replace(0, length, "") }
                        ui.drawn = result.code
                    } else ui.said = sayRecovered(result, api, Words.RECOVERY_WRONG_CURRENT)
                }
            }
            LeafButton(Words.CANCEL, enabled = !ui.busy, filled = false) { ui.close() }
        }
    }
}

/** The recovery code, as the server drew it, with the way to copy it: shown this once. */
@Composable
internal fun ColumnScope.RecoveryShown(code: String) {
    val clipboard = LocalClipboard.current
    val scope = rememberCoroutineScope()
    InfoNote(Words.RECOVERY_SHOWN)
    Text(
        code, style = Leaf.type.label15, color = Leaf.colors.ink,
        modifier = Modifier.fillMaxWidth().background(Leaf.colors.paper, RoundedCornerShape(12.dp))
            .border(1.dp, Leaf.colors.rule, RoundedCornerShape(12.dp)).padding(14.dp),
    )
    LeafButton(Words.RECOVERY_COPY, enabled = true, filled = false) {
        scope.launch { clipboard.setClipEntry(ClipEntry(android.content.ClipData.newPlainText("", code))) }
    }
}

/**
 * « Code oublié ? » of the sheet that asks the code: the recovery code, and a new code typed twice.
 * Whatever device it is done from — a forgotten code is found out on the screen that asks who reads.
 */
@Composable
internal fun ColumnScope.CodeRecover(api: Api, onDone: () -> Unit, onBack: () -> Unit) {
    val scope = rememberCoroutineScope()
    val recovery = remember { TextFieldState() }
    val first = remember { TextFieldState() }
    val second = remember { TextFieldState() }
    var busy by remember { mutableStateOf(false) }
    var said by remember { mutableStateOf<String?>(null) }
    var next by remember { mutableStateOf<String?>(null) }
    Text(Words.RECOVERY_FORGOT, style = Leaf.type.title20, color = Leaf.colors.ink)
    val shown = next
    if (shown != null) {
        RecoveryShown(shown)
        LeafButton(Words.RECOVERY_NOTED, enabled = true, onClick = onDone)
        return
    }
    InfoNote(Words.RECOVERY_RECOVER_NOTE)
    LeafField(Words.RECOVERY_FIELD, recovery, "", KeyboardType.Ascii)
    LeafField(Words.RECOVERY_NEW_CODE, first, "", KeyboardType.NumberPassword, secret = true)
    LeafField(Words.RECOVERY_NEW_CODE_AGAIN, second, "", KeyboardType.NumberPassword, secret = true)
    said?.let { FieldError(it) }
    Text(Words.RECOVERY_NO_COMMAND, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
    Text(Words.RECOVERY_COMMAND, style = Leaf.type.body12, color = Leaf.colors.ink)
    LeafButton(
        Words.RECOVERY_REPLACE,
        enabled = !busy && recovery.text.isNotBlank() && first.text.length >= CODE_MIN && second.text.isNotEmpty(),
    ) {
        busy = true
        said = null
        scope.launch {
            val result = withContext(Dispatchers.IO) {
                Profiles.recover(api, recovery.text.toString().trim(), first.text.toString(), second.text.toString())
            }
            busy = false
            if (result is Recovered.Drawn) next = result.code else said = sayRecovered(result, api, Words.RECOVERY_WRONG)
        }
    }
    LeafButton(Words.CANCEL, enabled = !busy, filled = false, onClick = onBack)
}
