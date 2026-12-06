package github.pierrickbrd.leaf

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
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
    val form = rememberNewProfileForm(api, seating)
    androidx.compose.runtime.SideEffect { form.seating = seating }

    BackHandler(onBack = onBack)

    Box(Modifier.fillMaxSize().background(Leaf.colors.paper)) {
    Column(Modifier.fillMaxSize().imePadding()) {
        LeafBar(onBack, Words.NEW_PROFILE)
        Column(
            Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(20.dp),
        ) {
            NameAndColor(form)
            RoleAndRights(form)
            if (form.asksLibraryCode) {
                Text(Words.ADD_NEEDS_CODE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                LeafField(Words.FIELD_CODE, form.libraryCode, "", KeyboardType.NumberPassword)
            }
            if (!form.asking) form.said?.let { FieldError(it) }
        }
        Box(Modifier.fillMaxWidth().navigationBarsPadding().padding(16.dp)) {
            LeafButton(Words.CREATE, enabled = !form.busy && form.color != null && form.name.text.isNotBlank() && (!form.restricted || form.ageFits)) {
                if (form.makesTheCode) { form.said = null; form.asking = true } else form.submit(onMade, onBack)
            }
        }
    }
    CodeSheet(form, onMade, onBack)
    }
}

/** What the page holds while a profile is being written: what was typed and chosen, what was said, and what is awaited. */
private class NewProfileForm(
    val api: Api, seating: Seating, val scope: kotlinx.coroutines.CoroutineScope,
    val name: androidx.compose.foundation.text.input.TextFieldState,
    val code: androidx.compose.foundation.text.input.TextFieldState,
    val again: androidx.compose.foundation.text.input.TextFieldState,
    val libraryCode: androidx.compose.foundation.text.input.TextFieldState,
) {
    var seating by mutableStateOf(seating)
    val principal get() = seating.current?.kind == Kind.Principal
    val taken get() = seating.profiles.associate { it.color to it.name.take(1).uppercase() }
    var color by mutableStateOf(Profiles.colors.firstOrNull { it !in taken })
    var kind by mutableStateOf(Kind.Reader)
    val thisMonth: java.time.YearMonth = java.time.YearMonth.now()
    private val defaultBirth = thisMonth.minusYears(Profiles.AGE_DEFAULT.toLong())
    var bornYear by mutableStateOf(defaultBirth.year)
    var bornMonth by mutableStateOf(defaultBirth.monthValue)
    val age get() = Profiles.ageOf(bornYear, bornMonth, thisMonth)
    val ageFits get() = age in Profiles.AGE_MIN..Profiles.AGE_MAX
    var canImport by mutableStateOf(false)
    var canEdit by mutableStateOf(false)
    var canErase by mutableStateOf(false)
    var said by mutableStateOf<String?>(null)
    var nameSaid by mutableStateOf<String?>(null)
    var busy by mutableStateOf(false)
    var asking by mutableStateOf(false)
    val restricted get() = principal && kind == Kind.Restricted
    val asksLibraryCode get() = !principal && seating.code == "everything"
    val makesTheCode get() = restricted && seating.code == "none"

    fun submit(onMade: (Seating) -> Unit, onBack: () -> Unit) {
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
            say(result)
        }
    }

    /** What a refusal is told as: next to the name, the colour or the code it is about. */
    private fun say(result: Created) {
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

@Composable
private fun rememberNewProfileForm(api: Api, seating: Seating): NewProfileForm {
    val scope = rememberCoroutineScope()
    val name = rememberTextFieldState()
    val code = rememberTextFieldState()
    val again = rememberTextFieldState()
    val libraryCode = rememberTextFieldState()
    return remember { NewProfileForm(api, seating, scope, name, code, again, libraryCode) }
}

@Composable
private fun NameAndColor(form: NewProfileForm) {
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        FormSection(Words.FIELD_NAME)
        LeafField("", form.name, "", KeyboardType.Text)
        form.nameSaid?.let { FieldError(it) }
    }
    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
        FormSection(Words.FIELD_COLOR)
        ColorGrid(Profiles.colors, form.color, form.taken) { form.color = it }
        Text(Words.TAKEN_COLOR_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
    }
}

@Composable
private fun RoleAndRights(form: NewProfileForm) {
    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
        FormSection(Words.FIELD_ROLE)
        if (form.principal) {
            Segmented(
                listOf(Kind.Reader to Words.ROLE_READER, Kind.Restricted to Words.ROLE_RESTRICTED),
                form.kind,
            ) { form.kind = it }
            Text(Words.ROLE_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
        }
        if (form.restricted) BirthFields(form)
        if (form.principal && !form.restricted) {
            SwitchRow(Words.RIGHT_IMPORT, form.canImport) { form.canImport = it }
            SwitchRow(Words.RIGHT_EDIT, form.canEdit) { form.canEdit = it }
            SwitchRow(Words.RIGHT_ERASE, form.canErase) { form.canErase = it }
            InfoNote(Words.RIGHTS_NOTE)
        }
    }
}

@Composable
private fun BirthFields(form: NewProfileForm) {
    Text(Words.FIELD_BORN, style = Leaf.type.label13, color = Leaf.colors.ink)
    Stepper(form.bornMonth, 1, 12, Words::monthName) { form.bornMonth = it }
    Stepper(form.bornYear, form.thisMonth.year - Profiles.AGE_MAX, form.thisMonth.year - Profiles.AGE_MIN, Int::toString) { form.bornYear = it }
    Text(
        if (form.ageFits) Words.years(form.age) else Words.BORN_OUT_OF_RANGE,
        style = Leaf.type.label15, color = if (form.ageFits) Leaf.colors.ink else Leaf.colors.alert,
    )
    Text(Words.AGE_LIMIT_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
}

/** The code a restricted profile is made with, asked for twice, on a sheet over the page. */
@Composable
private fun BoxScope.CodeSheet(form: NewProfileForm, onMade: (Seating) -> Unit, onBack: () -> Unit) {
    LeafSheet(form.asking, onClose = { form.asking = false }) {
        Text(Words.MAKE_CODE, style = Leaf.type.title20, color = Leaf.colors.ink)
        Text(Words.MAKE_CODE_HELP, style = Leaf.type.body13, color = Leaf.colors.inkSoft)
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(Words.CODE_ONCE, style = Leaf.type.label13, color = Leaf.colors.ink)
            CodeField(form.code, wrong = form.said != null, onDone = {}, largest = 32.dp)
        }
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(Words.CODE_TWICE, style = Leaf.type.label13, color = Leaf.colors.ink)
            CodeField(form.again, wrong = form.said != null, onDone = { if (!form.busy) form.submit(onMade, onBack) }, autoFocus = false, largest = 32.dp)
        }
        form.said?.let { FieldError(it) }
        LeafButton(
            Words.VALIDATE,
            enabled = !form.busy && form.code.text.length >= CODE_MIN && form.again.text.length >= CODE_MIN,
        ) { form.submit(onMade, onBack) }
        LeafButton(Words.CANCEL, enabled = !form.busy, filled = false) { form.asking = false }
    }
}
