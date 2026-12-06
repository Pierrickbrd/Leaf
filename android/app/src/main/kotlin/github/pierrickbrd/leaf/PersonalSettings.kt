package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.text.input.rememberTextFieldState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * What the settings need of the shell to act on the personal library: where it stands, whether this
 * device is reading it, and the ways to tell the shell that it left, changed colour or changed.
 */
class PersonalControls(
    val library: Library?,
    val reading: Boolean,
    /** Opens the shell's own sheet, which creates the library when there is none. */
    val onOpen: () -> Unit,
    /** The device is out of the library: the common one is shown again. */
    val onLeave: () -> Unit,
    /** The colour the library wears now, for whatever is drawn in it. */
    val onColour: (String) -> Unit,
    /** Something about the library changed on the server: its state and colour are asked again. */
    val onChanged: () -> Unit,
)

internal enum class Face { None, Password, Colour, Delete }

/** What the personal library's lines and sheets share: the sheet being shown and what is typed in it. */
@Stable
internal class PersonalUi {
    var face by mutableStateOf(Face.None)
    /** Kept while the sheet slides away, so that it leaves with its content. */
    var shown by mutableStateOf(Face.Password)
    var busy by mutableStateOf(false)
    var said by mutableStateOf<String?>(null)
    val current = TextFieldState()
    val next = TextFieldState()
    val again = TextFieldState()

    fun open(to: Face) { face = to; shown = to }

    fun close() {
        face = Face.None
        said = null
        for (field in listOf(current, next, again)) field.edit { replace(0, length, "") }
    }
}

@Composable
internal fun rememberPersonalUi() = remember { PersonalUi() }

/** Runs a call of the personal library off the main thread, and says what a refusal means. */
private fun PersonalUi.run(scope: kotlinx.coroutines.CoroutineScope, api: Api, work: () -> Entered, done: () -> Unit) {
    busy = true
    said = null
    scope.launch {
        val result = withContext(Dispatchers.IO) { work() }
        busy = false
        when (result) {
            Entered.WrongSecret -> said = Words.PERSONAL_WRONG_PASSWORD
            Entered.TooShort -> said = Words.PERSONAL_PASSWORD_SHORT
            is Entered.TooMany -> said = Words.tooManyCodes(result.seconds)
            is Entered.Failed -> said = Words.personalFailed((result.reply as? Reply.Answered)?.status, api.lastFailure)
            else -> done()
        }
    }
}

/**
 * « Ma bibliothèque perso » of the settings, as the desktop's card has it: whether it exists and is
 * open, the colour it wears, and what is done to it — lock it, change its password, make it, erase
 * it. Not drawn for a profile that cannot have one. Erasing is the principal's alone, because the
 * server refuses it to anyone else and a command that cannot work is not offered.
 */
@Composable
internal fun PersonalGroup(api: Api, seating: Seating, control: PersonalControls, ui: PersonalUi) {
    val library = control.library ?: return
    val principal = seating.current?.kind == Kind.Principal
    val scope = rememberCoroutineScope()
    val exists = library.state != LibraryState.Absent
    Group(Words.PERSONAL_TITLE) {
        SettingRow(
            Words.PERSONAL_STATE, R.drawable.ic_lock, stateWord(library.state), chevron = false,
            note = if (exists) Words.PERSONAL_LOCK_AFTER_IDLE else null,
        )
        if (control.reading) {
            SettingRow(Words.PERSONAL_LOCK_NOW, R.drawable.ic_lock_open, null, chevron = false, enabled = !ui.busy, onClick = {
                ui.run(scope, api, { Libraries.lock(api) }) { control.onLeave(); control.onChanged() }
            })
        }
        if (exists) {
            SettingRow(Words.PERSONAL_COLOUR, R.drawable.ic_palette, Palettes.of(library.color ?: "")?.let { Words.paletteName(it.id) }, onClick = { ui.open(Face.Colour) })
            SettingRow(Words.PERSONAL_CHANGE_TITLE, R.drawable.ic_edit, null, onClick = { ui.open(Face.Password) })
        } else {
            SettingRow(Words.PERSONAL_CREATE_LINE, R.drawable.ic_add, null, onClick = control.onOpen)
        }
        if (exists && principal) {
            SettingRow(Words.PERSONAL_DELETE_LINE, R.drawable.ic_delete, null, chevron = false, alert = true, onClick = { ui.open(Face.Delete) })
        }
    }
}

/** The sheets of [PersonalGroup]: the password, the colour, the erasing. */
@Composable
internal fun BoxScope.PersonalSheets(api: Api, seating: Seating, control: PersonalControls, ui: PersonalUi) {
    val library = control.library
    val profile = seating.current?.id
    val scope = rememberCoroutineScope()
    LeafSheet(ui.face != Face.None && library != null && profile != null, onClose = { if (!ui.busy) ui.close() }) {
        if (library == null || profile == null) return@LeafSheet
        when (ui.shown) {
            Face.Password -> {
                Text(Words.PERSONAL_CHANGE_TITLE, style = Leaf.type.title20, color = Leaf.colors.ink)
                LeafField(Words.PERSONAL_CURRENT_PASSWORD, ui.current, "", KeyboardType.Password, secret = true)
                LeafField(Words.PERSONAL_NEW_PASSWORD, ui.next, "", KeyboardType.Password, help = Words.PERSONAL_PASSWORD_HELP, secret = true)
                LeafField(Words.PERSONAL_PASSWORD_AGAIN, ui.again, "", KeyboardType.Password, secret = true)
                if (ui.again.text.isNotEmpty() && ui.next.text.toString() != ui.again.text.toString()) FieldError(Words.PERSONAL_PASSWORDS_DIFFER)
                ui.said?.let { FieldError(it) }
                LeafButton(
                    Words.PERSONAL_CHANGE,
                    enabled = !ui.busy && ui.current.text.isNotEmpty() && ui.next.text.length >= 8 && ui.next.text.toString() == ui.again.text.toString(),
                ) {
                    ui.run(scope, api, { Libraries.changePassword(api, ui.current.text.toString(), ui.next.text.toString()) }) { ui.close(); control.onChanged() }
                }
                LeafButton(Words.CANCEL, enabled = !ui.busy, filled = false) { ui.close() }
            }
            Face.Colour -> {
                Text(Words.PERSONAL_COLOUR, style = Leaf.type.title20, color = Leaf.colors.ink)
                PalettePicker(library.color) { picked ->
                    ui.run(scope, api, { Libraries.chooseColor(api, picked) }) {
                        // Drawn at once where the library is being read, and the shell asks again for the rest.
                        if (control.reading) control.onColour(picked)
                        control.onChanged()
                        ui.close()
                    }
                }
                Text(Palettes.of(library.color ?: "")?.let { Words.paletteName(it.id) }.orEmpty(), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                ui.said?.let { FieldError(it) }
                LeafButton(Words.CLOSE, enabled = !ui.busy, filled = false) { ui.close() }
            }
            Face.Delete -> {
                Text(Words.PERSONAL_DELETE_TITLE, style = Leaf.type.title20, color = Leaf.colors.ink)
                InfoNote(Words.PERSONAL_DELETE_BODY)
                ui.said?.let { FieldError(it) }
                LeafButton(Words.CANCEL, enabled = !ui.busy) { ui.close() }
                // The one that cannot be undone is the quiet one: not the button the thumb lands on.
                LeafButton(Words.PERSONAL_DELETE, enabled = !ui.busy, filled = false) {
                    ui.run(scope, api, { Libraries.delete(api, profile) }) {
                        if (control.reading) control.onLeave()
                        control.onChanged()
                        ui.close()
                    }
                }
            }
            Face.None -> Unit
        }
    }
}

private fun stateWord(state: LibraryState) = when (state) {
    LibraryState.Open -> Words.PERSONAL_STATE_OPEN
    LibraryState.Absent -> Words.PERSONAL_STATE_ABSENT
    LibraryState.Suspended -> Words.PERSONAL_STATE_SUSPENDED
    else -> Words.PERSONAL_STATE_LOCKED
}
