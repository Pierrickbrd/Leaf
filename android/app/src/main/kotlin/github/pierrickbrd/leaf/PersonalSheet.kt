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
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.ClipEntry
import androidx.compose.ui.platform.LocalClipboard
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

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
    val scope = rememberCoroutineScope()
    var step by remember { mutableStateOf(if (library.state == LibraryState.Absent) Step.Create else Step.Entry) }
    var busy by remember { mutableStateOf(false) }
    var said by remember { mutableStateOf<String?>(null) }
    var key by remember { mutableStateOf("") }
    // Where the key goes on from once it has been written down: the library it opens.
    var opened by remember { mutableStateOf(library) }
    val password = rememberTextFieldState()
    val again = rememberTextFieldState()
    val typedKey = rememberTextFieldState()
    var color by remember { mutableStateOf(Palettes.all.first().id) }
    val clipboard = LocalClipboard.current
    val context = androidx.compose.ui.platform.LocalContext.current
    val fingerprint = remember { Fingerprint(context) }
    val owner = library.id.removePrefix("personal:")
    var fingerprintOwner by remember { mutableStateOf(fingerprint.owner) }
    val canFingerprint = remember { fingerprint.available() }
    // Asked for with the password: it is sealed once the password is known to be the right one.
    var useFingerprint by remember { mutableStateOf(false) }

    fun say(result: Entered): Boolean = when (result) {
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
            val result = withContext(Dispatchers.IO) { work() }
            busy = false
            if (say(result)) then(result)
        }
    }

    androidx.compose.runtime.LaunchedEffect(autoPassword) {
        if (autoPassword != null) {
            run({ Libraries.unlock(api, autoPassword).also { if (it == Entered.WrongSecret) fingerprint.clear() } }) { onEnter(library) }
        }
    }

    Text(Words.PERSONAL_TITLE, style = Leaf.type.title20, color = Leaf.colors.ink)
    Column(
        Modifier.heightIn(max = 460.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        when (step) {
            Step.Entry -> when {
                library.state == LibraryState.Suspended -> InfoNote(Words.PERSONAL_SUSPENDED)
                active -> InfoNote(Words.PERSONAL_OPEN_NOTE)
                else -> {
                    if (busy) InfoNote(Words.PERSONAL_OPENING_NOTE)
                    LeafField("", password, Words.PERSONAL_PASSWORD, KeyboardType.Password, secret = true)
                    if (canFingerprint && fingerprintOwner != owner) {
                        SwitchRow(Words.FINGERPRINT_USE, useFingerprint) { useFingerprint = it }
                        val other = profiles.firstOrNull { it.id == fingerprintOwner }?.name
                        Text(
                            if (other != null) Words.fingerprintTaken(other) else Words.FINGERPRINT_NOTE,
                            style = Leaf.type.body12, color = Leaf.colors.inkSoft,
                        )
                    }
                    // Links, not buttons: the way out of a forgotten password and of the fingerprint are rare.
                    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                        TextLink(Words.PERSONAL_FORGOTTEN, !busy) {
                            said = null
                            password.edit { replace(0, length, "") }
                            step = Step.Recover
                        }
                        if (fingerprintOwner == owner) TextLink(Words.FINGERPRINT_STOP, !busy) { fingerprint.clear(); fingerprintOwner = null }
                    }
                }
            }
            Step.Create -> {
                InfoNote(Words.PERSONAL_CREATE_NOTE)
                LeafField(Words.PERSONAL_PASSWORD, password, "", KeyboardType.Password, help = Words.PERSONAL_PASSWORD_HELP, secret = true)
                LeafField(Words.PERSONAL_PASSWORD_AGAIN, again, "", KeyboardType.Password, secret = true)
                FormSection(Words.FIELD_COLOR)
                PalettePicker(color) { color = it }
                Text(Palettes.of(color)?.let { Words.paletteName(it.id) }.orEmpty(), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
            }
            Step.Key -> {
                InfoNote(Words.PERSONAL_KEY_NOTE)
                Text(
                    key, style = Leaf.type.label15, color = Leaf.colors.ink,
                    modifier = Modifier.fillMaxWidth().background(Leaf.colors.paper, RoundedCornerShape(12.dp))
                        .border(1.dp, Leaf.colors.rule, RoundedCornerShape(12.dp)).padding(14.dp),
                )
            }
            Step.Recover -> {
                InfoNote(Words.PERSONAL_RECOVER_NOTE)
                LeafField(Words.PERSONAL_RECOVERY_KEY, typedKey, "", KeyboardType.Ascii)
                LeafField(Words.PERSONAL_NEW_PASSWORD, password, "", KeyboardType.Password, help = Words.PERSONAL_PASSWORD_HELP, secret = true)
            }
        }
        said?.let { FieldError(it) }
    }

    when (step) {
        Step.Entry -> when {
            library.state == LibraryState.Suspended -> LeafButton(Words.CLOSE, enabled = true, filled = false, onClick = onClose)
            active -> {
                LeafButton(Words.PERSONAL_LEAVE, enabled = !busy) {
                    run({ Libraries.lock(api) }) { onLeave() }
                }
                LeafButton(Words.CANCEL, enabled = !busy, filled = false, onClick = onClose)
            }
            else -> {
                if (canFingerprint && fingerprintOwner == owner) {
                    LeafButton(Words.FINGERPRINT_OPEN, enabled = !busy) {
                        said = null
                        fingerprint.open(
                            context, Words.FINGERPRINT_TITLE, Words.CANCEL,
                            failed = { said = Words.FINGERPRINT_FAILED; fingerprintOwner = fingerprint.owner },
                        ) { saved ->
                            // A password changed since is the one wrong answer worth forgetting the copy for.
                            run({ Libraries.unlock(api, saved).also { if (it == Entered.WrongSecret) fingerprint.clear() } }) { onEnter(library) }
                        }
                    }
                }
                LeafButton(if (busy) Words.PERSONAL_OPENING else Words.PERSONAL_OPEN, enabled = !busy && password.text.isNotEmpty(), filled = !(canFingerprint && fingerprintOwner == owner)) {
                    val typed = password.text.toString()
                    run({ Libraries.unlock(api, typed) }) {
                        if (useFingerprint && canFingerprint) {
                            fingerprint.enable(context, owner, typed, Words.FINGERPRINT_TITLE, Words.CANCEL) { _ ->
                                fingerprintOwner = fingerprint.owner
                                onEnter(library)
                            }
                        } else onEnter(library)
                    }
                }

            }
        }
        Step.Create -> {
            val typed = password.text.toString()
            LeafButton(Words.PERSONAL_CREATE, enabled = !busy && typed.length >= 8 && typed == again.text.toString()) {
                run({ Libraries.create(api, typed, color) }) {
                    key = (it as? Entered.Made)?.recoveryKey.orEmpty()
                    opened = library.copy(state = LibraryState.Open, color = color)
                    step = Step.Key
                }
            }
            if (typed.isNotEmpty() && again.text.isNotEmpty() && typed != again.text.toString()) FieldError(Words.PERSONAL_PASSWORDS_DIFFER)
            LeafButton(Words.CANCEL, enabled = !busy, filled = false, onClick = onClose)
        }
        Step.Key -> {
            LeafButton(Words.PERSONAL_COPY_KEY, enabled = true, filled = false) { scope.launch { clipboard.setClipEntry(ClipEntry(android.content.ClipData.newPlainText("", key))) } }
            LeafButton(Words.PERSONAL_KEY_WRITTEN, enabled = true) { onEnter(opened) }
        }
        Step.Recover -> {
            LeafButton(Words.PERSONAL_RECOVER, enabled = !busy && typedKey.text.isNotBlank() && password.text.length >= 8) {
                run({ Libraries.recover(api, typedKey.text.toString().trim(), password.text.toString()) }) {
                    key = (it as? Entered.Made)?.recoveryKey.orEmpty()
                    opened = library.copy(state = LibraryState.Open)
                    step = Step.Key
                }
            }
            LeafButton(Words.CANCEL, enabled = !busy, filled = false) { said = null; step = Step.Entry }
        }
    }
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
fun PalettePicker(chosen: String?, onPick: (String) -> Unit) {
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Palettes.all.forEach { p ->
            val tint = if (Leaf.colors.dark) p.dark.accent else p.light.accent
            androidx.compose.foundation.layout.Box(
                Modifier.size(34.dp)
                    .border(2.dp, if (p.id == chosen) Leaf.colors.ink else Color.Transparent, CircleShape)
                    .padding(4.dp).background(tint, CircleShape).clickable { onPick(p.id) },
            )
        }
    }
}
