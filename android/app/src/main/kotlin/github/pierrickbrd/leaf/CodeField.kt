package github.pierrickbrd.leaf

import androidx.compose.runtime.setValue
import androidx.compose.runtime.getValue
import androidx.compose.animation.animateContentSize
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.text.input.InputTransformation
import androidx.compose.foundation.text.input.TextFieldLineLimits
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.foundation.text.input.then
import androidx.compose.foundation.text.input.maxLengthReject
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.platform.LocalSoftwareKeyboardController
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.TextRange
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp

/**
 * A character typed in the middle of the code takes the place of the one it lands on, rather than
 * pushing the rest along: a box touched to be corrected is corrected, and the other boxes stay.
 */
private val overwritesInTheMiddle = InputTransformation {
    if (changes.changeCount == 1) {
        val now = changes.getRange(0)
        if (changes.getOriginalRange(0).collapsed && now.length == 1 && now.end < length) replace(now.end, now.end + 1, "")
    }
}

/** A code is 4 to 8 characters, whatever the library, and the server does not say which. */
const val CODE_MIN = 4
const val CODE_MAX = 8

/**
 * A code typed into boxes, [min] of them to begin with and one more each time the last is
 * filled, up to [max] — never boxes left empty that a short code could not fill. It takes the
 * keyboard when it appears, shakes when [wrong], and a touch on the boxes asks the keyboard
 * again, which focus alone does not once it was put away. [onDone] is the keyboard's own
 * « done », offered only once the code is long enough. [autoFocus] is off for a second field
 * beside the first, which has the keyboard; [largest] is the biggest a box gets.
 */
@Composable
fun CodeField(
    state: TextFieldState, wrong: Boolean, onDone: () -> Unit,
    min: Int = CODE_MIN, max: Int = CODE_MAX,
    autoFocus: Boolean = true, largest: Dp = 44.dp,
) {
    val focus = remember { FocusRequester() }
    val keyboard = LocalSoftwareKeyboardController.current
    val shake = remember { Animatable(0f) }
    var focused by remember { mutableStateOf(false) }
    val typed = state.text.toString()
    LaunchedEffect(Unit) { if (autoFocus) focus.requestFocus() }
    // A wrong code shakes the field: said in a movement before it is said in words.
    LaunchedEffect(wrong) {
        if (wrong) {
            for (to in listOf(-14f, 12f, -9f, 6f, 0f)) shake.animateTo(to, tween(55))
        }
    }
    BasicTextField(
        state = state,
        inputTransformation = overwritesInTheMiddle.then(InputTransformation.maxLengthReject(max)),
        lineLimits = TextFieldLineLimits.SingleLine,
        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Password, imeAction = ImeAction.Done),
        onKeyboardAction = { if (typed.length >= min) onDone() },
        textStyle = Leaf.type.body14.copy(color = Color.Transparent),
        cursorBrush = SolidColor(Color.Transparent),
        modifier = Modifier.focusRequester(focus).onFocusChanged { focused = it.isFocused }.size(1.dp).alpha(0f),
    )
    BoxWithConstraints(Modifier.fillMaxWidth().offset { IntOffset(shake.value.dp.roundToPx(), 0) }) {
        val gap = 6.dp
        val side = ((maxWidth - gap * (max - 1)) / max).coerceAtMost(largest)
        Row(
            Modifier.fillMaxWidth().animateContentSize().clickable(
                interactionSource = remember { MutableInteractionSource() }, indication = null,
            ) { focus.requestFocus(); keyboard?.show() },
            horizontalArrangement = Arrangement.spacedBy(gap, Alignment.CenterHorizontally),
        ) {
            repeat((typed.length + 1).coerceIn(min, max)) { at ->
                val here = at == state.selection.start && focused
                val border = when {
                    wrong -> Leaf.colors.alert
                    here -> Leaf.colors.accent
                    else -> Leaf.colors.rule
                }
                Box(
                    Modifier.size(side, side * 1.18f)
                        .background(Leaf.colors.paper, RoundedCornerShape(10.dp))
                        .border(if (here || wrong) 2.dp else 1.dp, border, RoundedCornerShape(10.dp))
                        // A filled box touched is where the next character goes.
                        .clickable(interactionSource = remember { MutableInteractionSource() }, indication = null) {
                            state.edit { selection = TextRange(at.coerceAtMost(length)) }
                            focus.requestFocus(); keyboard?.show()
                        },
                    contentAlignment = Alignment.Center,
                ) {
                    if (at < typed.length) Box(Modifier.size(9.dp).background(Leaf.colors.ink, CircleShape))
                }
            }
        }
    }
}
