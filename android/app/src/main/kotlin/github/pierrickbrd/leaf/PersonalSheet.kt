package github.pierrickbrd.leaf

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.input.rememberTextFieldState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.ClipEntry
import androidx.compose.ui.platform.LocalClipboard
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.launch

/** What the personal library's sheet is showing: the entry, or one of the ways to get there. */
private enum class Step { Entry, Create, Key, Recover }

/**
 * Everything about the personal library, in one sheet, whichever stands behind it: made first
 * (a password, a colour, then the recovery key, shown this once), opened with its password at
 * every entry, left to come back to the common one, or recovered with its key when the
 * password is forgotten. [onEnter] is told when it is open for this device; [onLeave] when the
 * phone goes back to the common library.
 */
@Composable
fun ColumnScope.PersonalSheet(
    api: Api, library: Library, active: Boolean, profiles: List<Profile>,
    onEnter: (Library) -> Unit, onLeave: () -> Unit, onClose: () -> Unit,
    /** A password the fingerprint has just given: tried at once, so the sheet only shows what happens to it. */
    autoPassword: String? = null,
) {
    val form = rememberPersonalForm(library, api)

    androidx.compose.runtime.LaunchedEffect(autoPassword) {
        if (autoPassword != null) form.unlockWith(autoPassword) { onEnter(library) }
    }

    Text(Words.PERSONAL_TITLE, style = Leaf.type.title20, color = Leaf.colors.ink)
    Column(
        Modifier.heightIn(max = 460.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        when (form.step) {
            Step.Entry -> EntryFields(form, library, active, profiles)
            Step.Create -> CreateFields(form)
            Step.Key -> KeyFields(form)
            Step.Recover -> RecoverFields(form)
        }
        form.said?.let { FieldError(it) }
    }

    when (form.step) {
        Step.Entry -> EntryButtons(form, library, active, onEnter, onLeave, onClose)
        Step.Create -> CreateButtons(form, library, onClose)
        Step.Key -> KeyButtons(form, onEnter)
        Step.Recover -> RecoverButtons(form, library)
    }
}

/** What the sheet holds while it is open: the step it is at, what was typed, what was said, and what is being waited for. */
private class PersonalForm(
    val api: Api, library: Library, val context: android.content.Context, val scope: kotlinx.coroutines.CoroutineScope,
    val password: androidx.compose.foundation.text.input.TextFieldState,
    val again: androidx.compose.foundation.text.input.TextFieldState,
    val typedKey: androidx.compose.foundation.text.input.TextFieldState,
) {
    val fingerprint = Fingerprint(context)
    var step by mutableStateOf(if (library.state == LibraryState.Absent) Step.Create else Step.Entry)
    var busy by mutableStateOf(false)
    var said by mutableStateOf<String?>(null)
    var key by mutableStateOf("")
    // Where the key goes on from once it has been written down: the library it opens.
    var opened by mutableStateOf(library)
    var color by mutableStateOf(Palettes.all.first().id)
    val owner = library.id.removePrefix("personal:")
    var fingerprintOwner by mutableStateOf(fingerprint.owner)
    val canFingerprint = fingerprint.available()
    // Asked for with the password: it is sealed once the password is known to be the right one.
    var useFingerprint by mutableStateOf(false)

    /** Whether the fingerprint on this phone is the one of this library. */
    val fingerprintIsOurs get() = canFingerprint && fingerprintOwner == owner

    private fun say(result: Entered): Boolean = when (result) {
        Entered.WrongSecret -> { said = if (step == Step.Recover) Words.PERSONAL_WRONG_KEY else Words.PERSONAL_WRONG_PASSWORD; false }
        Entered.TooShort -> { said = Words.PERSONAL_PASSWORD_SHORT; false }
        is Entered.TooMany -> { said = Words.tooManyCodes(result.seconds); false }
        is Entered.Failed -> { said = Words.personalFailed((result.reply as? Reply.Answered)?.status, api.lastFailure); false }
        else -> true
    }

    fun run(work: () -> Entered, then: (Entered) -> Unit) {
        busy = true
        said = null
        scope.launch {
            // Interruptible: the wait for a library that takes minutes to open sleeps between its questions, and a
            // sheet closed meanwhile cancels this scope — which stopped nothing, the waiting went on to its end
            // (7 December 2026).
            val result = Libraries.blocking(work)
            busy = false
            if (say(result)) then(result)
        }
    }

    /** A password given by the fingerprint: a wrong one is the one answer worth forgetting the copy for. */
    fun unlockWith(saved: String, then: (Entered) -> Unit) =
        run({ Libraries.unlock(api, saved).also { if (it == Entered.WrongSecret) fingerprint.clear() } }, then)
}

@Composable
private fun rememberPersonalForm(library: Library, api: Api): PersonalForm {
    val scope = rememberCoroutineScope()
    val context = androidx.compose.ui.platform.LocalContext.current
    val password = rememberTextFieldState()
    val again = rememberTextFieldState()
    val typedKey = rememberTextFieldState()
    return remember { PersonalForm(api, library, context, scope, password, again, typedKey) }
}

@Composable
private fun EntryFields(form: PersonalForm, library: Library, active: Boolean, profiles: List<Profile>) {
    when {
        library.state == LibraryState.Suspended -> InfoNote(Words.PERSONAL_SUSPENDED)
        active -> InfoNote(Words.PERSONAL_OPEN_NOTE)
        else -> {
            if (form.busy) InfoNote(Words.PERSONAL_OPENING_NOTE)
            LeafField("", form.password, Words.PERSONAL_PASSWORD, KeyboardType.Password, secret = true)
            if (form.canFingerprint && form.fingerprintOwner != form.owner) {
                SwitchRow(Words.FINGERPRINT_USE, form.useFingerprint) { form.useFingerprint = it }
                val other = profiles.firstOrNull { it.id == form.fingerprintOwner }?.name
                Text(
                    if (other != null) Words.fingerprintTaken(other) else Words.FINGERPRINT_NOTE,
                    style = Leaf.type.body12, color = Leaf.colors.inkSoft,
                )
            }
            // Links, not buttons: the way out of a forgotten password and of the fingerprint are rare.
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                TextLink(Words.PERSONAL_FORGOTTEN, !form.busy) {
                    form.said = null
                    form.password.edit { replace(0, length, "") }
                    form.step = Step.Recover
                }
                if (form.fingerprintOwner == form.owner) TextLink(Words.FINGERPRINT_STOP, !form.busy) { form.fingerprint.clear(); form.fingerprintOwner = null }
            }
        }
    }
}

@Composable
private fun CreateFields(form: PersonalForm) {
    InfoNote(Words.PERSONAL_CREATE_NOTE)
    LeafField(Words.PERSONAL_PASSWORD, form.password, "", KeyboardType.Password, help = Words.PERSONAL_PASSWORD_HELP, secret = true)
    LeafField(Words.PERSONAL_PASSWORD_AGAIN, form.again, "", KeyboardType.Password, secret = true)
    FormSection(Words.FIELD_COLOR)
    PalettePicker(form.color) { form.color = it }
    Text(Words.colourName(form.color).orEmpty(), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
}

@Composable
private fun KeyFields(form: PersonalForm) {
    InfoNote(Words.PERSONAL_KEY_NOTE)
    Text(
        form.key, style = Leaf.type.label15, color = Leaf.colors.ink,
        modifier = Modifier.fillMaxWidth().background(Leaf.colors.paper, RoundedCornerShape(12.dp))
            .border(1.dp, Leaf.colors.rule, RoundedCornerShape(12.dp)).padding(14.dp),
    )
}

@Composable
private fun RecoverFields(form: PersonalForm) {
    InfoNote(Words.PERSONAL_RECOVER_NOTE)
    LeafField(Words.PERSONAL_RECOVERY_KEY, form.typedKey, "", KeyboardType.Ascii)
    LeafField(Words.PERSONAL_NEW_PASSWORD, form.password, "", KeyboardType.Password, help = Words.PERSONAL_PASSWORD_HELP, secret = true)
}

@Composable
private fun EntryButtons(form: PersonalForm, library: Library, active: Boolean, onEnter: (Library) -> Unit, onLeave: () -> Unit, onClose: () -> Unit) {
    when {
        library.state == LibraryState.Suspended -> LeafButton(Words.CLOSE, enabled = true, filled = false, onClick = onClose)
        active -> {
            LeafButton(Words.PERSONAL_LEAVE, enabled = !form.busy) {
                form.run({ Libraries.lock(form.api) }) { onLeave() }
            }
            LeafButton(Words.CANCEL, enabled = !form.busy, filled = false, onClick = onClose)
        }
        else -> {
            if (form.fingerprintIsOurs) {
                LeafButton(Words.FINGERPRINT_OPEN, enabled = !form.busy) {
                    form.said = null
                    form.fingerprint.open(
                        form.context, Words.FINGERPRINT_TITLE, Words.CANCEL,
                        failed = { form.said = Words.FINGERPRINT_FAILED; form.fingerprintOwner = form.fingerprint.owner },
                    ) { saved -> form.unlockWith(saved) { onEnter(library) } }
                }
            }
            LeafButton(if (form.busy) Words.PERSONAL_OPENING else Words.PERSONAL_OPEN, enabled = !form.busy && form.password.text.isNotEmpty(), filled = !form.fingerprintIsOurs) {
                val typed = form.password.text.toString()
                form.run({ Libraries.unlock(form.api, typed) }) {
                    if (form.useFingerprint && form.canFingerprint) {
                        form.fingerprint.enable(form.context, form.owner, typed, Words.FINGERPRINT_TITLE, Words.CANCEL) { _ ->
                            form.fingerprintOwner = form.fingerprint.owner
                            onEnter(library)
                        }
                    } else onEnter(library)
                }
            }
        }
    }
}

@Composable
private fun CreateButtons(form: PersonalForm, library: Library, onClose: () -> Unit) {
    val typed = form.password.text.toString()
    LeafButton(Words.PERSONAL_CREATE, enabled = !form.busy && typed.length >= Libraries.PASSWORD_MIN && typed == form.again.text.toString()) {
        form.run({ Libraries.create(form.api, typed, form.color) }) {
            form.key = (it as? Entered.Made)?.recoveryKey.orEmpty()
            form.opened = library.copy(state = LibraryState.Open, color = form.color)
            form.step = Step.Key
        }
    }
    if (typed.isNotEmpty() && form.again.text.isNotEmpty() && typed != form.again.text.toString()) FieldError(Words.PERSONAL_PASSWORDS_DIFFER)
    LeafButton(Words.CANCEL, enabled = !form.busy, filled = false, onClick = onClose)
}

@Composable
private fun KeyButtons(form: PersonalForm, onEnter: (Library) -> Unit) {
    val clipboard = LocalClipboard.current
    LeafButton(Words.PERSONAL_COPY_KEY, enabled = true, filled = false) { form.scope.launch { clipboard.setClipEntry(ClipEntry(android.content.ClipData.newPlainText("", form.key))) } }
    LeafButton(Words.PERSONAL_KEY_WRITTEN, enabled = true) { onEnter(form.opened) }
}

@Composable
private fun RecoverButtons(form: PersonalForm, library: Library) {
    LeafButton(Words.PERSONAL_RECOVER, enabled = !form.busy && form.typedKey.text.isNotBlank() && form.password.text.length >= Libraries.PASSWORD_MIN) {
        form.run({ Libraries.recover(form.api, form.typedKey.text.toString().trim(), form.password.text.toString()) }) {
            form.key = (it as? Entered.Made)?.recoveryKey.orEmpty()
            form.opened = library.copy(state = LibraryState.Open)
            form.step = Step.Key
        }
    }
    LeafButton(Words.CANCEL, enabled = !form.busy, filled = false) { form.said = null; form.step = Step.Entry }
}

/** A small underlined word that does something: for what is rare, and should not weigh as much as a button. */
@Composable
private fun TextLink(text: String, enabled: Boolean, onClick: () -> Unit) {
    Text(
        text, style = Leaf.type.body13.copy(textDecoration = androidx.compose.ui.text.style.TextDecoration.Underline),
        color = if (enabled) Leaf.colors.inkSoft else Leaf.colors.inkFaint,
        modifier = Modifier.clickable(enabled = enabled, onClick = onClick).padding(vertical = 8.dp),
    )
}

/** The colours a personal library can wear, as circles, the chosen one ringed; its name is the caller's to show. */
@Composable
fun PalettePicker(chosen: String?, enabled: Boolean = true, onPick: (String) -> Unit) {
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Palettes.all.forEach { p ->
            val tint = if (Leaf.colors.dark) p.dark.accent else p.light.accent
            androidx.compose.foundation.layout.Box(
                Modifier.size(34.dp)
                    .border(2.dp, if (p.id == chosen) Leaf.colors.ink else Color.Transparent, CircleShape)
                    .padding(4.dp).background(tint, CircleShape).clickable(enabled = enabled) { onPick(p.id) },
            )
        }
    }
}
