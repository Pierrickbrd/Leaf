package github.pierrickbrd.leaf

import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.ui.test.hasClickAction
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.performTextInput
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.performClick
import org.junit.Assert.assertEquals
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

/** The code typed into boxes: as many as the code needs, never more than the longest. */
@RunWith(RobolectricTestRunner::class)
class CodeFieldTest {
    @get:Rule val compose = createComposeRule()

    /** The row and the hidden field are clickable too: what is left is the boxes. */
    private fun boxes() = compose.onAllNodes(hasClickAction(), useUnmergedTree = true).fetchSemanticsNodes().size - 2

    @Test fun it_begins_with_the_least_boxes_and_grows_one_at_a_time_up_to_the_most() {
        val state = TextFieldState()
        compose.setContent { LeafTheme(dark = false) { CodeField(state, wrong = false, onDone = {}) } }
        assertEquals(CODE_MIN, boxes())
        compose.runOnIdle { state.edit { append("abcd") } }
        compose.waitForIdle()
        assertEquals(CODE_MIN + 1, boxes())
        compose.runOnIdle { state.edit { append("efgh") } }
        compose.waitForIdle()
        assertEquals(CODE_MAX, boxes())
    }

    @Test fun what_is_typed_past_the_longest_code_is_refused() {
        val state = TextFieldState()
        compose.setContent { LeafTheme(dark = false) { CodeField(state, wrong = false, onDone = {}) } }
        compose.onNode(hasSetTextAction(), useUnmergedTree = true).performTextInput("abcdefgh")
        compose.waitForIdle()
        compose.onNode(hasSetTextAction(), useUnmergedTree = true).performTextInput("i")
        compose.waitForIdle()
        assertEquals(CODE_MAX, state.text.length)
    }

    @Test fun a_box_touched_and_a_wrong_code_are_drawn_without_failing() {
        val state = TextFieldState("ab")
        compose.setContent { LeafTheme(dark = true) { CodeField(state, wrong = true, onDone = {}, autoFocus = false) } }
        compose.onAllNodes(hasClickAction(), useUnmergedTree = true)[1].performClick()
        compose.waitForIdle()
        assertEquals(CODE_MIN, boxes())
    }
}
