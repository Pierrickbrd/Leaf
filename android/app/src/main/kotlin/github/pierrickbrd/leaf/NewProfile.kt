package github.pierrickbrd.leaf

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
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
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * « Nouveau profil » (section 7b of the mockup). What is asked depends on who adds: the principal
 * chooses a role, rights and an age; a reader adds a plain reader (name and colour), and gives the
 * library's code first where it guards everything (`principalCode`, asked by the caller).
 * Rights are shown but, as the note says, they hold on the desktop only.
 */
@Composable
fun NewProfile(
    api: Api, seating: Seating,
    onMade: (Seating) -> Unit, onBack: () -> Unit,
) {
    val scope = rememberCoroutineScope()
    val name = rememberTextFieldState()
    val code = rememberTextFieldState()
    val again = rememberTextFieldState()
    val libraryCode = rememberTextFieldState()
    val principal = seating.current?.kind == Kind.Principal
    val taken = remember(seating) { seating.profiles.associate { it.color to it.name.take(1).uppercase() } }
    var color by remember { mutableStateOf(Profiles.colors.firstOrNull { it !in taken }) }
    var kind by remember { mutableStateOf(Kind.Reader) }
    val thisMonth = remember { java.time.YearMonth.now() }
    val defaultBirth = remember { thisMonth.minusYears(Profiles.AGE_DEFAULT.toLong()) }
    var bornYear by remember { mutableStateOf(defaultBirth.year) }
    var bornMonth by remember { mutableStateOf(defaultBirth.monthValue) }
    val age = Profiles.ageOf(bornYear, bornMonth, thisMonth)
    val ageFits = age in Profiles.AGE_MIN..Profiles.AGE_MAX
    var canImport by remember { mutableStateOf(false) }
    var canEdit by remember { mutableStateOf(false) }
    var canErase by remember { mutableStateOf(false) }
    var said by remember { mutableStateOf<String?>(null) }
    var nameSaid by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }
    val restricted = principal && kind == Kind.Restricted
    val asksLibraryCode = !principal && seating.code == "everything"
    val makesTheCode = restricted && seating.code == "none"

    BackHandler(onBack = onBack)

    var asking by remember { mutableStateOf(false) }

    fun submit() {
        val chosen = color ?: return
        busy = true; said = null; nameSaid = null
        val draft = Draft(
            name = name.text.toString().trim(), color = chosen, kind = if (restricted) Kind.Restricted else Kind.Reader,
            born = if (restricted) Profiles.born(bornYear, bornMonth) else null, import = canImport, edit = canEdit, erase = canErase,
            code = if (makesTheCode) code.text.toString() else null,
            codeAgain = if (makesTheCode) again.text.toString() else null,
            principalCode = if (asksLibraryCode) libraryCode.text.toString() else null,
        )
        scope.launch {
            val result = withContext(Dispatchers.IO) { Profiles.create(api, draft) }
            if (result is Created.Made) {
                asking = false
                val (fresh, _) = withContext(Dispatchers.IO) { Profiles.list(api) }
                busy = false
                if (fresh != null) onMade(fresh) else onBack()
                return@launch
            }
            busy = false
            if (result is Created.NameTaken || result is Created.BadName || result is Created.ColorTaken) asking = false
            when (result) {
                Created.NameTaken -> nameSaid = Words.NAME_TAKEN_BY_PROFILE
                Created.BadName -> nameSaid = Words.NAME_EMPTY
                Created.ColorTaken -> said = Words.COLOR_TAKEN_BY_PROFILE
                Created.BadCode -> said = Words.badCode(CODE_MIN, CODE_MAX)
                Created.CodesDiffer -> said = Words.CODES_DIFFER
                Created.WrongPrincipalCode -> said = Words.WRONG_CODE
                is Created.TooManyCodes -> said = Words.tooManyCodes(result.seconds)
                else -> said = Words.SERVER_UNREACHABLE
            }
        }
    }

    Box(Modifier.fillMaxSize().background(Leaf.colors.paper)) {
    Column(Modifier.fillMaxSize().imePadding()) {
        LeafBar(onBack, Words.NEW_PROFILE)
        Column(
            Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(20.dp),
        ) {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                FormSection(Words.FIELD_NAME)
                LeafField("", name, "", KeyboardType.Text)
                nameSaid?.let { FieldError(it) }
            }
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                FormSection(Words.FIELD_COLOR)
                ColorGrid(Profiles.colors, color, taken) { color = it }
                Text(Words.TAKEN_COLOR_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
            }
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                FormSection(Words.FIELD_ROLE)
                if (principal) {
                    Segmented(
                        listOf(Kind.Reader to Words.ROLE_READER, Kind.Restricted to Words.ROLE_RESTRICTED),
                        kind,
                    ) { kind = it }
                    Text(Words.ROLE_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                }
                if (restricted) {
                    Text(Words.FIELD_BORN, style = Leaf.type.label13, color = Leaf.colors.ink)
                    Stepper(bornMonth, 1, 12, Words::monthName) { bornMonth = it }
                    Stepper(bornYear, thisMonth.year - Profiles.AGE_MAX, thisMonth.year - Profiles.AGE_MIN, Int::toString) { bornYear = it }
                    Text(
                        if (ageFits) Words.years(age) else Words.BORN_OUT_OF_RANGE,
                        style = Leaf.type.label15, color = if (ageFits) Leaf.colors.ink else Leaf.colors.alert,
                    )
                    Text(Words.AGE_LIMIT_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                }
                if (principal && !restricted) {
                    SwitchRow(Words.RIGHT_IMPORT, canImport) { canImport = it }
                    SwitchRow(Words.RIGHT_EDIT, canEdit) { canEdit = it }
                    SwitchRow(Words.RIGHT_ERASE, canErase) { canErase = it }
                    InfoNote(Words.RIGHTS_NOTE)
                }
            }
            if (asksLibraryCode) {
                Text(Words.ADD_NEEDS_CODE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                LeafField(Words.FIELD_CODE, libraryCode, "", KeyboardType.NumberPassword)
            }
            if (!asking) said?.let { FieldError(it) }
        }
        Box(Modifier.fillMaxWidth().navigationBarsPadding().padding(16.dp)) {
            LeafButton(Words.CREATE, enabled = !busy && color != null && name.text.isNotBlank() && (!restricted || ageFits)) {
                if (makesTheCode) { said = null; asking = true } else submit()
            }
        }
    }
    LeafSheet(asking, onClose = { asking = false }) {
        Text(Words.MAKE_CODE, style = Leaf.type.title20, color = Leaf.colors.ink)
        Text(Words.MAKE_CODE_HELP, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(Words.CODE_ONCE, style = Leaf.type.label13, color = Leaf.colors.ink)
            CodeField(code, wrong = said != null, onDone = {}, largest = 32.dp)
        }
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(Words.CODE_TWICE, style = Leaf.type.label13, color = Leaf.colors.ink)
            CodeField(again, wrong = said != null, onDone = { if (!busy) submit() }, autoFocus = false, largest = 32.dp)
        }
        said?.let { FieldError(it) }
        LeafButton(
            Words.VALIDATE,
            enabled = !busy && code.text.length >= CODE_MIN && again.text.length >= CODE_MIN,
        ) { submit() }
        LeafButton(Words.CANCEL, enabled = !busy, filled = false) { asking = false }
    }
    }
}
