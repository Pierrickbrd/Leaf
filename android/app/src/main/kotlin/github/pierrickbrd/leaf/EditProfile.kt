package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.input.TextFieldState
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
 * What the principal changes of a profile, in a sheet over the settings: its name and colour, and
 * for a reader the three rights, for a restricted profile the birth month. The principal's own
 * profile has a name and a colour and nothing else — the server refuses its kind to anyone.
 * Nothing is sent that was not touched: the birth month in particular, which the form only knows
 * as an age.
 */
@Composable
fun ColumnScope.EditProfile(
    profile: Profile, seating: Seating, api: Api,
    onSaved: (Seating) -> Unit, onClose: () -> Unit,
) {
    val scope = rememberCoroutineScope()
    val name: TextFieldState = rememberTextFieldState(profile.name)
    // The colours of the others only: this profile's own is its to keep.
    val taken = remember(seating, profile.id) { seating.profiles.filter { it.id != profile.id }.associate { it.color to it.name.take(1).uppercase() } }
    var color by remember { mutableStateOf(profile.color) }
    var rights by remember { mutableStateOf(profile.rights) }
    val thisMonth = remember { java.time.YearMonth.now() }
    val start = remember { thisMonth.minusYears((profile.maxAge ?: Profiles.AGE_DEFAULT).toLong()) }
    var bornYear by remember { mutableStateOf(start.year) }
    var bornMonth by remember { mutableStateOf(start.monthValue) }
    var bornTouched by remember { mutableStateOf(false) }
    val age = Profiles.ageOf(bornYear, bornMonth, thisMonth)
    val ageFits = age in Profiles.AGE_MIN..Profiles.AGE_MAX
    var said by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }
    val reader = profile.kind == Kind.Reader
    val restricted = profile.kind == Kind.Restricted

    Text(Words.EDIT_PROFILE, style = Leaf.type.title20, color = Leaf.colors.ink)
    Column(
        Modifier.heightIn(max = 460.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
            FormSection(Words.FIELD_NAME)
            LeafField("", name, "", KeyboardType.Text)
        }
        Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
            FormSection(Words.FIELD_COLOR)
            ColorGrid(Profiles.colors, color, taken) { color = it }
            Text(Words.TAKEN_COLOR_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
        }
        if (reader) {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                SwitchRow(Words.RIGHT_IMPORT, rights.import) { rights = rights.copy(import = it) }
                SwitchRow(Words.RIGHT_EDIT, rights.edit) { rights = rights.copy(edit = it) }
                SwitchRow(Words.RIGHT_ERASE, rights.erase) { rights = rights.copy(erase = it) }
                InfoNote(Words.RIGHTS_NOTE)
            }
        }
        if (restricted) {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Text(Words.FIELD_BORN, style = Leaf.type.label13, color = Leaf.colors.ink)
                Stepper(bornMonth, 1, 12, Words::monthName) { bornMonth = it; bornTouched = true }
                Stepper(bornYear, thisMonth.year - Profiles.AGE_MAX, thisMonth.year - Profiles.AGE_MIN, Int::toString) { bornYear = it; bornTouched = true }
                Text(
                    if (ageFits) Words.years(age) else Words.BORN_OUT_OF_RANGE,
                    style = Leaf.type.label15, color = if (ageFits) Leaf.colors.ink else Leaf.colors.alert,
                )
                Text(Words.AGE_LIMIT_NOTE, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
            }
        }
        said?.let { FieldError(it) }
    }
    LeafButton(Words.SAVE, enabled = !busy && name.text.isNotBlank() && (!restricted || ageFits)) {
        busy = true
        said = null
        scope.launch {
            val result = withContext(Dispatchers.IO) {
                Profiles.update(
                    api, profile.id, name.text.toString().trim(), color,
                    if (reader) rights else null,
                    if (restricted && bornTouched) Profiles.born(bornYear, bornMonth) else null,
                )
            }
            if (result is Created.Made) {
                val (fresh, _) = withContext(Dispatchers.IO) { Profiles.list(api) }
                busy = false
                if (fresh != null) onSaved(fresh) else onClose()
                return@launch
            }
            busy = false
            said = when (result) {
                Created.NameTaken -> Words.NAME_TAKEN_BY_PROFILE
                Created.BadName -> Words.NAME_EMPTY
                Created.ColorTaken -> Words.COLOR_TAKEN_BY_PROFILE
                else -> Words.SERVER_UNREACHABLE
            }
        }
    }
    LeafButton(Words.CANCEL, enabled = !busy, filled = false, onClick = onClose)
}
